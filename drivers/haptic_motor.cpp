#include "haptic_motor.hpp"

#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "pico/time.h"

namespace gb::drivers {

HapticMotor::HapticMotor(uint8_t pin) {
    pin_ = pin;
    slice_ = 0;
    channel_ = 0;
    timerActive_ = false;
    startTimeMs_ = 0;
    durationMs_ = 0;
}

void HapticMotor::init() {
    // Przełączamy pin w tryb sprzętowego PWM
    gpio_set_function(pin_, GPIO_FUNC_PWM);

    // Pobieramy numer bloku i kanału PWM dla tego pinu (dla GPIO 0: slice 0, kanał A)
    slice_ = pwm_gpio_to_slice_num(pin_);
    channel_ = pwm_gpio_to_channel(pin_);

    // Zegar RP2350 (150 MHz) dzielimy przez 100 -> 1.5 MHz.
    // Licznik liczy od 0 do 99 (100 kroków), co daje 15 kHz i skalę 0-100%.
    pwm_set_clkdiv(slice_, 100.0f);
    pwm_set_wrap(slice_, 99);

    // Na start silniczek wyłączony
    pwm_set_chan_level(slice_, channel_, 0);
    pwm_set_enabled(slice_, true);
}

void HapticMotor::setPower(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }

    timerActive_ = false;
    pwm_set_chan_level(slice_, channel_, percent);
}

void HapticMotor::vibrate(uint8_t percent, uint32_t durationMs) {
    setPower(percent);

    // Jeśli moc lub czas to 0, nie ma potrzeby uruchamiać timera
    if (percent == 0 || durationMs == 0) {
        return;
    }

    startTimeMs_ = to_ms_since_boot(get_absolute_time());
    durationMs_ = durationMs;
    timerActive_ = true;
}

void HapticMotor::stop() {
    setPower(0);
}

void HapticMotor::update() {
    if (!timerActive_) {
        return;
    }

    uint32_t nowMs = to_ms_since_boot(get_absolute_time());

    // Jeśli minął zadany czas, wyłączamy silniczek
    if ((nowMs - startTimeMs_) >= durationMs_) {
        stop();
    }
}

} // namespace gb::drivers
