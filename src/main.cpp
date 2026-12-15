#include "Board.h"
#include "Audio.h"
#include "Patch.h"

#include <WiFi.h>
#include <WebServer.h>
using namespace board;

WebServer web(80);
bool online = false, running = false, streaming = true;
unsigned stepIndex = 0;
uint32_t lastStep = 0, lastFrame = 0, lastLog = 0, armedAt = 0;
char rows[9][26] = {};
char previous[9][26] = {};
const char* statusLine = "Monitoring";
const char* colourNames[] = {"OFF", "BLUE",    "GREEN",  "CYAN",
                             "RED", "MAGENTA", "YELLOW", "WHITE"};

#include "Mission.h"
mission::Round roundState;
mission::Sample sample;
long savedClicks = 0;
bool doorRequested = false;
uint32_t gameStarted = 0;
bool isTest = false;
const char* modeLabel() {
    if (isTest) return "TEST";
    return roundState.stage == mission::Standby ? "STANDBY" : "GAME";
}

// Raw order is Hall 1 / Hall 2 / Hall 3. A missing expander is unknown.
int hallBits() {
    if (!mcpOK) return -1;
    return (mcpRaw(MCP_HALL_1) << 2) | (mcpRaw(MCP_HALL_2) << 1)
           | digitalRead(HALL_3_PIN);
}

const char* hallLabel(int bits) {
    static const char* const labels[] = {"000","001","010","011","100","101","110","111"};
    return bits < 0 ? "???" : labels[bits];
}

mission::Sample readControls() {
    mission::Sample s;
    long current = clicks;
    s.delta = current - savedClicks;
    savedClicks = current;
    s.force = fsr();

    s.beam = digitalRead(IR_SENSOR_PIN) == IR_BROKEN_LEVEL;
    s.valid = mcpOK;
    s.patchPair = patch::pairCode;
    s.sw = (mcpRaw(2) == LOW) * 4 + (mcpRaw(3) == LOW) * 2 + (mcpRaw(4) == LOW);
    s.buttons = (mcpRaw(5) == LOW) * 4 + (mcpRaw(6) == LOW) * 2 + (mcpRaw(8) == LOW);
    int bits = hallBits();
    s.hall = bits;
    s.finished = playbackEnded;
    return s;
}

const char testKeys[] = "CANMH1";
const char* const testNames[] = {
    "RGB", "Track 1 VOL 30", "Next track",
    "Vibration", "Open 30s", "Servo 30 deg"
};
constexpr int totalTests = sizeof(testKeys) - 1;
int selection = 0;


void haltAll(const char* reason);
uint32_t heldMs = 0;
bool testWasLocked = false;
// GPIO13 controls logical power. The AP and the ESP32 stay awake in standby.
enum RedAction { Idle, TogglePower, ToggleMode, ArmTest, Confirm };

RedAction securityButton() {
    static bool raw = false, stable = false, ready = false;
    static bool eligible = false, fired = false;
    static uint32_t edge = 0, start = 0;
    const uint32_t now = millis();
    const bool down = digitalRead(RED_BUTTON_PIN) == LOW;
    const bool canConfirm = roundState.stage == mission::Align && roundState.aligned;
    if (!canConfirm) eligible = false;
    if (down != raw) {
        raw = down;
        edge = now;
        if (down && !stable) eligible = ready && canConfirm;
    }
    if (now - edge < 35) return Idle;
    if (!down) {
        ready = true;
        if (!stable) return Idle;
        stable = false;
        heldMs = 0;
        if (fired) return Idle;
        if (edge - start >= 10000) return ToggleMode;
        if (isTest) {
            if (testWasLocked && edge-start >= 2000 && edge-start < 5000)
                return ArmTest;
            return Idle;
        }
        if (edge - start >= 5000) return TogglePower;
        return eligible && edge - start < 1000 ? Confirm : Idle;
    }
    if (!stable) {
        if (!ready) return Idle;
        stable = true;
        ready = false;
        fired = false;
        start = edge;
        testWasLocked = !armed && !running && !hallTest && !servoActive && !vibActive;
        if (isTest) haltAll("Stopped / locked");
    }
    heldMs = fired ? 0 : now - start;
    if (!fired && heldMs >= 10000) {
        fired = true;
        heldMs = 0;
        return ToggleMode;
    }
    return Idle;
}

