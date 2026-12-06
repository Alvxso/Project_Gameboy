#include <cstdio>

#include "pico/stdlib.h"
#include "pico/time.h"

#include "input_manager.hpp"

int main() {
    stdio_init_all();

    gb::core::InputManager::Config inputCfg{};
    inputCfg.stick.pinX = 40;
    inputCfg.stick.pinY = 41;
    inputCfg.stick.invertX = false;
    inputCfg.stick.invertY = true;

    // Komplet przycisków IO2..IO8 (IO8 = SW na gałce analogowej)
    inputCfg.pinA      = 2;
    inputCfg.pinB      = 3;
    inputCfg.pinSelect = 4;
    inputCfg.pinStart  = 5;
    inputCfg.pinAux1   = 6;
    inputCfg.pinAux2   = 7;
    inputCfg.pinMenu   = 8;

    gb::core::InputManager input(inputCfg);

    while (!stdio_usb_connected()) {
        sleep_ms(100);
    }
    sleep_ms(200);

    if (!input.init()) {
        std::printf("BLAD: Inicjalizacja InputManager nie powiodla sie!\n");
    } else {
        std::printf("OK: InputManager gotowy (Gałka 40/41 + przyciski IO2..IO8)\n");
    }

    uint8_t lastMask = 0xFF;

    while (true) {
        input.update();

        // Przyciski funkcyjne i systemowe (IO6, IO7, IO8)
        if (input.wasButtonJustPressed(gb::core::ButtonId::Aux1)) {
            std::printf("[IO6] AUX1 (np. Glosnosc - / Save)\n");
        }
        if (input.wasButtonJustPressed(gb::core::ButtonId::Aux2)) {
            std::printf("[IO7] AUX2 (np. Glosnosc + / Load)\n");
        }
        if (input.wasButtonJustPressed(gb::core::ButtonId::Menu)) {
            std::printf("[IO8] MENU (SW na galce)\n");
        }
        if (input.wasButtonLongPressed(gb::core::ButtonId::Menu)) {
            std::printf("[IO8] MENU LONG PRESS -> Powrot do wyboru ROM\n");
        }

        // Maska 8-bitowa dla emulatora Walnut (D-Pad + A/B/Select/Start)
        const uint8_t mask = input.joypadMask();
        if (mask != lastMask) {
            lastMask = mask;
            std::printf("Mask: 0x%02X (Walnut: 0x%02X) | U:%d D:%d L:%d R:%d | A:%d B:%d SEL:%d STA:%d\n",
                        mask,
                        input.walnutJoypadByte(),
                        (mask & gb::core::JoypadBit::kUp) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kDown) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kLeft) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kRight) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kA) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kB) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kSelect) ? 1 : 0,
                        (mask & gb::core::JoypadBit::kStart) ? 1 : 0);
        }
    }
}
