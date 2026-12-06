#include <cstdio>

#include "hardware/adc.h"

#include "pico/stdlib.h"
#include "pico/time.h"

#include "analog_stick.hpp"
#include "tact_switch.hpp"

int main() {
    stdio_init_all();

    // Konfiguracja gałki analogowej: VRx = GPIO 40, VRy = GPIO 41
    gb::drivers::AnalogStick stick({
        .pinX = 40,
        .pinY = 41,
        .invertX = false,
        .invertY = true,
    });

    // Konfiguracja przycisku w gałce: SW = GPIO 8 (zwierany do GND)
    gb::drivers::TactSwitch stickButton({
        .pin = 8,
        .activeLow = true,
    });

    // Krótka pauza na start USB, żeby nie przegapić komunikatu o ewentualnym błędzie
   // Płytka czeka, aż klikniesz "Start Monitoring" w VS Code
    while (!stdio_usb_connected()) {
        sleep_ms(100);
    }
    sleep_ms(200);
    std::printf("START! ADC_BASE_PIN = %d\n", ADC_BASE_PIN);


    if (!stick.init()) {
        std::printf("BLAD: stick.init() nie powiodlo sie! Sprawdz PICO_RP2350A=0 w CMakeLists.txt\n");
    } else {
        std::printf("OK: Gałka analogowa zainicjalizowana (GPIO 40, 41)\n");
    }

    if (!stickButton.init()) {
        std::printf("BLAD: stickButton.init() nie powiodlo sie!\n");
    } else {
        std::printf("OK: Przycisk SW zainicjalizowany (GPIO 8)\n");
    }

    uint32_t lastPrintMs = 0;

    while (true) {
        stick.update();
        stickButton.update();

        // Zdarzenia przycisku SW w gałce
        if (stickButton.justPressed()) {
            std::printf("[SW] PRESSED\n");
        }
        if (stickButton.justLongPressed()) {
            std::printf("[SW] LONG PRESS\n");
        }
        if (stickButton.justReleased()) {
            std::printf("[SW] RELEASED\n");
        }

        // Wypisywanie pozycji gałki co 150 ms (nieblokujące, bez sleep_ms)
        const uint32_t nowMs = to_ms_since_boot(get_absolute_time());
        if ((nowMs - lastPrintMs) >= 150) {
            lastPrintMs = nowMs;
            const auto dpad = stick.dpad();

            std::printf("X:%4d  Y:%4d | D-Pad: %c%c%c%c\n",
                        stick.x(),
                        stick.y(),
                        dpad.up ? 'U' : '-',
                        dpad.down ? 'D' : '-',
                        dpad.left ? 'L' : '-',
                        dpad.right ? 'R' : '-');
        }
    }
}
