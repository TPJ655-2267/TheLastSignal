#pragma once
constexpr int MAX_VOLUME = 30;
int volumeLevel = MAX_VOLUME;
int track = 1;

// Standard DFPlayer serial frame with feedback disabled.
void sendCommand(uint8_t command, uint16_t value) {
    uint8_t frame[] = {0x7E,           0xFF, 6, command, 0, uint8_t(value >> 8),
                       uint8_t(value), 0,    0, 0xEF};
    uint16_t checksum = 0;
    for (int i = 1; i <= 6; ++i) {
        checksum -= frame[i];
    }
    frame[7] = checksum >> 8;
    frame[8] = checksum;
    Serial2.write(frame, sizeof(frame));
}

void play() {
    Serial.printf("Requesting /MP3/%04d.mp3 at volume %d\n", track, volumeLevel);
    sendCommand(0x12, track);
}

// One-loop event. Some modules return a physical file index, not the MP3 number.
bool playbackEnded = false;
void pollPlayer() {
    playbackEnded = false;
    static uint8_t response[10];
    static unsigned pos = 0;
    while (Serial2.available()) {
        uint8_t b = Serial2.read();
        if (!pos && b != 0x7E)
            continue;
        response[pos++] = b;
        if (pos == 10) {
            pos = 0;
            if (response[9] == 0xEF) {
                uint16_t sum = 0;
                for (int i = 1; i <= 6; ++i) sum += response[i];
                uint16_t checksum = uint16_t(response[7] << 8) | response[8];
                if (response[1] == 0xff && response[2] == 6 && response[3] == 0x3d &&
                    uint16_t(sum + checksum) == 0)
                    playbackEnded = true;
                Serial.printf("DFPlayer RX: event 0x%02X, value %u\n",
                              unsigned(response[3]),
                              unsigned(response[5] * 256 + response[6]));
            }
        }
    }
}
