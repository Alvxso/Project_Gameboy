#pragma once

#include <cstdint>

namespace gb::drivers {

/**
 * @brief Prosty sterownik silniczka wibracyjnego (Grove Vibration Motor) na sprzętowym PWM.
 *
 * Pozwala ustawiać moc wibracji w procentach (0..100%) oraz uruchamiać
 * krótkie impulsy czasowe bez blokowania działania emulatora.
 */
class HapticMotor {
public:
    /**
     * @brief Tworzy sterownik dla podanego pinu GPIO.
     * @param pin Numer pinu GPIO (np. 0 dla PWM0 A).
     */
    HapticMotor(uint8_t pin);

    /**
     * @brief Konfiguruje sprzętowy PWM na wybranym pinie.
     */
    void init();

    /**
     * @brief Ustawia stałą siłę wibracji (tryb ciągły).
     * @param percent Moc w zakresie 0 (wyłączony) .. 100 (maksimum).
     */
    void setPower(uint8_t percent);

    /**
     * @brief Uruchamia wibrację na określony czas bez blokowania programu.
     * @param percent Moc wibracji (0..100%).
     * @param durationMs Czas trwania w milisekundach.
     */
    void vibrate(uint8_t percent, uint32_t durationMs);

    /**
     * @brief Natychmiast wyłącza silniczek i zatrzymuje odliczanie czasu.
     */
    void stop();

    /**
     * @brief Sprawdza, czy minął czas wibracji (wywoływać w głównej pętli).
     */
    void update();

private:
    uint8_t pin_;          // Numer pinu GPIO
    uint32_t slice_;       // Numer bloku (slice) PWM w RP2350
    uint32_t channel_;     // Kanał PWM (A lub B)

    bool timerActive_;     // Czy trwa obecnie czasowy impuls wibracji
    uint32_t startTimeMs_; // Czas startu impulsu [ms]
    uint32_t durationMs_;  // Ile ms ma trwać impuls
};

} // namespace gb::drivers
