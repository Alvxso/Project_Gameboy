#include <cstdio>

#include "pico/stdlib.h"
#include "pico/time.h"

#include "display.hpp"
#include "spi_bus.hpp"

int main() {
    stdio_init_all();

    gb::drivers::SpiBus::Config dispSpiCfg{};
    dispSpiCfg.instance = spi1;          // IO30 i IO31 należą do SPI1
    dispSpiCfg.pinSck = 30;              // CLK -> IO30
    dispSpiCfg.pinMosi = 31;             // DIN -> IO31
    dispSpiCfg.pinMiso = gb::drivers::SpiBus::kUnusedPin;
    dispSpiCfg.baudrateHz = 20'000'000;  // Bezpieczne 20 MHz na start (później można podnieść do 30-40 MHz)
    dispSpiCfg.mode = gb::drivers::SpiMode::Mode0;
    dispSpiCfg.enableDmaTx = true;

    gb::drivers::SpiBus dispSpi(dispSpiCfg);
    dispSpi.init();

    gb::drivers::Ili9341Display::Config dispCfg{};
    dispCfg.pinCs = gb::drivers::SpiBus::kUnusedPin; // CS zwarty na stałe do GND
    dispCfg.pinDc = 32;                              // DC  -> IO32
    dispCfg.pinRst = 33;                             // RST -> IO33
    dispCfg.pinBl = 34;                              // BL  -> IO34 (PWM9 A)
    dispCfg.rotation = gb::drivers::Ili9341Display::Rotation::Landscape90;

    gb::drivers::Ili9341Display display(dispSpi, dispCfg);
    display.init();


    // Tło "obudowy" Game Boya (ciemny granat)
    display.fillScreen(gb::drivers::Ili9341Display::toRgb565Be(15, 20, 35));

    // Statyczny bufor testowy 160x144 (rozdzielczość Game Boya = 46 KB w RAM)
    static uint16_t gbFrame[160 * 144];
    const uint16_t gbGreen = gb::drivers::Ili9341Display::toRgb565Be(155, 188, 15);
    const uint16_t gbDark  = gb::drivers::Ili9341Display::toRgb565Be(15, 56, 15);

    for (uint16_t y = 0; y < 144; ++y) {
        for (uint16_t x = 0; x < 160; ++x) {
            const bool border = (x < 4 || x >= 156 || y < 4 || y >= 140);
            gbFrame[y * 160 + x] = border ? gbDark : gbGreen;
        }
    }

    // Wyśrodkowane okno 160x144 na ekranie 320x240 -> (80, 48)
    display.drawBitmapDma(80, 48, 160, 144, gbFrame);
    display.waitIdle();

    uint8_t brightness = 100;
    int8_t step = -2;
    uint32_t lastFadeMs = to_ms_since_boot(get_absolute_time());

    while (true) {
        display.pollTransfer();

        const uint32_t nowMs = to_ms_since_boot(get_absolute_time());
        if ((nowMs - lastFadeMs) >= 30) {
            lastFadeMs = nowMs;
            brightness = static_cast<uint8_t>(brightness + step);
            if (brightness <= 20 || brightness >= 100) {
                step = static_cast<int8_t>(-step);
            }
            display.setBacklight(brightness);
        }
    }

    return 0;
}
