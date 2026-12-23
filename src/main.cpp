#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "pico/stdlib.h"
#include "i2s_audio.hpp"

namespace {

constexpr uint32_t kSampleRate = 44'100;

namespace Note {
    constexpr uint16_t kRest = 0;
    // Bas (oktawa 3 i 4 — dobrze słyszalna na głośniku 1W 8Ohm)
    constexpr uint16_t kC3   = 131;
    constexpr uint16_t kD3   = 147;
    constexpr uint16_t kE3   = 165;
    constexpr uint16_t kF3   = 175;
    constexpr uint16_t kGb3  = 185;
    constexpr uint16_t kG3   = 196;
    constexpr uint16_t kAb3  = 208;
    constexpr uint16_t kA3   = 220;
    constexpr uint16_t kBb3  = 233;
    constexpr uint16_t kB3   = 247;
    constexpr uint16_t kC4   = 262;
    constexpr uint16_t kD4   = 294;
    constexpr uint16_t kE4   = 330;
    constexpr uint16_t kF4   = 349;
    // Melodia
    constexpr uint16_t kG4   = 392;
    constexpr uint16_t kGs4  = 415;
    constexpr uint16_t kA4   = 440;
    constexpr uint16_t kBb4  = 466;
    constexpr uint16_t kB4   = 494;
    constexpr uint16_t kC5   = 523;
    constexpr uint16_t kD5   = 587;
    constexpr uint16_t kDs5  = 622;
    constexpr uint16_t kE5   = 659;
    constexpr uint16_t kF5   = 698;
    constexpr uint16_t kFs5  = 740;
    constexpr uint16_t kG5   = 784;
    constexpr uint16_t kA5   = 880;
    constexpr uint16_t kC6   = 1047;
} // namespace Note

struct Step {
    uint16_t freqHz;
    uint8_t ticks; // 6 ticków = ćwierćnuta, 3 = ósemka, 4 = triola ćwierćnutowa
};

/**
 * @brief Dwukanałowy syntezator NES (Super Mario Bros. Overworld).
 *
 * - Kanał 1 (melodia): fala prostokątna 25% duty (brzmienie NES Pulse) z krótkim wygaszaniem
 * - Kanał 2 (bas): fala trójkątna (brzmienie NES Triangle)
 * - 32-bitowy akumulator fazy (DDS) zapewnia idealny strój każdej nuty bez użycia float.
 */
class MarioSynth {
public:
    int16_t nextSample() noexcept {
        const int32_t lead = stepChannel(lead_, kLeadTrack, kLeadLen, false);
        const int32_t bass = stepChannel(bass_, kBassTrack, kBassLen, true);
        return static_cast<int16_t>(std::clamp<int32_t>(lead + bass, -32767, 32767));
    }

private:
    // 200 BPM: 1 tick = 50 ms (2205 próbek przy 44.1 kHz), 6 ticków = 300 ms
    static constexpr uint32_t kTickSamples = 2'205;
    static constexpr uint32_t kGapSamples  = 450; // ~10 ms przerwy artykulacyjnej między nutami
    static constexpr uint32_t kFadeSamples = 128; // ~2.9 ms łagodnego startu/końca (bez klików)

