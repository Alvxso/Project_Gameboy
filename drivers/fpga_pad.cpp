#include "fpga_pad.hpp"

namespace gb::drivers {

FpgaPad::FpgaPad(SpiBus& bus, const Config& config)
    : bus_(bus), config_(config) {}

bool FpgaPad::init() {
    if (config_.csPin == SpiBus::kUnusedPin) {
        return false;
    }

    SpiBus::initCsPin(config_.csPin);
    state_ = LinkState::Disconnected;
    buttonMask_ = 0x00;
    missedFrames_ = 0;
    lastPollUs_ = 0;
    rumbleEndUs_ = 0;
    return true;
}

bool FpgaPad::update(uint64_t nowUs) {
    if (state_ == LinkState::Uninitialized) {
        return false;
    }

    // Automatyczne wygaszanie czasowego impulsu haptycznego
    if (rumbleEndUs_ != 0 && nowUs >= rumbleEndUs_) {
        rumbleIntensity_ = 0;
        rumbleEndUs_ = 0;
    }

    // Nieblokujące taktowanie odczytów SPI zgodnie z pollIntervalUs
    if ((nowUs - lastPollUs_) < config_.pollIntervalUs) {
        return false;
    }
    lastPollUs_ = nowUs;

    const uint8_t txFrame[2] = { rumbleIntensity_, flags_ };
    uint8_t rxFrame[2] = { 0x00, 0x00 };

    bus_.transfer(config_.csPin, txFrame, rxFrame, sizeof(txFrame));
    processFrame(rxFrame[0], rxFrame[1]);

    return true;
}

void FpgaPad::setRumble(uint8_t intensity) noexcept {
    rumbleIntensity_ = intensity;
    rumbleEndUs_ = 0; // Tryb ciągły (bez automatycznego wygaszania)
}

void FpgaPad::pulseRumble(uint8_t intensity, uint32_t durationMs, uint64_t nowUs) noexcept {
    rumbleIntensity_ = intensity;
    rumbleEndUs_ = nowUs + static_cast<uint64_t>(durationMs) * 1'000ULL;
}

void FpgaPad::processFrame(uint8_t rxButtons, uint8_t rxMagic) noexcept {
    lastMagic_ = rxMagic;

    if (rxMagic == kExpectedMagic) {
        missedFrames_ = 0;
        state_ = LinkState::Connected;
        buttonMask_ = rxButtons;
        return;
    }

    // Histereza rozłączenia: pojedyncze zakłócenie na linii nie zrywa od razu stanu Connected
    if (missedFrames_ < kMaxMissedFrames) {
        ++missedFrames_;
    }

    if (missedFrames_ >= kMaxMissedFrames) {
        state_ = LinkState::Disconnected;
        buttonMask_ = 0x00; // Fail-safe: zwolnienie wszystkich przycisków
    }
}

} // namespace gb::drivers
