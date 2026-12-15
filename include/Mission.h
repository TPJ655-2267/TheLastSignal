#pragma once
#include "Pins.h"

namespace mission {
enum Stage { SelectA, Grip, Tune, Loading, Closing, Explore, Filters, Cable,
             Align, Ending, Stopping, Won, Standby };
const char* const titles[] = {
    "Choose A, B or C", "Handle", "Tuning", "Insert tape", "Closing", "B or C",
    "B / Filters", "C / Cable", "IR alignment", "Ending", "Stopping", "Complete", "Standby"
};
constexpr int pairs[] = {13, 14, 23, 24};
const char* const endings[] = {"STABLE","DISTORTED","HORROR","LOOP"};
constexpr uint32_t endingMs[] = {54910,47883,60814,80588};

inline int routeFor(int code) {
    for (int i = 0; i < 4; ++i)
        if (pairs[i] == code) return i;
    return -1;
}

struct Sample {
    int patchPair = 0, force = 4095, sw = 0, buttons = 0;
    long delta = 0;
    int hall = -1;
    bool confirm = false, beam = false, valid = true, finished = false;
};

struct Hold {
    bool active = false;
    uint32_t start = 0;
    bool met(bool condition, uint32_t now, uint32_t ms) {
        if (!condition) {
            active = false;
            return false;
        }
        if (!active) {
            active = true;
            start = now;
        }
        return now - start >= ms;
    }
};

struct Round {
    Stage stage = SelectA;
    int dial = 925, route = 0, locks = 0, lastCable = -1, lastKey = 0;
    bool released = false, loaded = false;
    bool keyReady = false, aligned = false;
    uint32_t since = 0;
    Hold key, pressure, tuning, vacant[3], seated[3], filters, cable, light;

    int readyMask = 0, detected = 0;

    void scanTape(int bits, uint32_t now) {
        detected = 0;
        for (int i = 0; i < 3; ++i) {
            const int mask = 1 << i;
            const bool high = (bits & mask) != 0;
            if (vacant[i].met(high, now, 200)) readyMask |= mask;
            if (seated[i].met((readyMask & mask) && !high, now, 500))
                detected |= mask;
        }
        loaded = detected != 0;
    }

    bool tuned() const { return dial >= 998 && dial <= 1002; }

    void enter(Stage next, uint32_t now) {
        stage = next;
        since = now;
        keyReady = key.active = false;
        aligned = light.active = false;
        filters.active = cable.active = false;
    }

    // A button held across a transition cannot confirm the following action.
    int channelPress(int bits, uint32_t now) {
        if (bits != lastKey) {
            key.active = false;
            lastKey = bits;
        }
        if (!bits) keyReady = true;
        if (key.met(keyReady && bits != 0, now, 55)) {
            keyReady = false;
            return bits;
        }
        return 0;
    }

    void update(const Sample& s, uint32_t now) {
        uint32_t age = now - since;
        if (stage == Won || stage == Standby) return;
        if (stage == Ending) {
            uint32_t length = endingMs[route];
            if ((s.finished && age >= length - 1200) || age >= length + 1800)
                enter(Stopping, now);
            return;
        }
        if (stage == Stopping) {
            if (age >= 500) enter(Won, now);
            return;
        }
        if (stage == Closing) {
            if (age >= 1000) enter(Explore, now);
            return;
        }
        if (!s.valid) {
            keyReady = key.active = loaded = false;
            tuning.active = pressure.active = false;
            for (int i = 0; i < 3; ++i) vacant[i].active = seated[i].active = false;
            detected = 0;
            if (stage == Loading) readyMask = 0;
            filters.active = cable.active = false;
            locks &= 1;
            if (stage == Align) enter(Explore, now);
            return;
        }
        if ((locks & 1) && s.hall >= 0 && (stage != Loading || age >= 900)) scanTape(s.hall, now);
        // Both station settings stay live, even during final alignment.
        int selected = routeFor(s.patchPair);
        if (s.sw != 5) locks &= ~2;
        if (selected != lastCable || selected < 0 || ((locks & 1) && stage != Loading && !loaded)) {
            locks &= ~4;
            cable.active = false;
            lastCable = selected;
        }
        // Any channel may be explored before the bay opens.
        if (stage != Loading && stage != Align) {
            int pressed = channelPress(s.buttons, now);
            if (pressed == 4 && !(locks & 1) && stage != Grip && stage != Tune) {
                released = false;
                enter(Grip, now);
            }
            if ((pressed == 2 && stage != Filters) || (pressed == 1 && stage != Cable)) {
                pressure.active = tuning.active = false;
                enter(pressed == 2 ? Filters : Cable, now);
            }
        }
        if (stage == SelectA) return;
        if (stage == Grip) {
            bool down = FSR_DECREASES ? s.force <= FSR_DEFAULT_THRESHOLD
                                      : s.force >= FSR_DEFAULT_THRESHOLD;
            if (!down) released = true;
            if (pressure.met(released && down, now, 400)) enter(Tune, now);
            return;
        }
        if (stage == Tune) {
            long next = dial + s.delta;
            dial = next < 880 ? 880 : next > 1080 ? 1080 : next;
            if (tuning.met(tuned(), now, 1500)) {
                locks |= 1;
                enter(Loading, now);
            }
            return;
        }
        if (stage == Loading) {
            if (!loaded) {
                keyReady = key.active = false;
            } else if (channelPress(s.buttons, now) == 4) {
                enter(Closing, now);
            }
            return;
        }

        if (stage == Align) {
            if (locks != 7) {
                enter((locks & 2) ? Cable : Filters, now);
                return;
            }
            // A break revokes permission, even during a button press.
            aligned = light.met(!s.beam, now, 1000);
            if (aligned && s.confirm) enter(Ending, now);
            return;
        }
        if (filters.met(stage == Filters && s.sw == 5, now, 500)) locks |= 2;
        if (cable.met(stage == Cable && selected >= 0 && (!(locks & 1) || loaded), now, 650)) {
            route = selected;
            locks |= 4;
        }
        if (locks == 7) enter(Align, now);
    }
};
} // namespace mission
