#pragma once

#include <cstdint>

namespace gb::drivers {

/**
 * @brief Cyfrowy stan kierunków (mapowanie gałki na D-Pad Game Boya).
 */
struct DPadState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
};

/**
 * @brief Sterownik dwuosiowej gałki analogowej (ADC) dla RP2350.
 *
 * Wykonuje nieblokujący odczyt przetwornika ADC (12-bit), filtrację
 * dolnoprzepustową (EMA), kalibrację punktu spoczynkowego, obsługę strefy
 * martwej (deadzone) oraz konwersję na kierunki D-Pada z histerezą.
 */
class AnalogStick {
public:
    /**
     * @brief Parametry konfiguracyjne gałki analogowej.
     */
    struct Config {
        uint8_t pinX;                  ///< Pin GPIO z obsługą ADC dla osi X.
        uint8_t pinY;                  ///< Pin GPIO z obsługą ADC dla osi Y.
        bool invertX = false;          ///< Odwrócenie kierunku osi X.
        bool invertY = false;          ///< Odwrócenie kierunku osi Y.
        uint32_t samplePeriodUs = 5000;///< Okres próbkowania ADC [us] (domyślnie 5 ms = 200 Hz).
        uint16_t deadzoneRaw = 180;    ///< Strefa martwa wokół środka [jednostki ADC 0..4095].
        int8_t dpadHighThreshold = 55; ///< Próg załączenia kierunku D-Pad [%] (histereza górna).
        int8_t dpadLowThreshold = 35;  ///< Próg wyłączenia kierunku D-Pad [%] (histereza dolna).
    };

    explicit AnalogStick(const Config& config);

    /**
     * @brief Inicjalizuje peryferium ADC, piny GPIO oraz kalibruje środek gałki.
     * @return true jeśli piny obsługują ADC i inicjalizacja się powiodła.
     */
    bool init();

    /**
     * @brief Kalibruje punkt neutralny (środek) na podstawie uśrednionych próbek.
     *
     * Wywoływać, gdy gałka jest w pozycji spoczynkowej (puszczona).
     */
    void calibrateCenter();

    /**
     * @brief Nieblokująca aktualizacja odczytów ADC i stanu D-Pada.
     *
     * Wywoływać cyklicznie w pętli głównej. Rzeczywisty odczyt następuje
     * tylko co samplePeriodUs mikrosekund.
     */
    void update();

    /** @brief Znormalizowana pozycja osi X w zakresie -100..100 (0 = środek). */
    [[nodiscard]] int8_t x() const noexcept { return normX_; }

    /** @brief Znormalizowana pozycja osi Y w zakresie -100..100 (0 = środek). */
    [[nodiscard]] int8_t y() const noexcept { return normY_; }

    /** @brief Zwraca aktualny stan kierunków D-Pada z uwzględnieniem histerezy. */
    [[nodiscard]] DPadState dpad() const noexcept { return dpad_; }

private:
    static constexpr uint16_t kAdcMax = 4095;
    static constexpr uint16_t kAdcDefaultCenter = 2048;

    [[nodiscard]] bool isValidAdcPin(uint8_t pin) const noexcept;
    [[nodiscard]] uint16_t readChannel(uint8_t pin) const noexcept;
    [[nodiscard]] int8_t normalizeAxis(int32_t filtered, int32_t center, bool invert) const noexcept;
    static void updateAxisHysteresis(int8_t value, int8_t highTh, int8_t lowTh,
                                     bool& negDir, bool& posDir) noexcept;

    Config config_;
    bool initialized_ = false;
    uint32_t lastSampleUs_ = 0;

    int32_t centerX_ = kAdcDefaultCenter;
    int32_t centerY_ = kAdcDefaultCenter;

    int32_t filteredX_ = kAdcDefaultCenter;
    int32_t filteredY_ = kAdcDefaultCenter;

    int8_t normX_ = 0;
    int8_t normY_ = 0;
    DPadState dpad_{};
};

} // namespace gb::drivers
