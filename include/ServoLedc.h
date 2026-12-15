#pragma once
// Small servo driver on the ESP32 LEDC timer (works on Arduino core 2.x and 3.x).
// No pulses are sent until the first move() -> the servo does not jump at power-up.
#include <Arduino.h>

class ServoLedc {
  public:
    void begin(int pin, int channel = 4) {
        pin_ = pin;
        ch_ = channel;
        pinMode(pin_, OUTPUT);
        digitalWrite(pin_, LOW); // no pulses = servo stays where it is
    }

    // Move to an angle (0..180). Attaches the PWM the first time.
    void write(int deg) {
        deg = constrain(deg, 0, 180);
        if (!attached_)
            attach();
        angle_ = deg;
        uint32_t us = 1000 + (uint32_t)deg * 1000 / 180;
        uint32_t duty = (us * 65535UL) / 20000UL; // 16-bit duty at 50 Hz (20 ms)
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcWrite(pin_, duty);
#else
        ledcWrite(ch_, duty);
#endif
    }

    // Stop sending pulses (servo goes limp but keeps its position).
    void release() {
        if (!attached_)
            return;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcWrite(pin_, 0);
#else
        ledcWrite(ch_, 0);
#endif
    }

    int angle() const {
        return angle_;
    }

    bool everMoved() const {
        return attached_;
    }

  private:
    void attach() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcAttach(pin_, 50, 16);
#else
        ledcSetup(ch_, 50, 16);
        ledcAttachPin(pin_, ch_);
#endif
        attached_ = true;
    }

    int pin_ = -1, ch_ = 4, angle_ = -1;
    bool attached_ = false;
};
