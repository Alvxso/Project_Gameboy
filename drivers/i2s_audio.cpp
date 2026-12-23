// Third-party file / AI generated 

#include "i2s_audio.hpp"

#include <algorithm>
#include <cstring>

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "i2s_audio.pio.h"

namespace gb::drivers {

I2sAudio::I2sAudio(const Config& config) : config_(config) {
    setVolume(config.initialVolume);
}

I2sAudio::~I2sAudio() {
    if (dmaChannel_ >= 0) {
        dma_channel_abort(static_cast<uint>(dmaChannel_));
        dma_channel_unclaim(static_cast<uint>(dmaChannel_));
        dmaChannel_ = -1;
    }
    if (initialized_ && pio_ != nullptr) {
        pio_sm_set_enabled(pio_, sm_, false);
        pio_remove_program_and_unclaim_sm(&i2s_out_program, pio_, sm_, programOffset_);
        pio_ = nullptr;
        initialized_ = false;
    }
}

bool I2sAudio::init() {
    if (initialized_ || config_.sampleRateHz == 0) {
        return false;
    }

    const uint8_t pinLrclk = static_cast<uint8_t>(config_.pinBclk + 1);
    const uint8_t minPin = std::min(config_.pinDin, config_.pinBclk);
    const uint8_t maxPin = std::max(config_.pinDin, pinLrclk);
    const uint8_t pinSpan = static_cast<uint8_t>(maxPin - minPin + 1);

    // Automatyczny przydział wolnego PIO i SM (wspiera pełny zakres GPIO na RP2350B)
    const bool pioOk = pio_claim_free_sm_and_add_program_for_gpio_range(
        &i2s_out_program, &pio_, &sm_, &programOffset_, minPin, pinSpan, true);
    if (!pioOk) {
        return false;
    }

    dmaChannel_ = dma_claim_unused_channel(false);
    if (dmaChannel_ < 0) {
        pio_remove_program_and_unclaim_sm(&i2s_out_program, pio_, sm_, programOffset_);
        pio_ = nullptr;
        return false;
    }

    pio_gpio_init(pio_, config_.pinDin);
    pio_gpio_init(pio_, config_.pinBclk);
    pio_gpio_init(pio_, pinLrclk);

    pio_sm_set_consecutive_pindirs(pio_, sm_, config_.pinDin, 1, true);
    pio_sm_set_consecutive_pindirs(pio_, sm_, config_.pinBclk, 2, true);

    pio_sm_config smCfg = i2s_out_program_get_default_config(programOffset_);
    sm_config_set_out_pins(&smCfg, config_.pinDin, 1);
    sm_config_set_sideset_pins(&smCfg, config_.pinBclk);

    // Przesuwanie w lewo (MSB first), autopull po 32 bitach (16-bit L + 16-bit R)
    sm_config_set_out_shift(&smCfg, false, true, 32);

    // Połączenie FIFO RX+TX w 8-elementowe TX FIFO (większa odporność na opóźnienia CPU)
    sm_config_set_fifo_join(&smCfg, PIO_FIFO_JOIN_TX);

    // Program PIO wykonuje dokładnie 64 cykle na jedną ramkę stereo (32 bity * 2 cykle/bit)
    const float clkDiv = static_cast<float>(clock_get_hz(clk_sys)) /
                         (static_cast<float>(config_.sampleRateHz) * 64.0f);
    sm_config_set_clkdiv(&smCfg, clkDiv);

    pio_sm_init(pio_, sm_, programOffset_ + i2s_out_offset_entry_point, &smCfg);
    pio_sm_set_enabled(pio_, sm_, true);

    // Opcjonalny przełącznik suwakowy MUTE (PULL_UP, zwarcie do GND = wyciszenie)
    if (config_.pinMuteSwitch != kUnusedPin) {
        gpio_init(config_.pinMuteSwitch);
        gpio_set_dir(config_.pinMuteSwitch, GPIO_IN);
        gpio_pull_up(config_.pinMuteSwitch);
    }

    writeBufIdx_ = 0;
    hasPending_ = false;
    pendingFrames_ = 0;
    initialized_ = true;
    return true;
}

void I2sAudio::setVolume(uint8_t percent) noexcept {
    if (percent > 100) {
        percent = 100;
    }
    volumePercent_ = percent;
    volumeScale_ = static_cast<uint16_t>((static_cast<uint32_t>(percent) * 256U) / 100U);
}

bool I2sAudio::isHardwareMuted() const noexcept {
    if (!initialized_ || config_.pinMuteSwitch == kUnusedPin) {
        return false;
    }
    return !gpio_get(config_.pinMuteSwitch); // Active-LOW: GND = MUTE
}

void I2sAudio::poll() noexcept {
    if (!initialized_ || !hasPending_ || dmaChannel_ < 0) {
        return;
    }
    if (!dma_channel_is_busy(static_cast<uint>(dmaChannel_))) {
        startDmaTransfer(buffers_[writeBufIdx_], pendingFrames_);
        writeBufIdx_ ^= 1U;
        hasPending_ = false;
    }
}

bool I2sAudio::isReady() const noexcept {
    if (!initialized_ || dmaChannel_ < 0) {
        return false;
    }
    return !hasPending_;
}

int16_t I2sAudio::applyVolume(int16_t sample) const noexcept {
    if (volumeScale_ == 0) {
        return 0;
    }
    const int32_t scaled = (static_cast<int32_t>(sample) * static_cast<int32_t>(volumeScale_)) >> 8;
    return static_cast<int16_t>(scaled);
}

void I2sAudio::startDmaTransfer(const uint32_t* buffer, size_t frameCount) {
    const uint ch = static_cast<uint>(dmaChannel_);
    dma_channel_config cfg = dma_channel_get_default_config(ch);
    channel_config_set_transfer_data_size(&cfg, DMA_SIZE_32);
    channel_config_set_dreq(&cfg, pio_get_dreq(pio_, sm_, true));
    channel_config_set_read_increment(&cfg, true);
    channel_config_set_write_increment(&cfg, false);

    dma_channel_configure(
        ch,
        &cfg,
        &pio_->txf[sm_],
        buffer,
        static_cast<uint32_t>(frameCount),
        true
    );
}

bool I2sAudio::tryWriteMono(const int16_t* samples, size_t count) {
    poll();
    if (!isReady() || samples == nullptr || count == 0 || count > kMaxBufferFrames) {
        return false;
    }

    if (isMuted()) {
        return tryWriteSilence(count);
    }

    uint32_t* dst = buffers_[writeBufIdx_];
    for (size_t i = 0; i < count; ++i) {
        const uint16_t u = static_cast<uint16_t>(applyVolume(samples[i]));
        dst[i] = (static_cast<uint32_t>(u) << 16) | u;
    }

    pendingFrames_ = count;
    hasPending_ = true;
    poll();
    return true;
}

bool I2sAudio::tryWriteStereo(const int16_t* interleavedLr, size_t frameCount) {
    poll();
    if (!isReady() || interleavedLr == nullptr || frameCount == 0 || frameCount > kMaxBufferFrames) {
        return false;
    }

    if (isMuted()) {
        return tryWriteSilence(frameCount);
    }

    uint32_t* dst = buffers_[writeBufIdx_];
    for (size_t i = 0; i < frameCount; ++i) {
        const uint16_t left = static_cast<uint16_t>(applyVolume(interleavedLr[2 * i]));
        const uint16_t right = static_cast<uint16_t>(applyVolume(interleavedLr[2 * i + 1]));
        dst[i] = (static_cast<uint32_t>(left) << 16) | right;
    }

    pendingFrames_ = frameCount;
    hasPending_ = true;
    poll();
    return true;
}

bool I2sAudio::tryWriteSilence(size_t frameCount) {
    poll();
    if (!isReady() || frameCount == 0 || frameCount > kMaxBufferFrames) {
        return false;
    }

    uint32_t* dst = buffers_[writeBufIdx_];
    std::memset(dst, 0, frameCount * sizeof(uint32_t));

    pendingFrames_ = frameCount;
    hasPending_ = true;
    poll();
    return true;
}

} // namespace gb::drivers
