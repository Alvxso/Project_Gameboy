#include "spi_bus.hpp"
#include "fpga_pad.hpp"
#include "pico/time.h"

// Wewnątrz main() (inicjalizacja):
gb::drivers::SpiBus::Config padSpiCfg{};
padSpiCfg.instance = spi1;
padSpiCfg.pinSck = 14;
padSpiCfg.pinMosi = 15;
padSpiCfg.pinMiso = 12;
padSpiCfg.baudrateHz = 1'000'000;
padSpiCfg.mode = gb::drivers::SpiMode::Mode0;
padSpiCfg.enableDmaTx = false;

gb::drivers::SpiBus padSpi(padSpiCfg);
padSpi.init();

gb::drivers::FpgaPad::Config padCfg{};
padCfg.csPin = 13;
padCfg.pollIntervalUs = 2'000; // 500 Hz

gb::drivers::FpgaPad fpgaPad(padSpi, padCfg);
fpgaPad.init();

// W pętli głównej:
const uint64_t nowUs = time_us_64();
fpgaPad.update(nowUs);

// Ostateczna maska dla emulatora (lokalne przyciski + pad FPGA działają równolegle):
const uint8_t combinedMask = inputManager.getMask() | fpgaPad.buttonMask();
