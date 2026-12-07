#include "spi_bus.hpp"

#include "hardware/dma.h"
#include "hardware/gpio.h"

namespace gb::drivers {

SpiBus::SpiBus(const Config& config) : config_(config) {}

SpiBus::~SpiBus() {
    if (dmaTxChannel_ >= 0) {
        dma_channel_abort(static_cast<uint>(dmaTxChannel_));
        dma_channel_unclaim(static_cast<uint>(dmaTxChannel_));
        dmaTxChannel_ = -1;
    }
    if (initialized_ && config_.instance != nullptr) {
        spi_deinit(config_.instance);
    }
}

bool SpiBus::init() {
    if (config_.instance == nullptr ||
        config_.pinSck == kUnusedPin ||
        config_.pinMosi == kUnusedPin) {
        return false;
    }

    actualBaudrateHz_ = spi_init(config_.instance, config_.baudrateHz);

    const spi_cpol_t cpol =
        (config_.mode == SpiMode::Mode2 || config_.mode == SpiMode::Mode3)
            ? SPI_CPOL_1
            : SPI_CPOL_0;

    const spi_cpha_t cpha =
        (config_.mode == SpiMode::Mode1 || config_.mode == SpiMode::Mode3)
            ? SPI_CPHA_1
            : SPI_CPHA_0;

    spi_set_format(config_.instance, 8, cpol, cpha, SPI_MSB_FIRST);

    gpio_set_function(config_.pinSck, GPIO_FUNC_SPI);
    gpio_set_function(config_.pinMosi, GPIO_FUNC_SPI);

    if (config_.pinMiso != kUnusedPin) {
        gpio_set_function(config_.pinMiso, GPIO_FUNC_SPI);
    }

    if (config_.enableDmaTx) {
        // Rezerwacja wolnego kanału DMA bez paniki (bezpieczne przy emulacji Walnut)
        dmaTxChannel_ = dma_claim_unused_channel(false);
        if (dmaTxChannel_ < 0) {
            return false;
        }
    }

    initialized_ = true;
    return true;
}

void SpiBus::initCsPin(uint8_t csPin) {
    if (csPin == kUnusedPin) {
        return;
    }
    gpio_init(csPin);
    gpio_set_dir(csPin, GPIO_OUT);
    gpio_put(csPin, true); // Stan spoczynkowy wysoki (nieaktywny)
}

void SpiBus::select(uint8_t csPin) noexcept {
    if (csPin != kUnusedPin) {
        gpio_put(csPin, false);
    }
}

void SpiBus::deselect(uint8_t csPin) noexcept {
    if (csPin != kUnusedPin) {
        gpio_put(csPin, true);
    }
}

void SpiBus::transfer(uint8_t csPin, const uint8_t* txData, uint8_t* rxData, size_t length) {
    if (!initialized_ || txData == nullptr || rxData == nullptr || length == 0) {
        return;
    }

    waitIdle();
    select(csPin);
    spi_write_read_blocking(config_.instance, txData, rxData, length);
    deselect(csPin);
}

void SpiBus::write(uint8_t csPin, const uint8_t* data, size_t length) {
    if (!initialized_ || data == nullptr || length == 0) {
        return;
    }

    waitIdle();
    select(csPin);
    spi_write_blocking(config_.instance, data, length);
    deselect(csPin);
}

bool SpiBus::writeDma(const uint8_t* data, size_t length) {
    if (!initialized_ || dmaTxChannel_ < 0 || data == nullptr || length == 0) {
        return false;
    }

    if (isBusy()) {
        return false;
    }

    const uint ch = static_cast<uint>(dmaTxChannel_);
    dma_channel_config cfg = dma_channel_get_default_config(ch);
    channel_config_set_transfer_data_size(&cfg, DMA_SIZE_8);
    channel_config_set_dreq(&cfg, spi_get_dreq(config_.instance, true));
    channel_config_set_read_increment(&cfg, true);
    channel_config_set_write_increment(&cfg, false);

    dma_channel_configure(
        ch,
        &cfg,
        &spi_get_hw(config_.instance)->dr, // Rejestr danych TX peryferium SPI
        data,
        static_cast<uint32_t>(length),
        true // Natychmiastowy start transferu
    );

    return true;
}

bool SpiBus::isBusy() const noexcept {
    const bool dmaActive =
        (dmaTxChannel_ >= 0) && dma_channel_is_busy(static_cast<uint>(dmaTxChannel_));
    const bool spiActive = initialized_ && spi_is_busy(config_.instance);
    return dmaActive || spiActive;
}

void SpiBus::waitIdle() const noexcept {
    while (isBusy()) {
        tight_loop_contents();
    }
}

} // namespace gb::drivers
