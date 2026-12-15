#pragma once
#include <Arduino.h>
// Final stripboard map, 2026-12-13. NOT the original custom PCB.
constexpr int ENCODER_A = 36, ENCODER_B = 39, FSR_PIN = 34, IR_SENSOR_PIN = 25, RED_BUTTON_PIN = 13;
constexpr int RGB_RED = 32, RGB_GREEN = 26, RGB_BLUE = 27, SERVO_PIN = 33,
              MOSFET_PIN = 14;
constexpr int I2C_SDA = 16, I2C_SCL = 17, MCP_ADDRESS = 0x20;
constexpr int MCP_HALL_1 = 0, MCP_TOGGLE_1 = 2, MCP_TOGGLE_2 = 3,
              MCP_TOGGLE_3 = 4, MCP_CHANNEL_A = 5, MCP_CHANNEL_B = 6, MCP_CHANNEL_C = 8;
constexpr int DFPLAYER_RX = 22, DFPLAYER_TX = 23, TFT_CS = 5, TFT_DC = 19, TFT_CLK = 18,
              TFT_MOSI = 21, TFT_MISO = -1, TFT_RST = -1;
constexpr bool RGB_COMMON_ANODE =
    true; // VERIFY actual LED. Change to false for common cathode.
constexpr int IR_BROKEN_LEVEL = LOW; // verify with live readings
constexpr int HALL_ACTIVE_LEVEL = LOW;
constexpr bool ENC_REVERSE = false;
constexpr int ENC_STEPS_PER_CLICK = 4;
constexpr bool FSR_DECREASES = true;
constexpr int FSR_DEFAULT_THRESHOLD =
    1800; // provisional, measure idle/pressed before enabling game
constexpr int SERVO_MIN = 0, SERVO_MAX = 180;
constexpr int SERVO_CLOSED = 30,
              SERVO_OPEN =
                  60; // provisional, calibrate unloaded before connecting mechanism


// B1 and B2 each require 1k in series.
// Socket A (B1) = GPB4 pin 5. Socket B (B2) = GPA7 pin 28.
// Socket 1 (B3) = GPB6 pin 7. Socket 2 (B4) = GPB5 pin 6.
constexpr int JACK_B1 = 12, JACK_B2 = 7, JACK_B3 = 14, JACK_B4 = 13;
constexpr int PANEL_LED_1 = 9, PANEL_LED_2 = 10, PANEL_LED_3 = 11;
constexpr bool PANEL_ACTIVE_HIGH = true;
constexpr int MCP_HALL_2 = 1;
constexpr int HALL_3_PIN = 4;
constexpr int HALL_4_PIN = 35; // unused
