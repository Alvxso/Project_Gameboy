// Third-party file / AI generated 

#include "display.hpp"

#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "pico/time.h"

namespace gb::drivers {

namespace {
// Podstawowe rejestry (komendy) kontrolera ILI9341
constexpr uint8_t kCmdSwReset = 0x01;
constexpr uint8_t kCmdSleepOut = 0x11;
constexpr uint8_t kCmdGammaSet = 0x26;
constexpr uint8_t kCmdDisplayOn = 0x29;
constexpr uint8_t kCmdColumnAddrSet = 0x2A;
constexpr uint8_t kCmdPageAddrSet = 0x2B;
constexpr uint8_t kCmdMemoryWrite = 0x2C;
constexpr uint8_t kCmdMadCtl = 0x36;
constexpr uint8_t kCmdPixelFormat = 0x3A;
constexpr uint8_t kCmdFrameRateCtrl = 0xB1;
constexpr uint8_t kCmdDisplayFuncCtrl = 0xB6;
constexpr uint8_t kCmdPowerCtrl1 = 0xC0;
constexpr uint8_t kCmdPowerCtrl2 = 0xC1;
constexpr uint8_t kCmdVcomCtrl1 = 0xC5;
constexpr uint8_t kCmdVcomCtrl2 = 0xC7;
constexpr uint8_t kCmdPosGamma = 0xE0;
constexpr uint8_t kCmdNegGamma = 0xE1;

// Flagi rejestru MADCTL (orientacja + kolejność składowych BGR dla ILI9341)
constexpr uint8_t kMadCtlMy = 0x80;
constexpr uint8_t kMadCtlMx = 0x40;
constexpr uint8_t kMadCtlMv = 0x20;
constexpr uint8_t kMadCtlBgr = 0x08;
} // namespace

Ili9341Display::Ili9341Display(SpiBus& bus, const Config& config)
    : bus_(bus), config_(config) {}

bool Ili9341Display::init() {
    if (config_.pinDc == SpiBus::kUnusedPin) {
        return false;
    }


    SpiBus::initCsPin(config_.pinCs);

    gpio_init(config_.pinDc);
    gpio_set_dir(config_.pinDc, GPIO_OUT);
    gpio_put(config_.pinDc, true);

    if (config_.pinRst != SpiBus::kUnusedPin) {
        gpio_init(config_.pinRst);
        gpio_set_dir(config_.pinRst, GPIO_OUT);
        gpio_put(config_.pinRst, true);
    }

    initBacklightPwm();
    setBacklight(0); // Wygaszone na czas inicjalizacji (brak losowych śmieci przy starcie)

    hardwareReset();

    // Sekwencja inicjalizacyjna zalecana dla modułu Waveshare 2.4" ILI9341
    writeCommand(kCmdSwReset);
    sleep_ms(120);

    static constexpr uint8_t kPwrA[] = { 0x39, 0x2C, 0x00, 0x34, 0x02 };
    writeCommandWithData(0xCB, kPwrA, sizeof(kPwrA));

    static constexpr uint8_t kPwrB[] = { 0x00, 0xC1, 0x30 };
    writeCommandWithData(0xCF, kPwrB, sizeof(kPwrB));

    static constexpr uint8_t kDtca[] = { 0x85, 0x00, 0x78 };
    writeCommandWithData(0xE8, kDtca, sizeof(kDtca));

    static constexpr uint8_t kDtcb[] = { 0x00, 0x00 };
    writeCommandWithData(0xEA, kDtcb, sizeof(kDtcb));

    static constexpr uint8_t kPwrSeq[] = { 0x64, 0x03, 0x12, 0x81 };
    writeCommandWithData(0xED, kPwrSeq, sizeof(kPwrSeq));

    static constexpr uint8_t kPumpRatio[] = { 0x20 };
    writeCommandWithData(0xF7, kPumpRatio, sizeof(kPumpRatio));

    static constexpr uint8_t kPwr1[] = { 0x23 };
    writeCommandWithData(kCmdPowerCtrl1, kPwr1, sizeof(kPwr1));

    static constexpr uint8_t kPwr2[] = { 0x10 };
    writeCommandWithData(kCmdPowerCtrl2, kPwr2, sizeof(kPwr2));

    static constexpr uint8_t kVcom1[] = { 0x3E, 0x28 };
    writeCommandWithData(kCmdVcomCtrl1, kVcom1, sizeof(kVcom1));

    static constexpr uint8_t kVcom2[] = { 0x86 };
    writeCommandWithData(kCmdVcomCtrl2, kVcom2, sizeof(kVcom2));

    // Format piksela: 16 bit/piksel (RGB565)
    static constexpr uint8_t kPixFmt[] = { 0x55 };
    writeCommandWithData(kCmdPixelFormat, kPixFmt, sizeof(kPixFmt));

    // Częstotliwość odświeżania ~79 Hz
    static constexpr uint8_t kFrmCtr[] = { 0x00, 0x18 };
    writeCommandWithData(kCmdFrameRateCtrl, kFrmCtr, sizeof(kFrmCtr));

    static constexpr uint8_t kDispFunc[] = { 0x08, 0x82, 0x27 };
    writeCommandWithData(kCmdDisplayFuncCtrl, kDispFunc, sizeof(kDispFunc));

    static constexpr uint8_t kGamma3g[] = { 0x00 };
    writeCommandWithData(0xF2, kGamma3g, sizeof(kGamma3g));

    static constexpr uint8_t kGammaCurve[] = { 0x01 };
    writeCommandWithData(kCmdGammaSet, kGammaCurve, sizeof(kGammaCurve));

    static constexpr uint8_t kPosGamma[] = {
        0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
        0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00
    };
    writeCommandWithData(kCmdPosGamma, kPosGamma, sizeof(kPosGamma));

    static constexpr uint8_t kNegGamma[] = {
        0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
        0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F
    };
    writeCommandWithData(kCmdNegGamma, kNegGamma, sizeof(kNegGamma));

    initialized_ = true;
    setRotation(config_.rotation);

    writeCommand(kCmdSleepOut);
    sleep_ms(120);

    writeCommand(kCmdDisplayOn);
    sleep_ms(20);

    fillScreen(toRgb565Be(0, 0, 0));
    setBacklight(100);
    return true;
}

void Ili9341Display::setRotation(Rotation rotation) {
    if (!initialized_) {
        return;
    }

    waitIdle();
    config_.rotation = rotation;

    uint8_t madctl = kMadCtlBgr;
    switch (rotation) {
        case Rotation::Portrait0:
            madctl |= kMadCtlMx;
            width_ = kNativeWidth;
            height_ = kNativeHeight;
            break;
        case Rotation::Landscape90:
            madctl |= kMadCtlMv;
            width_ = kNativeHeight;
            height_ = kNativeWidth;
            break;
        case Rotation::Portrait180:
            madctl |= kMadCtlMy;
            width_ = kNativeWidth;
            height_ = kNativeHeight;
            break;
        case Rotation::Landscape270:
            madctl |= (kMadCtlMx | kMadCtlMy | kMadCtlMv);
            width_ = kNativeHeight;
            height_ = kNativeWidth;
            break;
    }

    writeCommandWithData(kCmdMadCtl, &madctl, 1);
}

void Ili9341Display::setBacklight(uint8_t percent) noexcept {
    if (config_.pinBl == SpiBus::kUnusedPin) {
        return;
    }
    if (percent > 100) {
        percent = 100;
    }
    pwm_set_chan_level(blSlice_, blChannel_, percent);
}

bool Ili9341Display::drawBitmapDma(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                   const uint16_t* pixelsBe) {
    if (!initialized_ || pixelsBe == nullptr || w == 0 || h == 0) {
        return false;
    }
    if (x >= width_ || y >= height_ || (x + w) > width_ || (y + h) > height_) {
        return false;
    }

    waitIdle();
    setAddressWindow(x, y, static_cast<uint16_t>(x + w - 1), static_cast<uint16_t>(y + h - 1));

    // Utrzymujemy CS nisko od komendy RAMWR aż do zakończenia całego transferu DMA
    SpiBus::select(config_.pinCs);
    gpio_put(config_.pinDc, false);
    bus_.write(SpiBus::kUnusedPin, &kCmdMemoryWrite, 1);

    gpio_put(config_.pinDc, true);
    const size_t byteCount = static_cast<size_t>(w) * static_cast<size_t>(h) * sizeof(uint16_t);

    if (bus_.writeDma(reinterpret_cast<const uint8_t*>(pixelsBe), byteCount)) {
        dmaTransferActive_ = true;
        return true;
    }

    // Fallback w razie braku DMA (lub błędu konfiguracji): transfer blokujący
    bus_.write(SpiBus::kUnusedPin, reinterpret_cast<const uint8_t*>(pixelsBe), byteCount);
    SpiBus::deselect(config_.pinCs);
    return true;
}

void Ili9341Display::pollTransfer() noexcept {
    if (dmaTransferActive_ && !bus_.isBusy()) {
        SpiBus::deselect(config_.pinCs);
        dmaTransferActive_ = false;
    }
}

bool Ili9341Display::isBusy() noexcept {
    pollTransfer();
    return dmaTransferActive_ || bus_.isBusy();
}

void Ili9341Display::waitIdle() noexcept {
    while (isBusy()) {
        tight_loop_contents();
    }
}

void Ili9341Display::fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t colorBe) {
    if (!initialized_ || w == 0 || h == 0 || x >= width_ || y >= height_) {
        return;
    }
    if ((x + w) > width_) {
        w = static_cast<uint16_t>(width_ - x);
    }
    if ((y + h) > height_) {
        h = static_cast<uint16_t>(height_ - y);
    }

    // Statyczny bufor 1 linii (640 B w RAM) - zero alokacji na stercie
    static uint16_t lineBuf[kNativeHeight];
    for (uint16_t i = 0; i < w; ++i) {
        lineBuf[i] = colorBe;
    }

    waitIdle();
    setAddressWindow(x, y, static_cast<uint16_t>(x + w - 1), static_cast<uint16_t>(y + h - 1));

    SpiBus::select(config_.pinCs);
    gpio_put(config_.pinDc, false);
    bus_.write(SpiBus::kUnusedPin, &kCmdMemoryWrite, 1);

    gpio_put(config_.pinDc, true);
    const size_t rowBytes = static_cast<size_t>(w) * sizeof(uint16_t);

    for (uint16_t row = 0; row < h; ++row) {
        if (bus_.writeDma(reinterpret_cast<const uint8_t*>(lineBuf), rowBytes)) {
            bus_.waitIdle();
        } else {
            bus_.write(SpiBus::kUnusedPin, reinterpret_cast<const uint8_t*>(lineBuf), rowBytes);
        }
    }

    SpiBus::deselect(config_.pinCs);
}

