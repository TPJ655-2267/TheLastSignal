#pragma once
#include "Board.h"

// BANK=0. The panel owns OLATB. Never write back GPIOB input samples.
namespace patch {
constexpr uint8_t A = 1 << (JACK_B1 - 8);
constexpr uint8_t B = 1 << JACK_B2;
constexpr uint8_t one = 1 << (JACK_B3 - 8);
constexpr uint8_t two = 1 << (JACK_B4 - 8);
constexpr uint8_t ledBits = (1 << (PANEL_LED_1 - 8)) |
                            (1 << (PANEL_LED_2 - 8)) |
                            (1 << (PANEL_LED_3 - 8));
static int pairCode = -1;
static uint32_t checkedAt = 0;
static int lights = 0;
static bool configured = false;

static bool put(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(MCP_ADDRESS);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

static uint8_t ledLatch(int value) {
    uint8_t bits = uint8_t(value << 1) & ledBits;
    return PANEL_ACTIVE_HIGH ? bits : uint8_t(bits ^ ledBits);
}

static void fault() {
    configured = false;
    board::mcpOK = false;
    pairCode = -1;
    Serial.println("Panel offline. Press I to retry.");
}

static void begin() {
    pairCode = -1;
    configured = false;
    lights = 0;
    if (!board::mcpOK)
        return;
    // Preload idle HIGH through the two 1k resistors. GPA0..6 remain inputs.
    // GPB0 (channel C), GPB5 and GPB6 stay pulled up throughout scanning.
    if (!put(0x14, B) || !put(0x15, A | ledLatch(0)) ||
        !put(0x0D, one | two | 1) ||
        !put(0x00, uint8_t(~B)) || !put(0x01, uint8_t(~(A | ledBits)))) {
        fault();
        return;
    }
    configured = true;
}

static void setLights(int mask) {
    if (!configured || !board::mcpOK || lights == mask)
        return;
    if (put(0x15, A | ledLatch(mask)))
        lights = mask;
    else
        fault();
}

static int sense() {
    delayMicroseconds(180);
    Wire.beginTransmission(MCP_ADDRESS);
    Wire.write(uint8_t(0x13));
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(uint8_t(MCP_ADDRESS), uint8_t(1)) != 1)
        return -1;
    return (~Wire.read()) & (one | two);
}

// Socket numbers follow the panel labels B1 through B4.
// Probe each source separately. Reject stuck LOW inputs and ambiguous leads.
static int scan() {
    const uint8_t leds = ledLatch(lights);
    int idle = sense();
    if (idle != 0)
        return idle < 0 ? -1 : -2;
    if (!put(0x15, leds))
        return -1;
    int fromA = sense();
    if (!put(0x15, leds | A) || fromA < 0)
        return -1;
    if (!put(0x14, 0))
        return -1;
    int fromB = sense();
    if (!put(0x14, B) || fromB < 0)
        return -1;
    if (!fromA && !fromB)
        return 0;
    if (fromA && fromB)
        return -2;
    int target = fromA | fromB;
    if (target != one && target != two)
        return -2;
    return (fromA ? 10 : 20) + (target == one ? 3 : 4);
}

static const char* name(int code) {
    switch (code) {
    case 13: return "B1-B3";
    case 14: return "B1-B4";
    case 23: return "B2-B3";
    case 24: return "B2-B4";
    case 0: return "No valid pair";
    case -3: return "Idle";
    default: return "Check wiring";
    }
}

static void update() {
    if (!board::mcpOK || !configured) {
        pairCode = -1;
        return;
    }
    if (board::vibActive || board::servoActive || millis() - checkedAt < 80)
        return;
    checkedAt = millis();
    pairCode = scan();
    if (pairCode == -1) {
        put(0x14, B);
        put(0x15, A | ledLatch(lights));
        fault();
    }
}
} // namespace patch
