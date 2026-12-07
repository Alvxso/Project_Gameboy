#pragma once

#include <cstddef>
#include <cstdint>

#include "hardware/spi.h"

namespace gb::drivers {

/**
 * @brief Tryb pracy zegara SPI (polaryzacja CPOL i faza CPHA).
 */
enum class SpiMode : uint8_t {
    Mode0 = 0, ///< CPOL = 0, CPHA = 0 (domyślny dla większości ekranów i FPGA)
    Mode1 = 1, ///< CPOL = 0, CPHA = 1
    Mode2 = 2, ///< CPOL = 1, CPHA = 0
    Mode3 = 3  ///< CPOL = 1, CPHA = 1
};

/**
 * @brief Sterownik sprzętowej magistrali SPI (spi0 / spi1) dla RP2350.
 *
 * Zapewnia czystą enkapsulację peryferium hardware_spi oraz opcjonalnego
 * kanału DMA dla szybkich transferów do wyświetlacza. Zarządzanie linią CS
 * odbywa się programowo, co pozwala na obsługę wielu urządzeń na jednej szynie
 * oraz nieprzerwane ramki wielobajtowe.
 */
class SpiBus {
public:
    /// Wartość oznaczająca nieużywany pin (np. MISO dla ekranu tylko do zapisu).
    static constexpr uint8_t kUnusedPin = 0xFF;

    /**
     * @brief Konfiguracja sprzętowa magistrali SPI.
     */
    struct Config {
        spi_inst_t* instance = spi0;    ///< Instancja sprzętowa (spi0 lub spi1)
        uint8_t pinSck = kUnusedPin;    ///< Pin zegara SCK
        uint8_t pinMosi = kUnusedPin;   ///< Pin danych Master -> Slave (TX)
        uint8_t pinMiso = kUnusedPin;   ///< Pin danych Slave -> Master (RX, opcjonalny)
        uint32_t baudrateHz = 1'000'000;///< Docelowa częstotliwość zegara SPI [Hz]
        SpiMode mode = SpiMode::Mode0;  ///< Tryb CPOL/CPHA
        bool enableDmaTx = false;       ///< Czy zarezerwować kanał DMA do wysyłania
    };

    explicit SpiBus(const Config& config);
    ~SpiBus();

    SpiBus(const SpiBus&) = delete;
    SpiBus& operator=(const SpiBus&) = delete;

    /**
     * @brief Inicjalizuje peryferium SPI, konfiguruje piny GPIO oraz opcjonalny kanał DMA.
     * @return true jeśli inicjalizacja przebiegła poprawnie.
     */
    bool init();

    /**
     * @brief Konfiguruje wskazany pin GPIO jako linię Chip Select (CS, aktywna stanem niskim).
     * @param csPin Numer pinu GPIO dla wybranego urządzenia Slave.
     */
    static void initCsPin(uint8_t csPin);

    /** @brief Aktywuje urządzenie Slave (ustawia CS w stan niski). */
    static void select(uint8_t csPin) noexcept;

    /** @brief Dezaktywuje urządzenie Slave (ustawia CS w stan wysoki). */
    static void deselect(uint8_t csPin) noexcept;

    /**
     * @brief Pełna transakcja dwukierunkowa (full-duplex) z automatycznym sterowaniem CS.
     *
     * Idealna do komunikacji z padem FPGA: jednocześnie wysyła komendy (np. wibracje)
     * i odbiera stan przycisków.
     *
     * @param csPin Pin CS urządzenia docelowego.
     * @param txData Bufor danych do wysłania (rozmiar >= length).
     * @param rxData Bufor na odebrane dane (rozmiar >= length).
     * @param length Liczba bajtów do wymiany.
     */
    void transfer(uint8_t csPin, const uint8_t* txData, uint8_t* rxData, size_t length);

    /**
     * @brief Wysyła blok danych (np. komendę lub małe parametry do ekranu).
     * @param csPin Pin CS urządzenia docelowego (lub kUnusedPin, jeśli CS sterowany ręcznie).
     * @param data Wskaźnik na bufor danych.
     * @param length Liczba bajtów do wysłania.
     */
    void write(uint8_t csPin, const uint8_t* data, size_t length);

    /**
     * @brief Rozpoczyna nieblokujący transfer DMA (przeznaczony dla bufora klatki ekranu).
     *
     * Uwaga: przed wywołaniem należy ręcznie aktywować CS (select), a po zakończeniu
     * transferu (gdy isBusy() zwróci false) podnieść CS (deselect). Bufor data musi
     * pozostać ważny w pamięci aż do zakończenia transferu.
     *
     * @param data Wskaźnik na bufor źródłowy w RAM.
     * @param length Liczba bajtów do wysłania.
     * @return true jeśli transfer DMA został uruchomiony.
     */
    bool writeDma(const uint8_t* data, size_t length);

    /** @brief Zwraca true, jeśli trwa transfer DMA lub rejestr przesuwny SPI nadal nadaje. */
    [[nodiscard]] bool isBusy() const noexcept;

    /** @brief Blokująco oczekuje na zakończenie bieżącego transferu DMA i opróżnienie FIFO SPI. */
    void waitIdle() const noexcept;

    /** @brief Zwraca rzeczywistą częstotliwość zegara SPI ustawioną przez dzielnik RP2350 [Hz]. */
    [[nodiscard]] uint32_t actualBaudrateHz() const noexcept { return actualBaudrateHz_; }

private:
    Config config_;
    uint32_t actualBaudrateHz_ = 0;
    int dmaTxChannel_ = -1;
    bool initialized_ = false;
};

} // namespace gb::drivers
