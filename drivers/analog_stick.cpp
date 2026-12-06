#include "analog_stick.hpp"

#include "hardware/adc.h"
#include "pico/time.h"

namespace gb::drivers {

AnalogStick::AnalogStick(const Config& config) : config_(config) {}

bool AnalogStick::isValidAdcPin(uint8_t pin) const noexcept {
    // ADC_BASE_PIN to 26 (RP2350A) lub 40 (RP2350B); NUM_ADC_CHANNELS to 4 lub 8.
    return pin >= ADC_BASE_PIN && pin < (ADC_BASE_PIN + NUM_ADC_CHANNELS);
}

bool AnalogStick::init() {
    if (!isValidAdcPin(config_.pinX) || !isValidAdcPin(config_.pinY)) {
        return false;
    }

    adc_init();
    adc_gpio_init(config_.pinX);
    adc_gpio_init(config_.pinY);

    initialized_ = true;
    calibrateCenter();
    lastSampleUs_ = time_us_32();
    return true;
}

uint16_t AnalogStick::readChannel(uint8_t pin) const noexcept {
    adc_select_input(pin - ADC_BASE_PIN);
    return adc_read();
}

void AnalogStick::calibrateCenter() {
    if (!initialized_) {
        return;
    }

    constexpr int kSamples = 16;
    int32_t sumX = 0;
    int32_t sumY = 0;

    for (int i = 0; i < kSamples; ++i) {
        sumX += readChannel(config_.pinX);
        sumY += readChannel(config_.pinY);
    }

    centerX_ = sumX / kSamples;
    centerY_ = sumY / kSamples;
    filteredX_ = centerX_;
    filteredY_ = centerY_;
}

int8_t AnalogStick::normalizeAxis(int32_t filtered, int32_t center, bool invert) const noexcept {
    int32_t delta = filtered - center;
    if (invert) {
        delta = -delta;
    }

    // Strefa martwa (deadzone) eliminuje luzy mechaniczne potencjometru.
    if (delta > -static_cast<int32_t>(config_.deadzoneRaw) &&
        delta < static_cast<int32_t>(config_.deadzoneRaw)) {
        return 0;
    }

    // Skalowanie do zakresu -100..100 z uwzględnieniem asymetrii środka.
    int32_t scaled = 0;
    if (delta > 0) {
        const int32_t maxSpan = static_cast<int32_t>(kAdcMax) - center - config_.deadzoneRaw;
        scaled = (maxSpan > 0) ? ((delta - config_.deadzoneRaw) * 100) / maxSpan : 100;
    } else {
        const int32_t minSpan = center - config_.deadzoneRaw;
        scaled = (minSpan > 0) ? ((delta + config_.deadzoneRaw) * 100) / minSpan : -100;
    }

    if (scaled > 100) return 100;
    if (scaled < -100) return -100;
    return static_cast<int8_t>(scaled);
}

void AnalogStick::updateAxisHysteresis(int8_t value, int8_t highTh, int8_t lowTh,
                                       bool& negDir, bool& posDir) noexcept {
    // Kierunek dodatni (np. prawo / góra)
    if (!posDir && value >= highTh) {
        posDir = true;
    } else if (posDir && value <= lowTh) {
        posDir = false;
    }

    // Kierunek ujemny (np. lewo / dół)
    if (!negDir && value <= -highTh) {
        negDir = true;
    } else if (negDir && value >= -lowTh) {
        negDir = false;
    }
}

void AnalogStick::update() {
    if (!initialized_) {
        return;
    }

    const uint32_t nowUs = time_us_32();
    if ((nowUs - lastSampleUs_) < config_.samplePeriodUs) {
        return;
    }
    lastSampleUs_ = nowUs;

    const int32_t rawX = readChannel(config_.pinX);
    const int32_t rawY = readChannel(config_.pinY);

    // Filtr dolnoprzepustowy EMA (alfa = 1/4) na liczbach całkowitych (bez float).
    filteredX_ = (filteredX_ * 3 + rawX) / 4;
    filteredY_ = (filteredY_ * 3 + rawY) / 4;

    normX_ = normalizeAxis(filteredX_, centerX_, config_.invertX);
    normY_ = normalizeAxis(filteredY_, centerY_, config_.invertY);

    updateAxisHysteresis(normX_, config_.dpadHighThreshold, config_.dpadLowThreshold,
                         dpad_.left, dpad_.right);
    updateAxisHysteresis(normY_, config_.dpadHighThreshold, config_.dpadLowThreshold,
                         dpad_.down, dpad_.up);
}

} // namespace gb::drivers