void standby() {
    board::stop();
    armed = doorRequested = false;
    patch::setLights(0);
    sendCommand(0x16, 0);
    roundState = mission::Round();
    roundState.enter(mission::Standby, millis());
    track = 0;
}

void newGame() {
    board::stop();
    patch::setLights(0);
    roundState = mission::Round();
    sample = mission::Sample();
    savedClicks = clicks;
    gameStarted = millis();
    roundState.since = gameStarted;
    armed = true;
    doorRequested = false;
    volumeLevel = MAX_VOLUME;
    sendCommand(6, volumeLevel);
    delay(150);
    rgb(5);
    track = 1;
    play();
}

void cue() {
    using namespace mission;
    auto state = roundState.stage;
    Serial.println(titles[state]);
    switch (state) {
    case Loading:
        sendCommand(0x16, 0);
        track = 0;
        doorRequested = moveServo(SERVO_OPEN);
        loadingHold = doorRequested;
        break;
    case Closing:
        loadingHold = doorRequested = false;
        moveServo(SERVO_CLOSED);
        break;
    case Stopping:
        sendCommand(0x16, 0);
        track = 0;
        break;
    case Won:
        doorRequested = moveServo(SERVO_OPEN);
        armed = false;
        break;
    case Ending:
        track = 17 + roundState.route;
        play();
        vibrate(300);
        break;
    case Grip: if (track != 1) { track = 1; play(); } break;
    case Tune: track = 2; play(); break;
    case Explore: track = 5; play(); break;
    case Filters: track = 4; play(); break;
    case Cable: track = 16; play(); break;
    case Align: track = 13; play(); break;
    default: break;
    }
}

void gameTick(RedAction action) {
    using namespace mission;
    if (action == TogglePower) {
        if (roundState.stage == Standby) newGame();
        else standby();
        return;
    }
    if (roundState.stage == Standby || roundState.stage == Won) return;
    if (loadingHold && millis() - servoStart >= HALL_HOLD_MS) {
        standby();
        return;
    }
    sample = readControls();
    sample.confirm = action == Confirm;
    auto old = roundState.stage;
    roundState.update(sample, millis());
    auto state = roundState.stage;
    if (old != state) cue();

    int lights = roundState.locks;
    if (state == Loading) {
        int b = 7 ^ roundState.detected;
        lights = b < 0 ? 0 : ((b & 4) ? 0 : 1) | ((b & 2) ? 0 : 2) | ((b & 1) ? 0 : 4);
    }
    patch::setLights(lights);
    int color = !sample.valid ? 4 : state == Loading ? (roundState.loaded ? 2 : 6) :
                state == Align ? (roundState.aligned ? 3 : 6) :
                state == Ending || state == Stopping || state == Won ? 2 :
                state == Tune && roundState.tuned() ? 3 : 5;
    if (rgbBits != color) rgb(color);
}

unsigned hallSecondsLeft();

