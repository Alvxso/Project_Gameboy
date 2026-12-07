#pragma once

#include <cstdint>

#include "spi_bus.hpp"

namespace gb::drivers {

/**
 * @brief Sterownik zewnętrznego pada opartego na układzie FPGA (Spartan-7).
 *
 * Realizuje nieblokujące, okresowe odpytywanie kontrolera po magistrali SPI
 * w trybie full-duplex. Zawiera maszynę stanów (FSM) nadzorującą stan połączenia
 * na podstawie bajtu kontrolnego (Magic Byte) oraz czasowe sterowanie haptyką
 * (silniczkiem wibracyjnym / diodą sygnalizacyjną).
 */
class FpgaPad {
public:
    /// Stały bajt identyfikacyjny odsyłany przez FPGA w Bajcie 1 ramki.
    static constexpr uint8_t kExpectedMagic = 0x5A;

    /// Liczba kolejnych błędnych ramek powodująca przejście w stan Disconnected.
    static constexpr uint8_t kMaxMissedFrames = 5;

    /**
     * @brief Stany maszyny stanów (FSM) połączenia z padem FPGA.
     */
    enum class LinkState : uint8_t {
        Uninitialized, ///< Sterownik nie został jeszcze zainicjalizowany
        Disconnected,  ///< Brak poprawnej odpowiedzi Magic Byte z FPGA
        Connected      ///< Aktywna, poprawna komunikacja z padem FPGA
    };

    /**
     * @brief Konfiguracja sterownika FpgaPad.
     */
    struct Config {
        uint8_t csPin = SpiBus::kUnusedPin; ///< Pin Chip Select (aktywny stanem niskim)
        uint32_t pollIntervalUs = 2'000;    ///< Okres odpytywania pada w us (domyślnie 500 Hz)
    };

    /**
     * @brief Tworzy instancję sterownika pada FPGA na wskazanej magistrali SPI.
     * @param bus Referencja do zainicjalizowanej magistrali SpiBus (np. spi1).
     * @param config Konfiguracja pinu CS i częstotliwości odpytywania.
     */
    FpgaPad(SpiBus& bus, const Config& config);

    /**
     * @brief Konfiguruje pin CS i przełącza FSM w stan początkowy (Disconnected).
     * @return true jeśli konfiguracja jest poprawna.
     */
    bool init();

    /**
     * @brief Nieblokująca aktualizacja stanu pada (wywoływać w głównej pętli).
     *
     * Pilnuje harmonogramu odpytywania (pollIntervalUs), wygasza czasowe impulsy
     * wibracji oraz aktualizuje maszynę stanów połączenia.
     *
     * @param nowUs Aktualny znacznik czasu systemu z time_us_64().
     * @return true jeśli w tym wywołaniu wykonano nową transakcję SPI.
     */
    bool update(uint64_t nowUs);

    /**
     * @brief Ustawia stałą intensywność wibracji (lub jasność testowej diody LED na FPGA).
     * @param intensity Wypełnienie PWM w zakresie 0 (wyłączone) .. 255 (maksimum).
     */
    void setRumble(uint8_t intensity) noexcept;

    /**
     * @brief Uruchamia nieblokujący impuls wibracji o zadanym czasie trwania.
     * @param intensity Siła wibracji (0..255).
     * @param durationMs Czas trwania impulsu w milisekundach.
     * @param nowUs Aktualny czas systemu z time_us_64().
     */
    void pulseRumble(uint8_t intensity, uint32_t durationMs, uint64_t nowUs) noexcept;

    /**
     * @brief Zwraca aktualną 8-bitową maskę przycisków (1 = wciśnięty).
     *
     * W stanie Disconnected zwraca zawsze 0x00, co zapobiega "zablokowaniu"
     * wciśniętego przycisku po przypadkowym odłączeniu kabla.
     */
    [[nodiscard]] uint8_t buttonMask() const noexcept { return buttonMask_; }

    /** @brief Zwraca aktualny stan maszyny stanów połączenia. */
    [[nodiscard]] LinkState state() const noexcept { return state_; }

    /** @brief Skrót sprawdzający, czy pad FPGA odpowiada poprawnie. */
    [[nodiscard]] bool isConnected() const noexcept { return state_ == LinkState::Connected; }

    /** @brief Zwraca ostatni odebrany bajt kontrolny (do celów diagnostycznych). */
    [[nodiscard]] uint8_t lastMagicByte() const noexcept { return lastMagic_; }

private:
    void processFrame(uint8_t rxButtons, uint8_t rxMagic) noexcept;

    SpiBus& bus_;
    Config config_;

    LinkState state_ = LinkState::Uninitialized;
    uint8_t buttonMask_ = 0x00;
    uint8_t rumbleIntensity_ = 0x00;
    uint8_t flags_ = 0x00;
    uint8_t lastMagic_ = 0x00;
    uint8_t missedFrames_ = 0;

    uint64_t lastPollUs_ = 0;
    uint64_t rumbleEndUs_ = 0;
};

} // namespace gb::drivers