void Ili9341Display::fillScreen(uint16_t colorBe) {
    fillRect(0, 0, width_, height_, colorBe);
}

void Ili9341Display::hardwareReset() {
    if (config_.pinRst == SpiBus::kUnusedPin) {
        return;
    }
    gpio_put(config_.pinRst, true);
    sleep_ms(10);
    gpio_put(config_.pinRst, false);
    sleep_ms(20);
    gpio_put(config_.pinRst, true);
    sleep_ms(120);
}

void Ili9341Display::initBacklightPwm() {
    if (config_.pinBl == SpiBus::kUnusedPin) {
        return;
    }
    gpio_set_function(config_.pinBl, GPIO_FUNC_PWM);
    blSlice_ = pwm_gpio_to_slice_num(config_.pinBl);
    blChannel_ = pwm_gpio_to_channel(config_.pinBl);

    // 150 MHz / 75 / 100 = 20 kHz (brak migotania i piszczenia)
    pwm_set_clkdiv(blSlice_, 75.0f);
    pwm_set_wrap(blSlice_, 99);
    pwm_set_chan_level(blSlice_, blChannel_, 0);
    pwm_set_enabled(blSlice_, true);
}

void Ili9341Display::writeCommand(uint8_t cmd) {
    waitIdle();
    gpio_put(config_.pinDc, false);
    bus_.write(config_.pinCs, &cmd, 1);
}