    // Oba tracki mają dokładnie po 432 ticki (zero rozjeżdżania się w pętli)
    static constexpr Step kLeadTrack[] = {
        // Intro (48 ticków)
        {Note::kE5, 3}, {Note::kE5, 3}, {Note::kRest, 3}, {Note::kE5, 3},
        {Note::kRest, 3}, {Note::kC5, 3}, {Note::kE5, 6},
        {Note::kG5, 6}, {Note::kRest, 6}, {Note::kG4, 6}, {Note::kRest, 6},

        // Część A (96 ticków)
        {Note::kC5, 6}, {Note::kRest, 3}, {Note::kG4, 3}, {Note::kRest, 6}, {Note::kE4, 6},
        {Note::kRest, 3}, {Note::kA4, 6}, {Note::kB4, 6}, {Note::kBb4, 3}, {Note::kA4, 6},
        {Note::kG4, 4}, {Note::kE5, 4}, {Note::kG5, 4}, {Note::kA5, 6}, {Note::kF5, 3}, {Note::kG5, 3},
        {Note::kRest, 3}, {Note::kE5, 6}, {Note::kC5, 3}, {Note::kD5, 3}, {Note::kB4, 6}, {Note::kRest, 3},

        // Część A — powtórzenie (96 ticków)
        {Note::kC5, 6}, {Note::kRest, 3}, {Note::kG4, 3}, {Note::kRest, 6}, {Note::kE4, 6},
        {Note::kRest, 3}, {Note::kA4, 6}, {Note::kB4, 6}, {Note::kBb4, 3}, {Note::kA4, 6},
        {Note::kG4, 4}, {Note::kE5, 4}, {Note::kG5, 4}, {Note::kA5, 6}, {Note::kF5, 3}, {Note::kG5, 3},
        {Note::kRest, 3}, {Note::kE5, 6}, {Note::kC5, 3}, {Note::kD5, 3}, {Note::kB4, 6}, {Note::kRest, 3},

        // Część B (192 ticki)
        {Note::kRest, 6}, {Note::kG5, 3}, {Note::kFs5, 3}, {Note::kF5, 3}, {Note::kDs5, 6}, {Note::kE5, 3},
        {Note::kRest, 3}, {Note::kGs4, 3}, {Note::kA4, 3}, {Note::kC5, 6}, {Note::kA4, 3}, {Note::kC5, 3}, {Note::kD5, 3},
        {Note::kRest, 6}, {Note::kG5, 3}, {Note::kFs5, 3}, {Note::kF5, 3}, {Note::kDs5, 6}, {Note::kE5, 3},
        {Note::kRest, 3}, {Note::kC6, 6}, {Note::kC6, 3}, {Note::kC6, 6}, {Note::kRest, 6},

        {Note::kRest, 6}, {Note::kG5, 3}, {Note::kFs5, 3}, {Note::kF5, 3}, {Note::kDs5, 6}, {Note::kE5, 3},
        {Note::kRest, 3}, {Note::kGs4, 3}, {Note::kA4, 3}, {Note::kC5, 6}, {Note::kA4, 3}, {Note::kC5, 3}, {Note::kD5, 3},
        {Note::kRest, 6}, {Note::kDs5, 6}, {Note::kRest, 3}, {Note::kD5, 6}, {Note::kRest, 3},
        {Note::kC5, 6}, {Note::kRest, 18},
    };

    static constexpr Step kBassTrack[] = {
        // Intro (48 ticków)
        {Note::kD3, 3}, {Note::kD3, 3}, {Note::kRest, 3}, {Note::kD3, 3},
        {Note::kRest, 3}, {Note::kD3, 3}, {Note::kD3, 6},
        {Note::kG3, 6}, {Note::kRest, 6}, {Note::kG3, 6}, {Note::kRest, 6},

        // Część A (96 ticków)
        {Note::kG3, 6}, {Note::kRest, 3}, {Note::kE3, 3}, {Note::kRest, 6}, {Note::kC3, 6},
        {Note::kRest, 3}, {Note::kF3, 6}, {Note::kG3, 6}, {Note::kGb3, 3}, {Note::kF3, 6},
        {Note::kE3, 4}, {Note::kC4, 4}, {Note::kE4, 4}, {Note::kF4, 6}, {Note::kD4, 3}, {Note::kE4, 3},
        {Note::kRest, 3}, {Note::kC4, 6}, {Note::kA3, 3}, {Note::kB3, 3}, {Note::kG3, 6}, {Note::kRest, 3},

        // Część A — powtórzenie (96 ticków)
        {Note::kG3, 6}, {Note::kRest, 3}, {Note::kE3, 3}, {Note::kRest, 6}, {Note::kC3, 6},
        {Note::kRest, 3}, {Note::kF3, 6}, {Note::kG3, 6}, {Note::kGb3, 3}, {Note::kF3, 6},
        {Note::kE3, 4}, {Note::kC4, 4}, {Note::kE4, 4}, {Note::kF4, 6}, {Note::kD4, 3}, {Note::kE4, 3},
        {Note::kRest, 3}, {Note::kC4, 6}, {Note::kA3, 3}, {Note::kB3, 3}, {Note::kG3, 6}, {Note::kRest, 3},

        // Część B (192 ticki)
        {Note::kC3, 6}, {Note::kRest, 3}, {Note::kG3, 6}, {Note::kRest, 3}, {Note::kC4, 6},
        {Note::kF3, 6}, {Note::kRest, 3}, {Note::kC4, 6}, {Note::kC4, 3}, {Note::kF3, 6},
        {Note::kC3, 6}, {Note::kRest, 3}, {Note::kG3, 6}, {Note::kRest, 3}, {Note::kC4, 6},
        {Note::kRest, 3}, {Note::kG3, 6}, {Note::kG3, 3}, {Note::kG3, 6}, {Note::kRest, 6},

        {Note::kC3, 6}, {Note::kRest, 3}, {Note::kG3, 6}, {Note::kRest, 3}, {Note::kC4, 6},
        {Note::kF3, 6}, {Note::kRest, 3}, {Note::kC4, 6}, {Note::kC4, 3}, {Note::kF3, 6},
        {Note::kAb3, 6}, {Note::kRest, 3}, {Note::kBb3, 6}, {Note::kRest, 3}, {Note::kG3, 6},
        {Note::kC4, 6}, {Note::kG3, 6}, {Note::kG3, 6}, {Note::kC3, 6},
    };