void drawGame() {
    using namespace mission;
    const auto& r = roundState;
    memset(rows, 0, sizeof(rows));
    strcpy(rows[0], "THE LAST SIGNAL");
    if (r.stage == Standby) {
        strcpy(rows[4], "STANDBY");
        strcpy(rows[6], "Hold red 5s to wake.");
        return;
    }
    if (!sample.valid && r.stage < Ending) {
        strcpy(rows[4], "Receiver offline");
        return;
    }
    switch (r.stage) {
    case SelectA:
        strcpy(rows[4], "Three voices await.");
        strcpy(rows[5], "A wakes the carrier.");
        break;
    case Grip:
        strcpy(rows[4], r.released ? "A steady grip." : "Let the handle rest.");
        break;
    case Tune:
        snprintf(rows[4], 26, "%3d.%d MHz", r.dial / 10, r.dial % 10);
        strcpy(rows[6], r.tuned() ? "Keep the bay clear." : "A century in the static.");
        break;
    case Loading:
        strcpy(rows[4], r.loaded ? "Hands clear?" :
               r.readyMask ? "Bring one magnet." : "Move magnets away.");
        strcpy(rows[5], r.loaded ? "A closes the door." :
               r.readyMask ? "Use a 1, watch for 0." : "Keep hands clear.");
        snprintf(rows[6], 26, "Hall %s  Ready %s", hallLabel(sample.hall), hallLabel(r.readyMask));
        snprintf(rows[7], 26, "Release in %us", hallSecondsLeft());
        break;
    case Closing: strcpy(rows[4], "Keep hands clear."); break;
    case Explore:
        strcpy(rows[4], "Listen for the gaps.");
        strcpy(rows[5], (r.locks & 2) ? "C is listening." : (r.locks & 4) ? "B is listening." : "B or C can answer.");
        break;
    case Filters:
        strcpy(rows[4], r.locks & 2 ? "B is clear." : "Two sentries stand.");
        strcpy(rows[5], r.locks & 2 ? ((r.locks & 1) ? "C is listening." : "A wakes the carrier.") : "The middle one sleeps.");
        break;
    case Cable:
        strcpy(rows[4], (r.locks & 1) && !r.loaded ? "Check the cassette." :
               r.locks & 4 ? "C is clear." : "The first two call.");
        strcpy(rows[5], (r.locks & 1) && !r.loaded ? "One magnet needed." :
               r.locks & 4 ? ((r.locks & 1) ? "B is listening." : "A wakes the carrier.") : "The last two answer.");
        break;
    case Align:
        strcpy(rows[4], r.aligned ? "Signal steady." : "Let the two eyes meet.");
        strcpy(rows[5], r.aligned ? "Tap red to confirm." : "Hold the light for 1s.");
        break;
    case Ending:
    case Stopping:
    case Won:
        strcpy(rows[4], endings[r.route]);
        strcpy(rows[5], r.stage == Ending ? "ON AIR" :
               r.stage == Stopping ? "Tape stopping..." : "Remove cassette");
        break;
    default: break;
    }
}
char bitAt(int pin) {
    int raw = mcpRaw(pin);
    return raw < 0 ? '?' : char('0' + raw);
}

unsigned hallSecondsLeft() {
    uint32_t age = millis() - servoStart;
    return age >= HALL_HOLD_MS ? 0 : (HALL_HOLD_MS - age + 999) / 1000;
}

void drawTest() {
    {
        snprintf(rows[0], 26, "TEST / TX04      %s", armed ? "ARMED" : "LOCK");
        snprintf(rows[1], 26, "ENC %ld  FSR %d", long(clicks), fsr());
        snprintf(rows[2], 26, "IR %d     RED BTN %d", digitalRead(IR_SENSOR_PIN),
                 digitalRead(RED_BUTTON_PIN));
        int bits = hallBits();
        const char* status = bits < 0 ? "UNKNOWN" : bits == 7 ? "EMPTY" : "PRESENT";
        snprintf(rows[3], 26, "HALL %s TAPE %s", hallLabel(bits), status);
        snprintf(rows[4], 26, "SW 123 %c%c%c   ABC %c%c%c", bitAt(2), bitAt(3),
                 bitAt(4), bitAt(5), bitAt(6), bitAt(8));
        snprintf(rows[5], 26, "MCP %s RGB %s", mcpOK ? "OK" : "--", colourNames[rgbBits]);
        snprintf(rows[6], 26, "PWM %3d   MOTOR %s", servoActive ? servoCommand : 0,
                 vibActive ? "ON" : "OFF");
        snprintf(rows[7], 26, "MP3 %04d    VOL %d", track, volumeLevel);
        if (hallTest)
            snprintf(rows[8], 26, "OPEN CMD %us  0 RELEASE", hallSecondsLeft());
        else if (armed && !running)
            snprintf(rows[8], 26, "B/C A> %s", testNames[selection]);
        else if (!running && patch::pairCode > 0) {
            int r = mission::routeFor(patch::pairCode);
            snprintf(rows[8], 26, "%s %s", patch::name(patch::pairCode),
                     r < 0 ? "INVALID" : mission::endings[r]);
        } else if (!running && patch::pairCode == -2)
            strcpy(rows[8], "Check patch wiring");
        else
            snprintf(rows[8], 26, "%s", statusLine);
    }
 
}
void refresh() {
    static int lastPage = -2;
    int page = isTest ? -1 : int(roundState.stage);
    if (page != lastPage) {
        lastPage = page;
        tft.fillScreen(0x08C4);
        memset(previous, 0, sizeof(previous));
    }
    if (isTest) drawTest();
    else drawGame();
    if (heldMs >= 1000) {
        const char* hint = isTest ? (heldMs >= 5000 ? "Keep for GAME" :
            testWasLocked && heldMs >= 2000 ? "Up: arm" : "Hold for GAME") :
            heldMs >= 5000 ? "Up:pwr Hold:test" : "5s PWR 10s TEST";
        snprintf(rows[8], 26, "%lus %s", (unsigned long)(heldMs/1000), hint);
    }
    for (int i = 0; i < 9; i++) {
        if (!strcmp(rows[i], previous[i]))
            continue;
        strcpy(previous[i], rows[i]);
        if (i == 4 && !isTest && (roundState.stage == mission::Tune)) {
            tft.setCursor(52, 90);
            tft.setTextColor(0xFFFF, 0x08C4);
            tft.setTextSize(4);
            tft.print(rows[i]);
            tft.setTextSize(2);
            continue;
        }
        tft.setCursor(10, 8 + i * 26);
        tft.setTextColor(i == 0 ? 0x37DC : i == 8 ? 0xFE46 : 0xFFFF, 0x08C4);
        char padded[26];
        snprintf(padded, sizeof(padded), "%-25s", rows[i]);
        tft.print(padded);
    }
}