void Ili9341Display::writeCommandWithData(uint8_t cmd, const uint8_t* data, size_t len) {
    waitIdle();
    SpiBus::select(config_.pinCs);

    gpio_put(config_.pinDc, false);
    bus_.write(SpiBus::kUnusedPin, &cmd, 1);

    if (data != nullptr && len > 0) {
        gpio_put(config_.pinDc, true);
        bus_.write(SpiBus::kUnusedPin, data, len);
    }

    SpiBus::deselect(config_.pinCs);
}

void Ili9341Display::setAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    const uint8_t colData[4] = {
        static_cast<uint8_t>(x0 >> 8), static_cast<uint8_t>(x0 & 0xFF),
        static_cast<uint8_t>(x1 >> 8), static_cast<uint8_t>(x1 & 0xFF)
    };
    const uint8_t rowData[4] = {
        static_cast<uint8_t>(y0 >> 8), static_cast<uint8_t>(y0 & 0xFF),
        static_cast<uint8_t>(y1 >> 8), static_cast<uint8_t>(y1 & 0xFF)
    };

    writeCommandWithData(kCmdColumnAddrSet, colData, sizeof(colData));
    writeCommandWithData(kCmdPageAddrSet, rowData, sizeof(rowData));
}

} // namespace gb::drivers
