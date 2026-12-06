#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "analog_stick.hpp"
#include "tact_switch.hpp"

namespace gb::core {

/**
 * @brief Identyfikatory fizycznych przycisków zarządzanych przez InputManager.
 */
enum class ButtonId : uint8_t {
    A = 0,
    B,
    Select,
    Start,
    Aux1,   ///< Dodatkowy przycisk funkcyjny 1 (np. głośność - / Save).
    Aux2,   ///< Dodatkowy przycisk funkcyjny 2 (np. głośność + / Load).
    Menu,   ///< Przycisk SW na gałce analogowej (menu systemowe).
    Count
};

/**
 * @brief Maska bitowa 8 przycisków Game Boya (1 = wciśnięty).
 *
 * Układ bitów odpowiada standardowi używanemu w emulatorach Game Boya
 * (Peanut-GB / Walnut).
 */
namespace JoypadBit {
    constexpr uint8_t kA      = 1u << 0;
    constexpr uint8_t kB      = 1u << 1;
    constexpr uint8_t kSelect = 1u << 2;
    constexpr uint8_t kStart  = 1u << 3;
    constexpr uint8_t kRight  = 1u << 4;
    constexpr uint8_t kLeft   = 1u << 5;
    constexpr uint8_t kUp     = 1u << 6;
    constexpr uint8_t kDown   = 1u << 7;
} // namespace JoypadBit

/**
 * @brief Centralny menedżer wejść konsoli Game Boy.
 *
 * Agreguje gałkę analogową (mapowaną na D-Pad) oraz przyciski typu tact switch.
 * Nie używa alokacji dynamicznej na stercie (stałe bufory i std::optional)
 * i udostępnia gotową maskę bitową dla emulatora Walnut.
 */
class InputManager {
public:
    /// Wartość oznaczająca niepodłączony przycisk.
    static constexpr uint8_t kUnassignedPin = 0xFF;

    /**
     * @brief Pełna konfiguracja sprzętowa wszystkich wejść konsoli.
     */
    struct Config {
        drivers::AnalogStick::Config stick;
        uint8_t pinA = kUnassignedPin;
        uint8_t pinB = kUnassignedPin;
        uint8_t pinSelect = kUnassignedPin;
        uint8_t pinStart = kUnassignedPin;
        uint8_t pinAux1 = kUnassignedPin;
        uint8_t pinAux2 = kUnassignedPin;
        uint8_t pinMenu = kUnassignedPin;
    };

    explicit InputManager(const Config& config);

    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

    /**
     * @brief Inicjalizuje gałkę analogową oraz wszystkie przypisane przyciski.
     * @return true jeśli wszystkie skonfigurowane urządzenia uruchomiły się poprawnie.
     */
    bool init();

    /**
     * @brief Aktualizuje stan wszystkich sterowników i przelicza maskę joypada.
     */
    void update();

    /** @brief Zwraca maskę 8-bitową joypada w logice dodatniej (1 = wciśnięty). */
    [[nodiscard]] uint8_t joypadMask() const noexcept { return joypadMask_; }

    /** @brief Zwraca maskę 8-bitową w logice ujemnej (0 = wciśnięty) dla Walnuta. */
    [[nodiscard]] uint8_t walnutJoypadByte() const noexcept {
        return static_cast<uint8_t>(~joypadMask_);
    }

    /** @brief Zwraca true, jeśli dany przycisk jest aktualnie wciśnięty. */
    [[nodiscard]] bool isButtonPressed(ButtonId id) const noexcept;

    /** @brief Zwraca true tylko w jednej iteracji po wciśnięciu przycisku. */
    [[nodiscard]] bool wasButtonJustPressed(ButtonId id) const noexcept;

    /** @brief Zwraca true tylko w jednej iteracji po długim przytrzymaniu przycisku. */
    [[nodiscard]] bool wasButtonLongPressed(ButtonId id) const noexcept;

    /** @brief Znormalizowane wychylenie gałki (-100..100). */
    [[nodiscard]] int8_t stickX() const noexcept { return stick_.x(); }
    [[nodiscard]] int8_t stickY() const noexcept { return stick_.y(); }

private:
    static constexpr size_t kButtonCount = static_cast<size_t>(ButtonId::Count);

    void initButtonSlot(ButtonId id, uint8_t pin);

    Config config_;
    drivers::AnalogStick stick_;
    std::array<std::optional<drivers::TactSwitch>, kButtonCount> buttons_{};
    uint8_t joypadMask_ = 0;
};

} // namespace gb::core