void displayStart() {
    tft.begin();
    tft.setRotation(3);
    tft.fillScreen(0x08C4);
    tft.setTextWrap(false);
    tft.setTextSize(2);
    memset(previous, 0, sizeof(previous));
}

void report() {
    if (!isTest) {
        Serial.println(mission::titles[roundState.stage]);
        return;
    }
    for (auto& row : rows)
        Serial.printf("%s | ", row);
    Serial.printf("A=%d B=%d\n", digitalRead(ENCODER_A), digitalRead(ENCODER_B));
}

#include "TestPage.h"
#include "Dashboard.h"

void sendStatus() {
    const auto& r = roundState;
    const bool test = isTest;
    const bool won = !test && r.stage == mission::Won;
    const uint32_t elapsed = (won || r.stage == mission::Standby ? r.since : millis()) - gameStarted;
    int pair = patch::pairCode;
    char data[768];
    snprintf(data, sizeof(data),
        R"({"mode":"%s","stage":%d,"locks":%d,"seconds":%lu,"ending":"%s",)"
        R"("step":"%s","rawIR":%d,"aligned":%d,"aux":"%s","loaded":%d,"hold":%u,"hall":%d,"force":%d,"encoder":%ld,"beam":%d,"red":%d,)"
        R"("sw":"%c%c%c","abc":"%c%c%c","pair":"%s","leds":%d,"mcp":%d,)"
        R"("track":%d,"volume":%d,"rgb":"%s","armed":%d,"door":%d})",
        modeLabel(), test ? -1 : int(r.stage), test ? 0 : r.locks,
        (unsigned long)(elapsed / 1000), !test && (won || r.stage == mission::Ending || r.stage == mission::Stopping) ? mission::endings[r.route] : "",
        test ? "Hardware test" : mission::titles[r.stage], digitalRead(IR_SENSOR_PIN),
        int(r.aligned), hallLabel(hallBits()), int(!test && r.loaded),
        (hallTest || loadingHold) ? hallSecondsLeft() : 0U, hallBits(), fsr(), long(clicks),
        digitalRead(IR_SENSOR_PIN) == IR_BROKEN_LEVEL, digitalRead(RED_BUTTON_PIN) == LOW,
        bitAt(2), bitAt(3), bitAt(4), bitAt(5), bitAt(6), bitAt(8),
        patch::name(pair), patch::lights, int(mcpOK), track, volumeLevel, colourNames[rgbBits],
        int(armed), int(doorRequested));
    web.send(200, "application/json", data);
}

#include "Remote.h"

