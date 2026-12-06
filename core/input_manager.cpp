#include "input_manager.hpp"

namespace gb::core {

InputManager::InputManager(const Config& config)
    : config_(config), stick_(config.stick) {
    initButtonSlot(ButtonId::A, config_.pinA);
    initButtonSlot(ButtonId::B, config_.pinB);
    initButtonSlot(ButtonId::Select, config_.pinSelect);
    initButtonSlot(ButtonId::Start, config_.pinStart);
    initButtonSlot(ButtonId::Aux1, config_.pinAux1);
    initButtonSlot(ButtonId::Aux2, config_.pinAux2);
    initButtonSlot(ButtonId::Menu, config_.pinMenu);
}

void InputManager::initButtonSlot(ButtonId id, uint8_t pin) {
    if (pin == kUnassignedPin) {
        return;
    }

    drivers::TactSwitch::Config btnCfg{};
    btnCfg.pin = pin;
    btnCfg.activeLow = true;

    buttons_[static_cast<size_t>(id)].emplace(btnCfg);
}

bool InputManager::init() {
    bool allOk = stick_.init();

    for (auto& btn : buttons_) {
        if (btn.has_value()) {
            if (!btn->init()) {
                allOk = false;
            }
        }
    }

    return allOk;
}

void InputManager::update() {
    stick_.update();

    for (auto& btn : buttons_) {
        if (btn.has_value()) {
            btn->update();
        }
    }

    uint8_t mask = 0;

    // Kierunki D-Pada z gałki (z histerezą)
    const auto dpad = stick_.dpad();
    if (dpad.up)    mask |= JoypadBit::kUp;
    if (dpad.down)  mask |= JoypadBit::kDown;
    if (dpad.left)  mask |= JoypadBit::kLeft;
    if (dpad.right) mask |= JoypadBit::kRight;

    // Przyciski akcji Game Boya
    if (isButtonPressed(ButtonId::A))      mask |= JoypadBit::kA;
    if (isButtonPressed(ButtonId::B))      mask |= JoypadBit::kB;
    if (isButtonPressed(ButtonId::Select)) mask |= JoypadBit::kSelect;
    if (isButtonPressed(ButtonId::Start))  mask |= JoypadBit::kStart;

    joypadMask_ = mask;
}

bool InputManager::isButtonPressed(ButtonId id) const noexcept {
    const auto& btn = buttons_[static_cast<size_t>(id)];
    return btn.has_value() && btn->isPressed();
}

bool InputManager::wasButtonJustPressed(ButtonId id) const noexcept {
    const auto& btn = buttons_[static_cast<size_t>(id)];
    return btn.has_value() && btn->justPressed();
}

bool InputManager::wasButtonLongPressed(ButtonId id) const noexcept {
    const auto& btn = buttons_[static_cast<size_t>(id)];
    return btn.has_value() && btn->justLongPressed();
}

} // namespace gb::core
