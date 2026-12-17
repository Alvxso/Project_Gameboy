// Third-party file / AI generated 

#pragma once

#include <cstddef>
#include <cstdint>

#include "spi_bus.hpp"

namespace gb::drivers {

/**
 * @brief Sterownik wyświetlacza TFT 240x320 na kontrolerze ILI9341 (SPI + DMA).
 *
 * Wykorzystuje wstrzykniętą magistralę SpiBus (zalecane spi0 z enableDmaTx = true)
 * do nieblokującego wysyłania prostokątnych obszarów obrazu w formacie RGB565
 * (big-endian) oraz sprzętowy PWM do płynnej regulacji podświetlenia (BL).
 */
class Ili9341Display {
public:
    static constexpr uint16_t kNativeWidth = 240;
    static constexpr uint16_t kNativeHeight = 320;

    /**
     * @brief Orientacja obrazu (mapowana na rejestr MADCTL kontrolera ILI9341).
     */
    enum class Rotation : uint8_t {
        Portrait0 = 0,    ///< 240x320 (złącze na dole)
        Landscape90 = 1,  ///< 320x240 (poziomo - domyślna pod Game Boya)
        Portrait180 = 2,  ///< 240x320 (odwrócona)
        Landscape270 = 3  ///< 320x240 (poziomo odwrócona)
    };

    /**
     * @brief Konfiguracja pinów sterujących wyświetlacza.
     */
    struct Config {
        uint8_t pinCs = SpiBus::kUnusedPin;  ///< Pin Chip Select (aktywny stanem niskim)
        uint8_t pinDc = SpiBus::kUnusedPin;  ///< Pin Data/Command (0 = komenda, 1 = dane)
        uint8_t pinRst = SpiBus::kUnusedPin; ///< Pin Reset (aktywny stanem niskim, opcjonalny)
        uint8_t pinBl = SpiBus::kUnusedPin;  ///< Pin podświetlenia PWM (opcjonalny)
        Rotation rotation = Rotation::Landscape90;
    };

    /**
     * @brief Tworzy sterownik wyświetlacza pracujący na wskazanej magistrali SpiBus.
     * @param bus Referencja do zainicjalizowanej magistrali SPI (z włączonym DMA TX).
     * @param config Konfiguracja pinów CS, DC, RST, BL oraz orientacji.
     */
    Ili9341Display(SpiBus& bus, const Config& config);

    /**
     * @brief Wykonuje reset sprzętowy, sekwencję startową ILI9341 i konfiguruje PWM podświetlenia.
     *
     * Uwaga: zawiera wymagane przez notę katalogową opóźnienia startowe (ok. 250 ms),
     * dlatego należy ją wywołać jednorazowo podczas startu systemu.
     *
     * @return true jeśli konfiguracja jest poprawna i ekran został zainicjalizowany.
     */
    bool init();

    /**
     * @brief Zmienia orientację wyświetlacza oraz aktualizuje logiczne wymiary width()/height().
     * @param rotation Docelowa orientacja obrazu.
     */
    void setRotation(Rotation rotation);

    /**
     * @brief Ustawia jasność podświetlenia ekranu za pomocą sprzętowego PWM.
     * @param percent Jasność w zakresie 0 (wyłączone) .. 100 (maksimum).
     */
    void setBacklight(uint8_t percent) noexcept;

    /**
     * @brief Rozpoczyna nieblokujący transfer DMA bufora pikseli do zadanego okna.
     *
     * Bufor pixelsBe musi zawierać (w * h) pikseli RGB565 w kolejności big-endian
     * (patrz toRgb565Be) i pozostać niezmodyfikowany w RAM aż isBusy() zwróci false.
     *
     * @param x Współrzędna X lewego górnego rogu.
     * @param y Współrzędna Y lewego górnego rogu.
     * @param w Szerokość okna w pikselach.
     * @param h Wysokość okna w pikselach.
     * @param pixelsBe Wskaźnik na bufor pikseli RGB565 (big-endian).
     * @return true jeśli transfer DMA został uruchomiony.
     */
    bool drawBitmapDma(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint16_t* pixelsBe);

    /**
     * @brief Obsługuje zakończenie bieżącego transferu DMA (podnosi linię CS po opróżnieniu FIFO).
     *
     * Wywoływać cyklicznie w głównej pętli programu lub przed kolejnym rysowaniem.
     */
    void pollTransfer() noexcept;

    /** @brief Zwraca true, jeśli trwa wysyłanie danych przez DMA lub SPI FIFO. */
    [[nodiscard]] bool isBusy() noexcept;

    /** @brief Blokująco oczekuje na zakończenie bieżącego transferu DMA i zwalnia linię CS. */
    void waitIdle() noexcept;

    /**
     * @brief Wypełnia wskazany prostokąt jednolitym kolorem (bez alokacji na stercie).
     * @param x, y, w, h Współrzędne i wymiary prostokąta.
     * @param colorBe Kolor RGB565 w kolejności big-endian (z toRgb565Be).
     */
    void fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t colorBe);

    /** @brief Wypełnia cały ekran zadanym kolorem RGB565 (big-endian). */
    void fillScreen(uint16_t colorBe);

    /** @brief Aktualna szerokość ekranu w pikselach (zależna od orientacji). */
    [[nodiscard]] uint16_t width() const noexcept { return width_; }

    /** @brief Aktualna wysokość ekranu w pikselach (zależna od orientacji). */
    [[nodiscard]] uint16_t height() const noexcept { return height_; }

    /**
     * @brief Konwertuje kolor RGB888 na format RGB565 w kolejności big-endian (gotowy pod DMA SPI).
     */
    [[nodiscard]] static constexpr uint16_t toRgb565Be(uint8_t r, uint8_t g, uint8_t b) noexcept {
        const uint16_t rgb565 = static_cast<uint16_t>(
            ((r & 0xF8U) << 8) |
            ((g & 0xFCU) << 3) |
            (b >> 3)
        );
        return static_cast<uint16_t>((rgb565 >> 8) | (rgb565 << 8));
    }

private:
    void hardwareReset();
    void initBacklightPwm();
    void writeCommand(uint8_t cmd);
    void writeCommandWithData(uint8_t cmd, const uint8_t* data, size_t len);
    void setAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);

    SpiBus& bus_;
    Config config_;

    uint16_t width_ = kNativeWidth;
    uint16_t height_ = kNativeHeight;
    uint32_t blSlice_ = 0;
    uint32_t blChannel_ = 0;
    bool initialized_ = false;
    bool dmaTransferActive_ = false;
};

} // namespace gb::drivers
