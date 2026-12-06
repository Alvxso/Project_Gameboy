#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace gb::drivers {

/**
 * @brief Sterownik pojedynczego przycisku typu tact switch dla RP2350.
 *
 * Wykorzystuje przerwania sprzętowe GPIO (oba zbocza) do budzenia jawnej
 * maszyny stanów (FSM) z retriggerowalnym debouncingiem oraz detekcją
 * długiego przytrzymania (LongPress). Nie blokuje CPU i nie używa sterty.
 */
class TactSwitch {
public:
    /**
     * @brief Stany wewnętrznej maszyny stanów (FSM) przycisku.
     */
    enum class State : uint8_t {
        Idle,            ///< Przycisk zwolniony, oczekiwanie na przerwanie.
        DebouncePress,   ///< Filtracja drgań styków po wykryciu wciśnięcia.
        Pressed,         ///< Potwierdzone wciśnięcie przycisku.
        LongPress,       ///< Przycisk przytrzymany powyżej progu longPressUs.
        DebounceRelease  ///< Filtracja drgań styków po zwolnieniu.
    };

    /**
     * @brief Parametry konfiguracyjne przycisku.
     */
    struct Config {
        uint8_t pin;                   ///< Numer pinu GPIO na RP2350 (0-47).
        bool activeLow = true;         ///< true: PULL_UP zwierany do GND.
        uint32_t debounceUs = 20000;   ///< Czas stabilizacji styków [us] (domyślnie 20 ms).
        uint32_t longPressUs = 600000; ///< Czas dla zdarzenia LongPress [us] (0 = wyłączone).
    };

    /**
     * @brief Konstruktor z jawną konfiguracją sprzętową.
     * @param config Struktura konfiguracyjna pinu i czasów FSM.
     */
    explicit TactSwitch(const Config& config);

    TactSwitch(const TactSwitch&) = delete;
    TactSwitch& operator=(const TactSwitch&) = delete;

    /**
     * @brief Inicjalizuje pin GPIO, podciąganie oraz rejestruje przerwanie IRQ.
     * @return true jeśli inicjalizacja powiodła się, false przy błędnym numerze pinu.
     */
    bool init();

    /**
     * @brief Aktualizuje maszynę stanów przycisku (wywoływać cyklicznie w pętli głównej).
     *
     * Czyści jednorazowe flagi zdarzeń z poprzedniej iteracji i przetwarza
     * ewentualne przerwania oraz timery debouncingu w sposób nieblokujący.
     */
    void update();

    /** @brief Zwraca true, jeśli przycisk jest aktualnie stabilnie wciśnięty. */
    [[nodiscard]] bool isPressed() const noexcept {
        return state_ == State::Pressed || state_ == State::LongPress;
    }

    /** @brief Zwraca true wyłącznie w jednej iteracji po potwierdzonym wciśnięciu. */
    [[nodiscard]] bool justPressed() const noexcept { return justPressed_; }

    /** @brief Zwraca true wyłącznie w jednej iteracji po potwierdzonym zwolnieniu. */
    [[nodiscard]] bool justReleased() const noexcept { return justReleased_; }

    /** @brief Zwraca true wyłącznie w jednej iteracji po osiągnięciu progu LongPress. */
    [[nodiscard]] bool justLongPressed() const noexcept { return justLongPressed_; }

    /** @brief Zwraca aktualny stan FSM (przydatne w diagnostyce wejść). */
    [[nodiscard]] State state() const noexcept { return state_; }

    /** @brief Zwraca przypisany numer pinu GPIO. */
    [[nodiscard]] uint8_t pin() const noexcept { return config_.pin; }

private:
    static constexpr uint8_t kMaxGpioCount = 48; ///< Obsługa pełnej puli GPIO RP2350.

    /**
     * @brief Globalny dyspozytor przerwań GPIO dla Pico SDK.
     *
     * Pico SDK udostępnia jeden wspólny callback na rdzeń. Funkcja kieruje
     * przerwanie w czasie O(1) do odpowiedniej instancji klasy TactSwitch.
     */
    static void gpioIrqDispatcher(unsigned int gpio, uint32_t events);

    /**
     * @brief Minimalna procedura obsługi przerwania dla instancji (wykonywana w ISR).
     *
     * Zapisuje 32-bitowy znacznik czasu (atomowy odczyt/zapis na Cortex-M33,
     * odporny na rozerwanie danych) i podnosi flagę dla metody update().
     */
    void onEdgeIrq() noexcept;

    /** @brief Odczytuje surowy stan logiczny przycisku z uwzględnieniem polaryzacji. */
    [[nodiscard]] bool readRawPressed() const noexcept;

    Config config_;
    State state_ = State::Idle;
    bool wasLongPress_ = false;

    uint32_t stateTimestampUs_ = 0;
    uint32_t pressStartUs_ = 0;

    bool justPressed_ = false;
    bool justReleased_ = false;
    bool justLongPressed_ = false;

    std::atomic<bool> irqFlag_{false};
    std::atomic<uint32_t> lastIrqUs_{0};

    static std::array<TactSwitch*, kMaxGpioCount> instances_;
    static bool irqCallbackRegistered_;
};

} // namespace gb::drivers
