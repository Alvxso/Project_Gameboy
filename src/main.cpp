#include <array>
#include <cstdio>
#include "pico/stdlib.h"
#include "tact_switch.hpp"

using gb::drivers::TactSwitch;

int main() {
    stdio_init_all();

    std::array<TactSwitch, 6> buttons{{
        TactSwitch({.pin = 2}), // A
        TactSwitch({.pin = 3}), // B
        TactSwitch({.pin = 4}), // START
        TactSwitch({.pin = 5}), // SELECT
        TactSwitch({.pin = 6}), // MENU (z LongPress)
        TactSwitch({.pin = 7})  // STICK_SW
    }};

    for (auto& btn : buttons) {
        btn.init();
    }

    while (true) {
        for (auto& btn : buttons) {
            btn.update();
            if (btn.justPressed()) {
                printf("GPIO %u: PRESSED\n", btn.pin());
            }
            if (btn.justLongPressed()) {
                printf("GPIO %u: LONG PRESS\n", btn.pin());
            }
            if (btn.justReleased()) {
                printf("GPIO %u: RELEASED\n", btn.pin());
            }
        }
    }
}