    static constexpr size_t kLeadLen = sizeof(kLeadTrack) / sizeof(kLeadTrack[0]);
    static constexpr size_t kBassLen = sizeof(kBassTrack) / sizeof(kBassTrack[0]);

    struct ChannelState {
        size_t idx;
        uint32_t total = 1;
        uint32_t left = 0;
        uint32_t phase = 0;
        uint32_t phaseInc = 0;
    };

    static constexpr uint32_t freqToPhaseInc(uint16_t freqHz) noexcept {
        return (freqHz == 0)
            ? 0U
            : static_cast<uint32_t>((static_cast<uint64_t>(freqHz) << 32) / kSampleRate);
    }

    int32_t stepChannel(ChannelState& ch, const Step* track, size_t len, bool isTriangle) noexcept {
        if (ch.left == 0) {
            ch.idx = (ch.idx + 1U) % len;
            ch.total = static_cast<uint32_t>(track[ch.idx].ticks) * kTickSamples;
            ch.left = ch.total;
            ch.phaseInc = freqToPhaseInc(track[ch.idx].freqHz);
        }
        --ch.left;

        if (ch.phaseInc == 0 || ch.left < kGapSamples) {
            return 0;
        }

        ch.phase += ch.phaseInc;
        const uint32_t activeLen = ch.total - kGapSamples;
        const uint32_t activeLeft = ch.left - kGapSamples;
        const uint32_t elapsed = activeLen - activeLeft;

        // Obwiednia: szybki start i naturalne lekkie wygaszanie
        int32_t env = isTriangle
            ? 6200
            : (4800 + static_cast<int32_t>((4400ULL * activeLeft) / activeLen));

        if (elapsed < kFadeSamples) {
            env = static_cast<int32_t>((static_cast<int64_t>(env) * elapsed) >> 7);
        } else if (activeLeft < kFadeSamples) {
            env = static_cast<int32_t>((static_cast<int64_t>(env) * activeLeft) >> 7);
        }

        if (isTriangle) {
            const uint8_t p = static_cast<uint8_t>(ch.phase >> 24);
            const int32_t tri = (p < 128U)
                ? (static_cast<int32_t>(p) * 2 - 128)
                : (384 - static_cast<int32_t>(p) * 2);
            return (tri * env) >> 7;
        }

        // Fala prostokątna 25% duty (zbalansowana DC)
        return (ch.phase < 0x40000000U) ? ((env * 3) >> 2) : -(env >> 2);
    }

    ChannelState lead_{kLeadLen - 1};
    ChannelState bass_{kBassLen - 1};
};

} // namespace

int main() {
    stdio_init_all();

    gb::drivers::I2sAudio::Config audioCfg{};
    audioCfg.pinDin = 9;            // IO9  -> DIN
    audioCfg.pinBclk = 10;          // IO10 -> BCLK (IO11 -> LRC)
    audioCfg.pinMuteSwitch = 8;     // IO8  -> suwak MUTE (GND = wyciszenie)
    audioCfg.sampleRateHz = kSampleRate;
    audioCfg.initialVolume = 45;    // Wyraźna, czysta głośność bez przesteru

    gb::drivers::I2sAudio audio(audioCfg);
    if (!audio.init()) {
        while (true) {
            printf("[I2S] Blad inicjalizacji!\n");
            sleep_ms(1000);
        }
    }

    MarioSynth synth;
    int16_t pcmBuf[gb::drivers::I2sAudio::kMaxBufferFrames];
    bool lastMuted = !audio.isHardwareMuted();

       while (true) {
        audio.poll();

        const bool muted = audio.isHardwareMuted();
        if (muted != lastMuted) {
            lastMuted = muted;
            printf("[I2S] Suwak MUTE (IO8): %s\n", muted ? "WYCISZONY" : "AKTYWNY");
        }

        if (!audio.isReady()) {
            tight_loop_contents();
            continue;
        }

        for (size_t i = 0; i < gb::drivers::I2sAudio::kMaxBufferFrames; ++i) {
            pcmBuf[i] = synth.nextSample();
        }

        audio.tryWriteMono(pcmBuf, gb::drivers::I2sAudio::kMaxBufferFrames);
    }


    return 0;
}
