#pragma once

#include <cstddef>
#include <cstdint>

#include "hardware/pio.h"

namespace gb::drivers {

/**
 * @brief Sterownik wyjścia audio I2S (PIO + DMA) dla wzmacniacza MAX98357A.
 *
 * Generuje sygnały DIN, BCLK oraz LRCLK w standardzie Philips I2S (16-bit stereo)
 * za pomocą maszyny stanów PIO. Dane przesyłane są nieblokująco przez kanał DMA
 * z podwójnym buforem ping-pong (zero alokacji dynamicznej na stercie).
 * Obsługuje również sprzętowy przełącznik wyciszenia MUTE (active-LOW).
 */
class I2sAudio {
public:
    /// Maksymalna liczba ramek stereo w jednym transferze DMA (~11.6 ms przy 44.1 kHz).
    static constexpr size_t kMaxBufferFrames = 512;

    /// Wartość oznaczająca niepodłączony pin opcjonalny.
    static constexpr uint8_t kUnusedPin = 0xFF;

    /**
     * @brief Konfiguracja pinów i parametrów strumienia I2S.
     *
     * Wymaganie sprzętowe PIO: pin LRCLK (LRC) musi leżeć na kolejnym GPIO (pinBclk + 1).
     */
    struct Config {
        uint8_t pinDin = 9;             ///< IO9  -> DIN
        uint8_t pinBclk = 10;           ///< IO10 -> BCLK (LRC automatycznie na IO11)
        uint8_t pinMuteSwitch = 8;      ///< IO8  -> suwak MUTE (PULL_UP, zwarty do GND = wyciszenie)
        uint32_t sampleRateHz = 44'100; ///< Częstotliwość próbkowania [Hz]
        uint8_t initialVolume = 35;     ///< Początkowa głośność 0..100%
    };

    explicit I2sAudio(const Config& config);
    ~I2sAudio();

    I2sAudio(const I2sAudio&) = delete;
    I2sAudio& operator=(const I2sAudio&) = delete;

    /**
     * @brief Przydziela wolny blok PIO, maszynę stanów oraz kanał DMA i uruchamia I2S.
     * @return true jeśli inicjalizacja powiodła się.
     */
    bool init();

    /**
     * @brief Ustawia programową głośność wyjścia (skalowanie stałoprzecinkowe).
     * @param percent Zakres 0 (cisza) .. 100 (maksimum).
     */
    void setVolume(uint8_t percent) noexcept;

    /** @brief Zwraca bieżącą głośność (0..100%). */
    [[nodiscard]] uint8_t volume() const noexcept { return volumePercent_; }

    /**
     * @brief Natychmiast uruchamia oczekujący bufor, gdy poprzedni transfer DMA się zakończy.
     * Wywołuj często w pętli głównej.
     */
    void poll() noexcept;

    /**
     * @brief Ustawia programowe wyciszenie wyjścia (niezależne od suwaka sprzętowego).
     */
    void setMuted(bool muted) noexcept { muted_ = muted; }

    /**
     * @brief Sprawdza stan fizycznego przełącznika suwakowego MUTE (active-LOW).
     * @return true jeśli pinMuteSwitch jest zwarty do masy (GND).
     */
    [[nodiscard]] bool isHardwareMuted() const noexcept;

    /**
     * @brief Zwraca true, jeśli dźwięk jest wyciszony programowo LUB fizycznym suwakiem.
     */
    [[nodiscard]] bool isMuted() const noexcept { return muted_ || isHardwareMuted(); }

    /**
     * @brief Sprawdza, czy wolny bufor ping-pong jest gotowy na przyjęcie nowego bloku próbek.
     */
    [[nodiscard]] bool isReady() const noexcept;

    /**
     * @brief Wysyła blok próbek MONO (16-bit signed PCM), duplikując każdą próbkę na L i R.
     *
     * Funkcja jest nieblokująca — zwraca false, jeśli oba bufory są zajęte.
     *
     * @param samples Tablica próbek PCM 16-bit.
     * @param count Liczba próbek (1 .. kMaxBufferFrames).
     * @return true jeśli blok został przyjęty do wysłania przez DMA.
     */
    bool tryWriteMono(const int16_t* samples, size_t count);

    /**
     * @brief Wysyła blok próbek STEREO (format naprzemienny L, R, L, R — gotowy pod Walnut).
     *
     * @param interleavedLr Tablica o długości (2 * frameCount) próbek 16-bit.
     * @param frameCount Liczba ramek stereo (1 .. kMaxBufferFrames).
     * @return true jeśli blok został przyjęty do wysłania przez DMA.
     */
    bool tryWriteStereo(const int16_t* interleavedLr, size_t frameCount);

    /** @brief Wysyła blok ciszy (zer) przez DMA. */
    bool tryWriteSilence(size_t frameCount = kMaxBufferFrames);

    /** @brief Zwraca skonfigurowaną częstotliwość próbkowania [Hz]. */
    [[nodiscard]] uint32_t sampleRateHz() const noexcept { return config_.sampleRateHz; }

private:
    int16_t applyVolume(int16_t sample) const noexcept;
    void startDmaTransfer(const uint32_t* buffer, size_t frameCount);

    Config config_;
    PIO pio_ = nullptr;
    uint sm_ = 0;
    uint programOffset_ = 0;
    int dmaChannel_ = -1;
    bool initialized_ = false;
    bool muted_ = false;

    uint8_t volumePercent_ = 35;
    uint16_t volumeScale_ = 0; // Skala 0..256 (dzielenie przez 256 przez przesunięcie >> 8)

    // Podwójny bufor ping-pong (2 * 512 * 4 B = 4 KB SRAM)
    uint32_t buffers_[2][kMaxBufferFrames]{};
    uint8_t writeBufIdx_ = 0;
    bool hasPending_ = false;
    size_t pendingFrames_ = 0;
};

} // namespace gb::drivers
