#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_MCP23X17.h>
#include <Adafruit_ILI9341.h>

#include <esp_timer.h>
#include "Pins.h"
#include "ServoLedc.h"

namespace board {
static Adafruit_MCP23X17 mcp;
static Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_MOSI, TFT_CLK, TFT_RST, TFT_MISO);

static ServoLedc servo;
static bool mcpOK = false, wireStarted = false, armed = false;
static uint16_t inputs = 0xffff;
static uint32_t lastMcp = 0, vibStart = 0, vibDuration = 0, servoStart = 0;
// Only the explicit H test extends the normal 800 ms pulse window.
constexpr uint32_t HALL_HOLD_MS = 30000;
static bool hallTest = false, loadingHold = false;
static bool servoActive = false, vibActive = false;
static int servoCommand = -1;
static uint8_t rgbBits = 0;
static volatile long clicks = 0;
static volatile int sub = 0;
static volatile uint8_t encPrev = 0;
static esp_timer_handle_t encTimer = nullptr;
static const int8_t quad[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static void encTick(void*) {
    uint8_t v = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
    if (v == encPrev)
        return;
    int d = quad[(encPrev << 2) | v];
    if ((encPrev ^ v) == 3)
        sub = 0;
    encPrev = v;
    sub += ENC_REVERSE ? -d : d;
    if (sub >= ENC_STEPS_PER_CLICK) {
        ++clicks;
        sub = 0;
    }
    if (sub <= -ENC_STEPS_PER_CLICK) {
        --clicks;
        sub = 0;
    }
}

static bool ack(uint8_t a) {
    Wire.beginTransmission(a);
    return Wire.endTransmission() == 0;
}

// Read GPIO registers with explicit I2C error checking; BANK=0, sequential mode.
static bool readMcp() {
    Wire.beginTransmission(MCP_ADDRESS);
    Wire.write((uint8_t)0x12);
    if (Wire.endTransmission(false) != 0)
        return false;
    if (Wire.requestFrom((uint8_t)MCP_ADDRESS, (uint8_t)2) != (size_t)2)
        return false;
    uint8_t a = Wire.read(), b = Wire.read();
    inputs = (uint16_t)a | ((uint16_t)b << 8);
    return true;
}

static bool initMcp() {
    if (wireStarted) {
        Wire.end();
        wireStarted = false;
    }
    mcpOK = false;
    inputs = 0xffff;
    pinMode(I2C_SDA, INPUT);
    pinMode(I2C_SCL, INPUT);
    delay(2);
    Serial.printf("I2C idle: SDA=%d SCL=%d (both must be HIGH)\n", digitalRead(I2C_SDA),
                  digitalRead(I2C_SCL));
    if (!digitalRead(I2C_SDA) || !digitalRead(I2C_SCL)) {
        Serial.println("I2C not started: check pull-ups / shorts with power OFF.");
        return false;
    }
    Wire.begin(I2C_SDA, I2C_SCL, 100000);
    Wire.setTimeOut(20);
    wireStarted = true;
    if (!ack(MCP_ADDRESS)) {
        Serial.println("MCP 0x20 no ACK.");
        return false;
    }
    if (!mcp.begin_I2C(MCP_ADDRESS, &Wire))
        return false;
    // All pins inputs. Switches get pull-ups; Hall inputs use level-shifter pull-ups.
    for (int i = 0; i < 16; i++)
        mcp.pinMode(i, INPUT_PULLUP);
    // GPA0 uses the existing Hall interface pull-up.
    mcp.pinMode(MCP_HALL_1, INPUT);
    mcp.pinMode(MCP_HALL_2, INPUT);

    mcpOK = readMcp();
    Serial.printf("MCP 0x20 %s\n", mcpOK ? "ACK + GPIO read OK" : "GPIO read failed");
    return mcpOK;
}

static int mcpRaw(int i) {
    return mcpOK ? ((inputs >> i) & 1) : -1;
}

static int fsr() {
    uint32_t s = 0;
    for (int i = 0; i < 8; i++)
        s += analogRead(FSR_PIN);
    return s / 8;
}

static void rgb(uint8_t b) {
    rgbBits = b & 7;
    const int on = RGB_COMMON_ANODE ? LOW : HIGH, off = RGB_COMMON_ANODE ? HIGH : LOW;
    digitalWrite(RGB_RED, b & 4 ? on : off);
    digitalWrite(RGB_GREEN, b & 2 ? on : off);
    digitalWrite(RGB_BLUE, b & 1 ? on : off);
}

static void stop() {
    digitalWrite(MOSFET_PIN, LOW);
    vibActive = false;
    servo.release();
    hallTest = loadingHold = false;
    servoActive = false;
    rgb(0);
}

static bool vibrate(uint32_t ms) {
    if (!armed)
        return false;
    vibStart = millis();
    vibDuration = ms < 50 ? 50 : (ms > 1500 ? 1500 : ms);
    digitalWrite(MOSFET_PIN, HIGH);
    vibActive = true;
    return true;
}

static bool moveServo(int a) {
    if (!armed || a < SERVO_MIN || a > SERVO_MAX)
        return false;
    servo.write(a);
    servoCommand = a;
    servoStart = millis();
    servoActive = true;
    return true;
}

static void begin() {
    pinMode(MOSFET_PIN, OUTPUT);
    digitalWrite(MOSFET_PIN, LOW);
    servo.begin(SERVO_PIN);
    pinMode(RGB_RED, OUTPUT);
    pinMode(RGB_GREEN, OUTPUT);
    pinMode(RGB_BLUE, OUTPUT);
    rgb(0);
    pinMode(ENCODER_A, INPUT);
    pinMode(ENCODER_B, INPUT);
    pinMode(FSR_PIN, INPUT);
    pinMode(IR_SENSOR_PIN, INPUT);
    pinMode(HALL_3_PIN, INPUT);
    pinMode(HALL_4_PIN, INPUT);

    pinMode(RED_BUTTON_PIN, INPUT_PULLUP);
    analogReadResolution(12);
    pinMode(DFPLAYER_RX, INPUT);
    pinMode(DFPLAYER_TX, INPUT);
    pinMode(TFT_CS, INPUT);
    pinMode(TFT_DC, INPUT);
    pinMode(TFT_CLK, INPUT);
    pinMode(TFT_MOSI, INPUT);
    encPrev = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
    esp_timer_create_args_t args = {};
    args.callback = encTick;
    args.name = "encoder";
    if (esp_timer_create(&args, &encTimer) == ESP_OK)
        esp_timer_start_periodic(encTimer, 1000);
    initMcp();
}

static void update() {
    uint32_t now = millis();
    if (vibActive && now - vibStart >= vibDuration) {
        digitalWrite(MOSFET_PIN, LOW);
        vibActive = false;
    }
    if (servoActive && !hallTest && !loadingHold && now - servoStart >= 800) {
        servo.release();
        servoActive = false;
    }
    if (mcpOK && now - lastMcp >= 50) {
        lastMcp = now;
        if (!readMcp()) {
            mcpOK = false;
            inputs = 0xffff;
            Serial.println("MCP read lost; re-probe with I.");
        }
    }
}

} // namespace board