void wifiTest() {
    if (!online) {
        WiFi.mode(WIFI_AP);
        online = WiFi.softAP("LastSignal-TX04", "CHANGE_ME_123");
        if (!online) {
            Serial.println("AP failed. Press W to retry.");
            return;
        }
        web.on("/", HTTP_GET, []() {
            web.sendHeader("Cache-Control","no-store");
            web.send(200, "text/html", isTest ? testPage : dashboard);
        });
        web.on("/status", HTTP_GET, sendStatus);
        static const char* headers[] = {"X-TX04"};
        web.collectHeaders(headers, 1);
        web.on("/control", HTTP_POST, remoteRequest);
        web.begin();
    }
    Serial.println("LastSignal-TX04 / dashboard IP");
    Serial.println(WiFi.softAPIP());
}

void haltAll(const char* reason) {
    running = false;
    armed = false;
    board::stop();
    sendCommand(0x16, 0);
    statusLine = reason;
    Serial.println(reason);
}

// Relative timing prevents catch-up bursts if an update was delayed.
void sequence() {
    if (!running)
        return;
    if (stepIndex && millis() - lastStep < 1500)
        return;
    lastStep = millis();
    switch (stepIndex++) {
    case 0:
        rgb(4);
        track = 1;
        play();
        statusLine = "Red + track 1";
        break;
    case 1:
        rgb(2);
        moveServo(30);
        statusLine = "Green + servo 30";
        break;
    case 2:
        rgb(1);
        moveServo(60);
        vibrate(300);
        statusLine = "Blue + servo + motor";
        break;
    case 3:
        rgb(6);
        moveServo(30);
        statusLine = "Yellow + servo 30";
        break;
    case 4:
        rgb(3);
        statusLine = "Cyan";
        break;
    case 5:
        rgb(5);
        statusLine = "Magenta";
        break;
    case 6:
        rgb(7);
        statusLine = "White";
        break;
    default:
        haltAll("Run ended / locked");
        return;
    }
    Serial.println(statusLine);
}

void menu() {
    Serial.println("TEST only. 0 stops, P arms service outputs after checks.");
    Serial.println("A audio, N/B next/previous, +/- level, 1/2 servo, M vibration.");
    Serial.println("P H = cassette test / 30s open command / 0 releases");
    Serial.println("S snapshot | Q toggle log | I retry MCP | K LCD reset | W Wi-Fi");
    Serial.println("P arm after checks | X combined run | 0 stop and lock");
    Serial.println(
        "A first track | N next | B previous | +/- volume | M motor | 1/2 servo 30/60");
    Serial.println(
        "C cycle RGB | ? help. Inputs raw, outputs commanded only.");
}

void handleKey(int k) {
    if (k == '\r' || k == '\n' || k == ' ')
        return;
    if (k >= 'a' && k <= 'z')
        k -= 32;
    if (k == '0') {
        haltAll("Stopped / locked");
        return;
    }
    if (hallTest) {
        if (k == 'W')
            wifiTest();
        else if (k == 'S')
            report();
        else
            Serial.println("Cassette test active. Clear hands, then 0 to release.");
        return;
    }
    if (k == 'Q') {
        streaming = !streaming;
        return;
    }
    if (k == 'S') {
        report();
        return;
    }
    if (k == '?') {
        menu();
        return;
    }
    if (running || servoActive || vibActive) {
        Serial.println("Busy. 0 stops.");
        return;
    }
    if (k == 'W') {
        wifiTest();
        return;
    }
    if (k == 'I') {
        initMcp();
        patch::begin();
        return;
    }
    if (k == 'K') {
        displayStart();
        return;
    }
    if (k == '+' || k == '-') {
        volumeLevel = constrain(volumeLevel + (k == '+' ? 1 : -1), 0, MAX_VOLUME);
        sendCommand(6, volumeLevel);
        Serial.printf("Volume %d/30\n", volumeLevel);
        return;
    }
    if (k == 'P') {
        armed = true;
        armedAt = millis();
        statusLine = "Armed / X combined";
        Serial.println("Armed for 60 seconds. Press X for combined test.");
        return;
    }
    if (!armed) {
        Serial.println("Locked. Check power and linkage before P.");
        return;
    }
    switch (k) {
    case 'H':
        if (moveServo(SERVO_OPEN)) {
            hallTest = true;
            armed = false; // This test consumes the authorization.
            streaming = true;
            Serial.println("OPEN command for 30s. Check the door before inserting.");
            Serial.println("Clear hands before timeout or 0. No automatic close.");
        }
        break;
    case 'X':
        running = true;
        stepIndex = 0;
        sequence();
        break;
    case 'A':
        track = 1;
        play();
        break;
    case 'N':
        if (track < 20)
            ++track;
        play();
        break;
    case 'B':
        if (track > 1)
            --track;
        play();
        break;
    case 'C': {
        static unsigned index = 0;
        const int masks[] = {4, 2, 1, 6, 3, 5, 7, 0};
        rgb(masks[index++ % 8]);
        break;
    }
    case 'M':
        vibrate(300);
        break;
    case '1':
        moveServo(30);
        break;
    case '2':
        moveServo(60);
        break;
    default:
        menu();
    }
}

