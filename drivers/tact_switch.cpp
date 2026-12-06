#include "tact_switch.hpp"

#include "hardware/gpio.h"
#include "pico/time.h"

namespace gb::drivers {

std::array<TactSwitch*, TactSwitch::kMaxGpioCount> TactSwitch::instances_{};
bool TactSwitch::irqCallbackRegistered_ = false;

TactSwitch::TactSwitch(const Config& config) : config_(config) {}

bool TactSwitch::init() {
    if (config_.pin >= kMaxGpioCount) {
        return false;
    }

    gpio_init(config_.pin);
    gpio_set_dir(config_.pin, GPIO_IN);

    if (config_.activeLow) {
        gpio_pull_up(config_.pin);
    } else {
        gpio_pull_down(config_.pin);
    }

    instances_[config_.pin] = this;

    constexpr uint32_t kEdgeMask = GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE;
    if (!irqCallbackRegistered_) {
        gpio_set_irq_enabled_with_callback(config_.pin, kEdgeMask, true, &TactSwitch::gpioIrqDispatcher);
        irqCallbackRegistered_ = true;
    } else {
        gpio_set_irq_enabled(config_.pin, kEdgeMask, true);
    }

    return true;
}

void TactSwitch::gpioIrqDispatcher(unsigned int gpio, uint32_t /*events*/) {
    if (gpio < kMaxGpioCount && instances_[gpio] != nullptr) {
        instances_[gpio]->onEdgeIrq();
    }
}

void TactSwitch::onEdgeIrq() noexcept {
    lastIrqUs_.store(time_us_32(), std::memory_order_relaxed);
    irqFlag_.store(true, std::memory_order_release);
}

bool TactSwitch::readRawPressed() const noexcept {
    const bool level = gpio_get(config_.pin);
    return config_.activeLow ? !level : level;
}

void TactSwitch::update() {
    justPressed_ = false;
    justReleased_ = false;
    justLongPressed_ = false;

    // Atomowe pobranie i wyzerowanie flagi gwarantuje brak utraconych przerwań.
    const bool hadEdge = irqFlag_.exchange(false, std::memory_order_acq_rel);
    const uint32_t edgeUs = lastIrqUs_.load(std::memory_order_relaxed);

    // Pobranie czasu po odczycie flagi gwarantuje nowUs >= edgeUs (brak niedomiaru).
    const uint32_t nowUs = time_us_32();

    switch (state_) {
        case State::Idle:
            if (hadEdge) {
                stateTimestampUs_ = edgeUs;
                state_ = State::DebouncePress;
            }
            break;

        case State::DebouncePress:
            if (hadEdge) {
                // Każde kolejne drganie styku przesuwa koniec okna stabilizacji.
                stateTimestampUs_ = edgeUs;
            }
            if ((nowUs - stateTimestampUs_) >= config_.debounceUs) {
                if (readRawPressed()) {
                    state_ = State::Pressed;
                    pressStartUs_ = nowUs;
                    justPressed_ = true;
                } else {
                    state_ = State::Idle;
                }
            }
            break;

        case State::Pressed:
            if (hadEdge) {
                wasLongPress_ = false;
                stateTimestampUs_ = edgeUs;
                state_ = State::DebounceRelease;
            } else if (config_.longPressUs > 0 && (nowUs - pressStartUs_) >= config_.longPressUs) {
                state_ = State::LongPress;
                justLongPressed_ = true;
            }
            break;

        case State::LongPress:
            if (hadEdge) {
                wasLongPress_ = true;
                stateTimestampUs_ = edgeUs;
                state_ = State::DebounceRelease;
            }
            break;

        case State::DebounceRelease:
            if (hadEdge) {
                stateTimestampUs_ = edgeUs;
            }
            if ((nowUs - stateTimestampUs_) >= config_.debounceUs) {
                if (!readRawPressed()) {
                    state_ = State::Idle;
                    justReleased_ = true;
                } else {
                    // Fałszywe zakłócenie przy przytrzymanym przycisku - powrót bez dublowania zdarzeń.
                    state_ = wasLongPress_ ? State::LongPress : State::Pressed;
                }
            }
            break;
    }
}

} // namespace gb::drivers