void localControls() {
    static bool released = false;
    static uint32_t changed = 0;
    static int last = -1;
    uint32_t now = millis();
    if (!armed || running || heldMs || digitalRead(RED_BUTTON_PIN)==LOW ||
        !mcpOK || servoActive || vibActive) {
        released = false;
        last = -1;
        return;
    }
    const int keys = (!mcpRaw(MCP_CHANNEL_A) ? 1 : 0) |
                     (!mcpRaw(MCP_CHANNEL_B) ? 2 : 0) |
                     (!mcpRaw(MCP_CHANNEL_C) ? 4 : 0);
    if (keys != last) {
        last = keys;
        changed = now;
        return;
    }
    if (now - changed < 45) return;
    if (!keys) {
        released = true;
        return;
    }
    if (!released) return;
    released = false;
    if (keys == 2) selection = (selection + totalTests - 1) % totalTests;
    if (keys == 4) selection = (selection + 1) % totalTests;
    if (keys == 1) handleKey(testKeys[selection]);
}

void gameKey(int k) {
    if (k == '0') standby();
    if (k == 'W' || k == 'w') wifiTest();
    if (k == 'K' || k == 'k') displayStart();
    if (k == 'I' || k == 'i') {
        initMcp();
        patch::begin();
    }
    if (k == '+' || k == '-') {
        volumeLevel = constrain(volumeLevel + (k == '+' ? 1 : -1), 0, MAX_VOLUME);
        sendCommand(6, volumeLevel);
    }
}


void switchMode() {
    haltAll("Switching modes");
    standby();
    isTest = !isTest;
    if (!isTest) {
        newGame();
        return;
    }
    roundState = mission::Round();
    gameStarted = millis();
    selection = 0;
    statusLine = "WiFi test / 10s game";
    volumeLevel = MAX_VOLUME;
    track = 1;
    sendCommand(6, volumeLevel);
    menu();
}
void setup() {
    Serial.begin(115200);
    board::begin();
    patch::begin();
    delay(1500);
    displayStart();
    delay(1500);
    Serial2.begin(9600, SERIAL_8N1, DFPLAYER_RX, DFPLAYER_TX);
    sendCommand(9, 2);
    delay(1400);
    sendCommand(6, volumeLevel);
    delay(200);
    sendCommand(0x16, 0);
    newGame();
    refresh();
    wifiTest();
    gameStarted = millis();
}

void loop() {
    board::update();
    patch::update();
    pollPlayer();

    RedAction action = securityButton();
    if (action == ToggleMode) switchMode();
    if (Serial.available()) {
        int key = Serial.read();
        if (isTest) handleKey(key);
        else gameKey(key);
    }
    if (isTest) {
        if (action == ArmTest) handleKey('P');
        if (hallTest && millis() - servoStart >= HALL_HOLD_MS)
            haltAll("Hall test released");
        if (armed && millis() - armedAt >= 60000)
            haltAll("Timed out / locked");
        localControls();
        sequence();
    } else {
        gameTick(action);
    }
    if (millis() - lastFrame >= 100) {
        lastFrame = millis();
        refresh();
    }
    if (isTest && streaming && millis() - lastLog >= 750) {
        lastLog = millis();
        report();
    }
    if (online && (!servoActive || hallTest || loadingHold) && !vibActive)
        web.handleClient();
    static uint32_t retry = 0;
    if (millis() - retry >= 5000 && !servoActive && !vibActive) {
        retry = millis();
        if (!online) wifiTest();
        if (!mcpOK) {
            initMcp();
            patch::begin();
        }
    }
    delay(1);
}
