#ifndef NATIVE_TESTING
#include <TouchDrvGT911.hpp>
static TouchDrvGT911 touch;
#endif
#include "DisplayHAL.h"
#include <stdio.h>

#ifndef NATIVE_TESTING
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include "utilities.h"
#include "PowerManager.h"
#include "i2s_data_bus.h" // i2s_is_busy() for clearPhysicalArea()
#include "ed047tc1.h"
#else
#include <unistd.h>
#include <string.h>
#endif

static int simulatedTouchX = -1;
static int simulatedTouchY = -1;
static bool _isPortrait = false;
static bool s_hasShownFrame = false;
static bool s_shownPortrait = false;
static bool s_shownDark = false;

bool DisplayHAL::s_darkMode = false;
bool DisplayHAL::s_debugScreen = false;
uint8_t* DisplayHAL::frontBuffer = nullptr;
uint8_t* DisplayHAL::backBuffer = nullptr;

void DisplayHAL::setDebugScreen(bool enable) {
    s_debugScreen = enable;
}

bool DisplayHAL::isDebugScreen() {
    return s_debugScreen;
}

void DisplayHAL::setDarkMode(bool enable) {
    s_darkMode = enable;
}

bool DisplayHAL::isDarkMode() {
    return s_darkMode;
}

void DisplayHAL::setPortrait(bool portrait) {
    _isPortrait = portrait;
}

bool DisplayHAL::isPortrait() {
    return _isPortrait;
}

int DisplayHAL::getWidth() {
#ifndef NATIVE_TESTING
    return _isPortrait ? 540 : 960;
#else
    return _isPortrait ? EPD_HEIGHT : EPD_WIDTH;
#endif
}

int DisplayHAL::getHeight() {
#ifndef NATIVE_TESTING
    return _isPortrait ? 960 : 540;
#else
    return _isPortrait ? EPD_WIDTH : EPD_HEIGHT;
#endif
}

void DisplayHAL::dumpFramebuffer(const char* filepath, uint8_t* framebuffer) {
    FILE* f = fopen(filepath, "wb");
    if (!f) return;
    // For ESP32, use SPIFFS or SD card if needed, but for native we just use POSIX fopen.
    fprintf(f, "P5\n%d %d\n255\n", EPD_WIDTH, EPD_HEIGHT);
    for (int i = 0; i < EPD_WIDTH * EPD_HEIGHT / 2; i++) {
        uint8_t pair = framebuffer[i];
        uint8_t p1 = (pair & 0xF0) | (pair >> 4);
        uint8_t p2 = ((pair & 0x0F) << 4) | (pair & 0x0F);
        fputc(p1, f);
        fputc(p2, f);
    }
    fclose(f);
}

bool DisplayHAL::getTouch(int &x, int &y) {
    int tx = -1, ty = -1;
    if (simulatedTouchX >= 0 && simulatedTouchY >= 0) {
        tx = simulatedTouchX;
        ty = simulatedTouchY;
        simulatedTouchX = -1;
        simulatedTouchY = -1;
    } else {
#ifndef NATIVE_TESTING
        int16_t _tx, _ty;
        if (touch.getPoint(&_tx, &_ty, 1)) {
            tx = _tx;
            ty = _ty;
        } else {
            return false;
        }
#else
        return false;
#endif
    }
    
    if (tx >= 0 && ty >= 0) {
        if (_isPortrait) {
#ifndef NATIVE_TESTING
            x = 539 - ty;
            y = tx;
#else
            // In SDL rendering: window pixel (tx, ty) maps to buffer pixel (lx, ly):
            // tx = ly => ly = tx
            // ty = EPD_HEIGHT - 1 - lx => lx = (EPD_HEIGHT - 1) - ty
            // In portrait mode, app width is 540 (EPD_HEIGHT) and app height is 960 (EPD_WIDTH).
            // App coordinate x = lx = (EPD_HEIGHT - 1) - ty
            // App coordinate y = ly = tx
            x = (EPD_HEIGHT - 1) - ty;
            y = tx;
#endif
        } else {
            x = tx;
            y = ty;
        }
        return true;
    }
    return false;
}

#ifndef NATIVE_TESTING

// The panel's high-voltage rails are only switched on while the panel is
// actually being driven. They used to stay on for the whole time the device
// was awake, which kept the boost converters running for no reason.
static int s_epdPowerDepth = 0;
static float s_battVoltage = -1.0f;
static uint32_t s_battSampleMs = 0;
static const uint32_t BATTERY_SAMPLE_INTERVAL_MS = 60000;

static void useEpdConfigPin() {
    gpio_set_level(CFG_STR, 1);
    gpio_set_direction(CFG_STR, GPIO_MODE_OUTPUT);
}

static void usePowerButtonPin() {
    gpio_set_direction(CFG_STR, GPIO_MODE_INPUT);
    gpio_pullup_en(CFG_STR);
    gpio_pulldown_dis(CFG_STR);
}

// The battery divider is not behind the panel's POWER_EN switch (it reads
// the same with the rails off), so sampling doesn't need the panel powered.
static void sampleBattery() {
    uint32_t mv = analogReadMilliVolts(BATT_PIN);
    s_battVoltage = (mv * 2) / 1000.0f; // 1:2 divider
    s_battSampleMs = millis();
    if (s_battSampleMs == 0) s_battSampleMs = 1;
}

struct EpdPowerScope {
    EpdPowerScope() {
        if (s_epdPowerDepth++ == 0) {
            PowerManager::boostCpu();
            useEpdConfigPin();
            epd_poweron();
        }
    }
    ~EpdPowerScope() {
        if (--s_epdPowerDepth == 0) {
            epd_poweroff();
            usePowerButtonPin();
        }
    }
};
#define EPD_POWER_SCOPE() EpdPowerScope _epdPowerScope

static bool s_touchOk = false;
static uint8_t s_touchAddress = 0x5D;

void DisplayHAL::init() {
    epd_init();
    usePowerButtonPin();

    // GPIO0 is shared with the display driver's CFG_STR strobe. Keep it as a
    // pulled-up button input while idle; EpdPowerScope temporarily restores
    // output mode for every display refresh.

    // The GT911 is put into its sleep mode before deep sleep (see
    // prepareForDeepSleep()); a high pulse on INT wakes it back up. Harmless
    // when it was already awake (cold boot).
    pinMode(TOUCH_INT, OUTPUT);
    digitalWrite(TOUCH_INT, HIGH);
    delay(10);
    pinMode(TOUCH_INT, INPUT_PULLUP);
    gpio_pullup_en(static_cast<gpio_num_t>(TOUCH_INT));
    gpio_pulldown_dis(static_cast<gpio_num_t>(TOUCH_INT));

    Wire.begin(BOARD_SDA, BOARD_SCL);

    uint8_t touchAddress = 0x14;
    Wire.beginTransmission(0x14);
    if (Wire.endTransmission() == 0) touchAddress = 0x14;
    Wire.beginTransmission(0x5D);
    if (Wire.endTransmission() == 0) touchAddress = 0x5D;

    touch.setPins(-1, TOUCH_INT);
    s_touchAddress = touchAddress;
    s_touchOk = touch.begin(Wire, touchAddress, BOARD_SDA, BOARD_SCL);
    Serial.printf("GT911 at 0x%02X init %s\n", touchAddress, s_touchOk ? "ok" : "FAILED");
    if (s_touchOk) {
        touch.setMaxCoordinates(EPD_WIDTH, EPD_HEIGHT);
        touch.setSwapXY(true);
        touch.setMirrorXY(false, true);
    } else {
        printf("Touch initialization failed!\n");
    }
    // touch.begin() may have reconfigured INT; restore the pull-up input.
    pinMode(TOUCH_INT, INPUT_PULLUP);
}

bool DisplayHAL::touchInitOk() { return s_touchOk; }

bool DisplayHAL::touchResponds() {
    Wire.beginTransmission(s_touchAddress);
    return Wire.endTransmission() == 0;
}

void DisplayHAL::powerOn() {
    // Rails are now switched automatically around every panel operation.
}

void DisplayHAL::powerOff() {
    if (s_epdPowerDepth == 0) {
        useEpdConfigPin();
        epd_poweroff();
        usePowerButtonPin();
    }
}

void DisplayHAL::prepareForDeepSleep() {
    gpio_intr_disable(static_cast<gpio_num_t>(TOUCH_INT));
    // Zero the whole EPD config register (not just the HV rails), as the
    // LilyGo deep-sleep reference does - this is what gets the board down
    // to its ~0.4mA sleep figure.
    useEpdConfigPin();
    epd_poweroff_all();
    usePowerButtonPin();
    s_epdPowerDepth = 0;
    // Command the GT911 into sleep (INT is driven low by sleep()); it would
    // otherwise keep scanning the panel at several mA all night.
    touch.sleep();
    delay(20);
    Wire.end();
    gpio_hold_en(static_cast<gpio_num_t>(TOUCH_INT));
}

void DisplayHAL::dumpVisible(const char* filepath) {
    (void)filepath;
}

float DisplayHAL::getBatteryVoltage() {
    if (s_battSampleMs == 0 || millis() - s_battSampleMs > BATTERY_SAMPLE_INTERVAL_MS) sampleBattery();
    return s_battVoltage;
}

int DisplayHAL::getBatteryPercent() {
    // Typical single-cell LiPo resting discharge curve.
    static const float kVolts[] = {4.20f, 4.10f, 4.00f, 3.92f, 3.87f, 3.82f, 3.79f, 3.77f, 3.74f, 3.68f, 3.45f, 3.30f};
    static const int   kPct[]   = {100,   90,    80,    70,    60,    50,    40,    30,    20,    10,    5,     0};
    float v = getBatteryVoltage();
    if (v >= kVolts[0]) return 100;
    for (int i = 1; i < 12; i++) {
        if (v >= kVolts[i]) {
            float t = (v - kVolts[i]) / (kVolts[i - 1] - kVolts[i]);
            return kPct[i] + (int)(t * (kPct[i - 1] - kPct[i]) + 0.5f);
        }
    }
    return 0;
}

bool DisplayHAL::isCharging() {
    return PowerManager::isUsbConnected() || getBatteryVoltage() >= 4.25f;
}


void DisplayHAL::clear() {
    EPD_POWER_SCOPE();
    epd_clear();
}


static void displayWithMode(uint8_t* framebuffer, DrawMode_t mode);
#ifndef NATIVE_TESTING
static void drawPhysicalAreaFast(const Rect_t& area, const uint8_t* region);
#endif

void DisplayHAL::display(uint8_t* framebuffer) {
    displayWithMode(framebuffer, BLACK_ON_WHITE);
}

static void displayWithMode(uint8_t* framebuffer, DrawMode_t mode) {
    EPD_POWER_SCOPE();
    (void)mode;
    uint8_t* targetFb = framebuffer;
    uint8_t* invertedFb = nullptr;
    int fbSize = EPD_WIDTH * EPD_HEIGHT / 2;

    if (DisplayHAL::isDarkMode()) {
        invertedFb = DisplayHAL::allocateFramebuffer();
        if (invertedFb) {
            for (int i = 0; i < fbSize; i++) {
                invertedFb[i] = ~framebuffer[i];
            }
            targetFb = invertedFb;
        }
    }

    if (_isPortrait) {
        uint8_t* rotated = DisplayHAL::allocateFramebuffer();
        if (rotated) {
            // Logical portrait (lx, ly) maps to physical (tx = ly, ty = 539 - lx).
            // Walk two logical rows at a time so every physical output byte
            // (two horizontally adjacent physical pixels = two adjacent
            // logical rows) is written exactly once.
            for (int ly = 0; ly < 960; ly += 2) {
                const uint8_t* rowA = targetFb + (ly * 540) / 2;
                const uint8_t* rowB = targetFb + ((ly + 1) * 540) / 2;
                int tx = ly; // even
                for (int lx = 0; lx < 540; lx++) {
                    uint8_t a = (lx & 1) ? (rowA[lx >> 1] >> 4) : (rowA[lx >> 1] & 0x0F);
                    uint8_t b = (lx & 1) ? (rowB[lx >> 1] >> 4) : (rowB[lx >> 1] & 0x0F);
                    int ty = 539 - lx;
                    // Hardware expects even pixels in the LOWER nibble.
                    rotated[(ty * 960 + tx) >> 1] = (uint8_t)((b << 4) | a);
                }
            }
            drawPhysicalAreaFast(epd_full_screen(), rotated);
            DisplayHAL::freeFramebuffer(rotated);
            if (invertedFb) DisplayHAL::freeFramebuffer(invertedFb);
            return;
        }
    }
    drawPhysicalAreaFast(epd_full_screen(), targetFb);
    if (invertedFb) DisplayHAL::freeFramebuffer(invertedFb);
}

uint8_t* DisplayHAL::allocateFramebuffer() {
    return (uint8_t *)heap_caps_malloc(EPD_WIDTH * EPD_HEIGHT / 2, MALLOC_CAP_SPIRAM);
}

// White pulses used to erase the previous page in updateScreenQuick():
// 4 (~140ms) leaves only a very faint ghost on this panel, cleaned up by the
// periodic full refresh. Redrawing the old frame with WHITE_ON_WHITE instead
// was tried: no cleaner, and it costs a second full draw.
static const int QUICK_ERASE_PULSES = 4;

void DisplayHAL::updateScreenQuick() {
    if (!frontBuffer || !backBuffer) return;
    if (s_darkMode) {
        // The white-ink erase below assumes a white page.
        updateScreenFull();
        return;
    }
    EPD_POWER_SCOPE();
    uint32_t t0 = millis();
    // Erase with a few white-only pulses (no black flash), then draw the new
    // frame. Faint ghosting builds up; callers do a full updateScreenFull()
    // every few pages.
    for (int i = 0; i < QUICK_ERASE_PULSES; i++) epd_push_pixels(epd_full_screen(), 50, 1);
    uint32_t t1 = millis();
    displayWithMode(frontBuffer, BLACK_ON_WHITE);
    memcpy(backBuffer, frontBuffer, EPD_WIDTH * EPD_HEIGHT / 2);
    Serial.printf("EPD quick: erase %ums draw %ums\n", (unsigned)(t1 - t0), (unsigned)(millis() - t1));
}

void DisplayHAL::freeFramebuffer(uint8_t* framebuffer) {
    heap_caps_free(framebuffer);
}




#else

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define EPD_POWER_SCOPE() do {} while (0)

#ifdef HAS_SDL
#include <SDL2/SDL.h>
#endif

// The simulator window is portrait (540 x 960), matching how the device is
// held. Every frame is converted into this 8-bit "visible" image, which is
// also what dumpVisible() writes out for automated screenshots.
static const int VIS_W = EPD_HEIGHT;
static const int VIS_H = EPD_WIDTH;
static uint8_t s_visible[EPD_WIDTH * EPD_HEIGHT];

#ifdef HAS_SDL
static SDL_Window* window = nullptr;
static SDL_Renderer* renderer = nullptr;
static SDL_Texture* texture = nullptr;
static bool shouldClose = false;
#endif

void DisplayHAL::init() {
    printf("Native DisplayHAL: init()\n");
    memset(s_visible, 0xFF, sizeof(s_visible));
#ifdef HAS_SDL
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("SDL could not initialize! SDL_Error: %s\n", SDL_GetError());
        return;
    }
    window = SDL_CreateWindow("LilyGo-EPD47 Native Mock", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, VIS_W, VIS_H, SDL_WINDOW_SHOWN);
    if (!window) {
        printf("Window could not be created! SDL_Error: %s\n", SDL_GetError());
        return;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VIS_W, VIS_H);
#endif
}

void DisplayHAL::powerOn() {
}

void DisplayHAL::powerOff() {
}

void DisplayHAL::prepareForDeepSleep() {
    printf("Native DisplayHAL: prepareForDeepSleep()\n");
}

bool DisplayHAL::touchInitOk() { return true; }
bool DisplayHAL::touchResponds() { return true; }

void DisplayHAL::dumpVisible(const char* filepath) {
    FILE* f = fopen(filepath, "wb");
    if (!f) return;
    fprintf(f, "P5\n%d %d\n255\n", VIS_W, VIS_H);
    fwrite(s_visible, 1, sizeof(s_visible), f);
    fclose(f);
}

float DisplayHAL::getBatteryVoltage() {
    return 4.05f; // Mock LiPo voltage
}

int DisplayHAL::getBatteryPercent() {
    return 85; // Mock battery capacity
}

bool DisplayHAL::isCharging() {
    return false; // Mock not charging
}

static void presentVisible() {
#ifdef HAS_SDL
    if (!texture || !renderer) return;
    uint32_t* pixels = new uint32_t[VIS_W * VIS_H];
    for (int i = 0; i < VIS_W * VIS_H; i++) {
        uint8_t p = s_visible[i];
        pixels[i] = (0xFFu << 24) | (p << 16) | (p << 8) | p;
    }
    SDL_UpdateTexture(texture, nullptr, pixels, VIS_W * sizeof(uint32_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, nullptr, nullptr);
    SDL_RenderPresent(renderer);
    delete[] pixels;
#endif
}

void DisplayHAL::clear() {
    memset(s_visible, 0xFF, sizeof(s_visible));
    presentVisible();
}

void DisplayHAL::display(uint8_t* framebuffer) {
    int lw = _isPortrait ? EPD_HEIGHT : EPD_WIDTH;
    int lh = _isPortrait ? EPD_WIDTH : EPD_HEIGHT;
    for (int ly = 0; ly < lh; ly++) {
        for (int lx = 0; lx < lw; lx++) {
            int l_idx = (ly * lw + lx) / 2;
            uint8_t byteVal = s_darkMode ? (uint8_t)~framebuffer[l_idx] : framebuffer[l_idx];
            // Native mock packs even pixels in the UPPER nibble.
            uint8_t color = (lx % 2 != 0) ? (byteVal & 0x0F) : ((byteVal & 0xF0) >> 4);
            int vx, vy;
            if (_isPortrait) {
                vx = lx;
                vy = ly;
            } else {
                // Physical landscape buffer seen on a portrait-held panel.
                vx = (EPD_HEIGHT - 1) - ly;
                vy = lx;
            }
            s_visible[vy * VIS_W + vx] = (uint8_t)((color << 4) | color);
        }
    }
    presentVisible();
}

uint8_t* DisplayHAL::allocateFramebuffer() {
    return (uint8_t*)malloc(EPD_WIDTH * EPD_HEIGHT / 2);
}

void DisplayHAL::updateScreenQuick() {
    if (!frontBuffer || !backBuffer) return;
    display(frontBuffer);
    memcpy(backBuffer, frontBuffer, EPD_WIDTH * EPD_HEIGHT / 2);
}

void DisplayHAL::freeFramebuffer(uint8_t* framebuffer) {
    free(framebuffer);
}

void DisplayHAL::handleEvents() {
#ifdef HAS_SDL
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) {
            shouldClose = true;
        } else if (e.type == SDL_MOUSEBUTTONDOWN) {
            // Window is portrait; convert to the raw (landscape) touch
            // controller coordinates that getTouch() expects, exactly like
            // the real GT911 reports them.
            simulatedTouchX = e.button.y;
            simulatedTouchY = (EPD_HEIGHT - 1) - e.button.x;
        }
    }
#endif
}

bool DisplayHAL::windowShouldClose() {
#ifdef HAS_SDL
    return shouldClose;
#else
    return false;
#endif
}

#endif


void DisplayHAL::setPixel(int x, int y, uint8_t color, uint8_t* framebuffer) {
    if (x < 0 || x >= getWidth() || y < 0 || y >= getHeight()) return;
    int index = (y * getWidth() + x) / 2;
    bool isOdd = (x % 2 != 0);
    uint8_t c = color & 0x0F;
#ifndef NATIVE_TESTING
    // EPD47 Hardware expects even pixels (x=0) in the LOWER nibble, and odd pixels (x=1) in the UPPER nibble.
    if (isOdd) {
        framebuffer[index] = (framebuffer[index] & 0x0F) | (c << 4);
    } else {
        framebuffer[index] = (framebuffer[index] & 0xF0) | c;
    }
#else
    // Native mock originally used even pixels in UPPER nibble, odd in LOWER nibble.
    if (isOdd) {
        framebuffer[index] = (framebuffer[index] & 0xF0) | c;
    } else {
        framebuffer[index] = (framebuffer[index] & 0x0F) | (c << 4);
    }
#endif
}

uint8_t DisplayHAL::getPixel(int x, int y, uint8_t* framebuffer) {
    if (x < 0 || x >= getWidth() || y < 0 || y >= getHeight()) return 15;
    int index = (y * getWidth() + x) / 2;
    bool isOdd = (x % 2 != 0);
#ifndef NATIVE_TESTING
    if (isOdd) {
        return (framebuffer[index] & 0xF0) >> 4;
    } else {
        return framebuffer[index] & 0x0F;
    }
#else
    if (isOdd) {
        return framebuffer[index] & 0x0F;
    } else {
        return (framebuffer[index] & 0xF0) >> 4;
    }
#endif
}

void DisplayHAL::drawHLine(int x, int y, int length, uint8_t color, uint8_t* framebuffer) {
    for (int i = 0; i < length; i++) {
        setPixel(x + i, y, color, framebuffer);
    }
}

void DisplayHAL::drawRect(int x, int y, int width, int height, uint8_t color, uint8_t* framebuffer) {
    for (int i = 0; i < width; i++) {
        setPixel(x + i, y, color, framebuffer);
        setPixel(x + i, y + height - 1, color, framebuffer);
    }
    for (int i = 0; i < height; i++) {
        setPixel(x, y + i, color, framebuffer);
        setPixel(x + width - 1, y + i, color, framebuffer);
    }
}

void DisplayHAL::fillRect(int x, int y, int width, int height, uint8_t color, uint8_t* framebuffer) {
    for (int j = 0; j < height; j++) {
        for (int i = 0; i < width; i++) {
            setPixel(x + i, y + j, color, framebuffer);
        }
    }
}

void DisplayHAL::updateScreenFull() {
    if (!frontBuffer || !backBuffer) return;
    EPD_POWER_SCOPE();
    
#ifdef NATIVE_TESTING
    if (s_debugScreen) {
        printf("[DEBUG-SCREEN] updateScreenFull() requested.\n");
        uint8_t* temp = allocateFramebuffer();
        if (temp) {
            memset(temp, 0x00, getWidth() * getHeight() / 2);
            display(temp);
            memset(temp, 0xFF, getWidth() * getHeight() / 2);
            display(temp);
            freeFramebuffer(temp);
        }
    }
#endif

#ifndef NATIVE_TESTING
    uint32_t t0 = millis();
    clear();
    uint32_t t1 = millis();
    display(frontBuffer);
    Serial.printf("EPD full: clear %ums draw %ums\n", (unsigned)(t1 - t0), (unsigned)(millis() - t1));
#else
    clear();
    display(frontBuffer);
#endif
    memcpy(backBuffer, frontBuffer, getWidth() * getHeight() / 2);
    s_hasShownFrame = true;
    s_shownPortrait = _isPortrait;
    s_shownDark = s_darkMode;
}

// The EPD driver's partial-area path mishandles regions that start on an
// odd column or have an odd width: its in-place nibble shift carries the
// previous row's pixels into the columns just past the region, which showed
// up as a dark band along the bottom of the home-screen clock (in portrait
// the physical x axis runs down the screen). Regions are snapped to whole
// 16-pixel groups (see clearPhysicalArea() for why 8 was not enough).
static const int PHYSICAL_ALIGN = 16;

static void alignPhysicalSpan(int& x, int& w) {
    int start = x & ~(PHYSICAL_ALIGN - 1);
    int end = (x + w + PHYSICAL_ALIGN - 1) & ~(PHYSICAL_ALIGN - 1);
    if (end > EPD_WIDTH) end = EPD_WIDTH;
    x = start;
    w = end - start;
}

#ifndef NATIVE_TESTING
// Zeroes the line buffer once the bus has finished sending it (the S3 build
// of the driver has a single line buffer that the DMA reads in place).
static void clearLineBuffer() {
    while (i2s_is_busy()) {}
    memset((void*)epd_get_current_buffer(), 0, EPD_WIDTH / 4);
}

// One push of white (or black) over a physical area. Replaces the driver's
// epd_push_pixels()/epd_clear_area() for partial regions, which on this
// board:
//  - swaps the two 8-pixel halves of every 16-pixel group (its
//    reorder_line_buffer() suits the original ESP32's I2S bus, but the S3's
//    LCD peripheral sends bytes in order). An area edge on an 8-but-not-16
//    boundary was therefore never erased, while 8 pixels just outside it
//    were flashed white and never redrawn - the stripes left on settings
//    toggles and around the reading menu.
//  - latched the area's last row with the 5us "skip" time instead of the
//    full push time, and zeroed the line buffer while that row was still
//    being sent, so the row was barely erased.
// Regions are 16-aligned as well, so either byte order gives the same result.
static void pushPhysicalArea(const Rect_t& area, int time, bool white) {
    uint8_t row[EPD_WIDTH / 4];
    memset(row, 0, sizeof(row));
    const uint8_t pattern = white ? 0xAA : 0x55;
    for (int x = area.x; x < area.x + area.width; x++) {
        row[x >> 2] |= pattern & (0x03 << (2 * (x & 3)));
    }
    const int end = area.y + area.height;

    epd_start_frame();
    int skipped = 0;
    bool driven = false;
    for (int i = 0; i < EPD_HEIGHT; i++) {
        if (i >= area.y && i < end) {
            if (i == area.y) {
                while (i2s_is_busy()) {}
                memcpy((void*)epd_get_current_buffer(), row, sizeof(row));
            }
            epd_output_row(time * 10);
            driven = true;
            skipped = 0;
        } else if (skipped == 0) {
            // Latches the previous (area) row at full strength, then sends
            // a no-op row.
            clearLineBuffer();
            epd_output_row(driven ? time * 10 : time);
            skipped++;
        } else if (skipped == 1) {
            epd_output_row(10);
            skipped++;
        } else {
            epd_skip();
        }
    }
    // Leave no-op data latched: the driver's next frame may clock rows
    // with epd_skip(), which drives whatever is still latched.
    if (skipped == 0) {
        clearLineBuffer();
        epd_output_row(time * 10);
        epd_output_row(10);
    } else if (skipped == 1) {
        epd_output_row(10);
    }
    epd_end_frame();
}

// Same black/white cycling as the driver's epd_clear_area(), with configurable
// cycle count so fast partial updates can use a single 16-aligned erase pass.
static void clearPhysicalArea(const Rect_t& area, int cycles) {
    const int time = 50;
    for (int c = 0; c < cycles; c++) {
        for (int i = 0; i < 4; i++) pushPhysicalArea(area, time, false);
        for (int i = 0; i < 4; i++) pushPhysicalArea(area, time, true);
    }
}

static void clearPhysicalAreaFast(const Rect_t& area) {
    const int time = 50;
    for (int i = 0; i < 3; i++) pushPhysicalArea(area, time, false);
    for (int i = 0; i < 3; i++) pushPhysicalArea(area, time, true);
}

// Fast 8-frame grayscale waveform driven directly on the calling core without
// the 160ms of vTaskDelay() sleeps or 30 FreeRTOS task creations in
// epd_draw_grayscale_image().
static void drawPhysicalAreaFast(const Rect_t& area, const uint8_t* region) {
    static const uint8_t kMaxShade[8] = {14, 12, 10, 8, 6, 4, 2, 0};
    static const int kFrameDus[8] = {50, 50, 60, 70, 90, 100, 200, 400};
    const int stride = area.width / 2;
    const int outStart = area.x >> 2;
    const int outBytes = area.width >> 2;
    const int end = area.y + area.height;
    uint8_t pairLut[256];

    clearLineBuffer();
    for (int f = 0; f < 8; f++) {
        const uint8_t maxShade = kMaxShade[f];
        const int frameDus = kFrameDus[f];
        for (int b = 0; b < 256; b++) {
            pairLut[b] = ((b & 0x0F) <= maxShade ? 0x01 : 0x00) |
                         (((b >> 4) & 0x0F) <= maxShade ? 0x04 : 0x00);
        }

        epd_start_frame();
        int skipped = 0;
        bool driven = false;
        for (int i = 0; i < EPD_HEIGHT; i++) {
            if (i >= area.y && i < end) {
                const uint8_t* src = region + (i - area.y) * stride;
                while (i2s_is_busy()) {}
                uint8_t* dst = (uint8_t*)epd_get_current_buffer() + outStart;
                for (int j = 0; j < outBytes; j++) {
                    dst[j] = pairLut[src[2 * j]] | (uint8_t)(pairLut[src[2 * j + 1]] << 4);
                }
                epd_output_row(frameDus);
                driven = true;
                skipped = 0;
            } else if (skipped == 0) {
                clearLineBuffer();
                epd_output_row(driven ? frameDus : 10);
                skipped++;
            } else if (skipped == 1) {
                epd_output_row(10);
                skipped++;
            } else {
                epd_skip();
            }
        }
        if (skipped == 0) {
            clearLineBuffer();
            epd_output_row(frameDus);
            epd_output_row(10);
        } else if (skipped == 1) {
            epd_output_row(10);
        }
        epd_end_frame();
    }
}
#endif

static bool s_fastPartialMode = false;

// Bounding box (logical coordinates, inclusive) of every pixel that differs
// between what is on screen (backBuffer) and the new frame (frontBuffer).
static bool diffBounds(int& minX, int& minY, int& maxX, int& maxY) {
    const int w = DisplayHAL::getWidth();
    const int h = DisplayHAL::getHeight();
    uint8_t* front = DisplayHAL::frontBuffer;
    uint8_t* back = DisplayHAL::backBuffer;
    minX = w;
    minY = h;
    maxX = -1;
    maxY = -1;
    const int rowBytes = w / 2;
    for (int y = 0; y < h; y++) {
        const uint8_t* fRow = front + y * rowBytes;
        const uint8_t* bRow = back + y * rowBytes;
        if (memcmp(fRow, bRow, rowBytes) == 0) continue;
        for (int bx = 0; bx < rowBytes; bx++) {
            if (fRow[bx] != bRow[bx]) {
                int x0 = bx * 2;
                if (DisplayHAL::getPixel(x0, y, front) != DisplayHAL::getPixel(x0, y, back)) {
                    if (x0 < minX) minX = x0;
                    if (x0 > maxX) maxX = x0;
                }
                int x1 = x0 + 1;
                if (DisplayHAL::getPixel(x1, y, front) != DisplayHAL::getPixel(x1, y, back)) {
                    if (x1 < minX) minX = x1;
                    if (x1 > maxX) maxX = x1;
                }
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
    }
    return maxX >= minX && maxY >= minY;
}

#ifndef NATIVE_TESTING
// Maps a logical (as displayed) inclusive box to a 16-aligned physical area.
static Rect_t physicalArea(int minX, int minY, int maxX, int maxY) {
    int px, py, pw, ph;
    if (_isPortrait) {
        px = minY;
        py = EPD_HEIGHT - 1 - maxX;
        pw = maxY - minY + 1;
        ph = maxX - minX + 1;
    } else {
        px = minX;
        py = minY;
        pw = maxX - minX + 1;
        ph = maxY - minY + 1;
    }
    alignPhysicalSpan(px, pw);
    Rect_t area = {.x = px, .y = py, .width = pw, .height = ph};
    return area;
}

// Direct-update waveform: every changed pixel is pushed straight to black or
// white a few times; unchanged pixels get no-op data. No clearing passes and
// no greyscale frames, so a typed character appears in a fraction of the
// time of a partial update.
static const int kDirectPushes = 3;
static const int kDirectPushTime = 500;

static void drawPhysicalAreaDirect(const Rect_t& area, const uint8_t* codes) {
    const int outStart = area.x >> 2;
    const int outBytes = area.width >> 2;
    const int end = area.y + area.height;
    clearLineBuffer();
    for (int f = 0; f < kDirectPushes; f++) {
        epd_start_frame();
        int skipped = 0;
        bool driven = false;
        for (int i = 0; i < EPD_HEIGHT; i++) {
            if (i >= area.y && i < end) {
                while (i2s_is_busy()) {}
                uint8_t* dst = (uint8_t*)epd_get_current_buffer() + outStart;
                memcpy(dst, codes + (i - area.y) * outBytes, outBytes);
                epd_output_row(kDirectPushTime);
                driven = true;
                skipped = 0;
            } else if (skipped == 0) {
                clearLineBuffer();
                epd_output_row(driven ? kDirectPushTime : 10);
                skipped++;
            } else if (skipped == 1) {
                epd_output_row(10);
                skipped++;
            } else {
                epd_skip();
            }
        }
        if (skipped == 0) {
            clearLineBuffer();
            epd_output_row(kDirectPushTime);
            epd_output_row(10);
        } else if (skipped == 1) {
            epd_output_row(10);
        }
        epd_end_frame();
    }
}
#endif

void DisplayHAL::invalidateRegion(int x, int y, int w, int h) {
    if (!frontBuffer || !backBuffer) return;
    const int sw = getWidth(), sh = getHeight();
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > sw) w = sw - x;
    if (y + h > sh) h = sh - y;
    const int rowBytes = sw / 2;
    for (int yy = y; yy < y + h; yy++) {
        for (int bx = x / 2; bx < (x + w + 1) / 2; bx++) {
            backBuffer[yy * rowBytes + bx] = (uint8_t)(frontBuffer[yy * rowBytes + bx] ^ 0xFF);
        }
    }
}

void DisplayHAL::updateScreenDirect() {
    if (!frontBuffer || !backBuffer) return;
    if (!s_hasShownFrame || s_shownPortrait != _isPortrait || s_shownDark != s_darkMode) {
        updateScreenFull();
        return;
    }
#ifdef NATIVE_TESTING
    updateScreenPartial();
#else
    int minX, minY, maxX, maxY;
    if (!diffBounds(minX, minY, maxX, maxY)) return;
    EPD_POWER_SCOPE();
    const Rect_t area = physicalArea(minX, minY, maxX, maxY);
    const int outBytes = area.width >> 2;
    uint8_t* codes = static_cast<uint8_t*>(malloc(outBytes * area.height));
    if (!codes) {
        updateScreenFast();
        return;
    }
    memset(codes, 0, outBytes * area.height);
    for (int py = 0; py < area.height; ++py) {
        uint8_t* row = codes + py * outBytes;
        for (int px = 0; px < area.width; ++px) {
            const int ax = area.x + px;
            const int ay = area.y + py;
            const int lx = _isPortrait ? EPD_HEIGHT - 1 - ay : ax;
            const int ly = _isPortrait ? ax : ay;
            uint8_t now = getPixel(lx, ly, frontBuffer);
            uint8_t was = getPixel(lx, ly, backBuffer);
            if (now == was) continue;
            if (s_darkMode) now = 15 - now;
            // 01 drives towards black, 10 towards white.
            const uint8_t code = now < 10 ? 0x01 : 0x02;
            row[px >> 2] |= (uint8_t)(code << (2 * (px & 3)));
        }
    }
    uint32_t t0 = millis();
    drawPhysicalAreaDirect(area, codes);
    free(codes);
    Serial.printf("EPD direct %dx%d@%d,%d: %ums\n", area.width, area.height, area.x, area.y,
                  (unsigned)(millis() - t0));
    memcpy(backBuffer, frontBuffer, getWidth() * getHeight() / 2);
#endif
}

void DisplayHAL::updateScreenPartial() {
    const bool fastMode = s_fastPartialMode;
    if (!frontBuffer || !backBuffer) return;
    if (!s_hasShownFrame || s_shownPortrait != _isPortrait || s_shownDark != s_darkMode) {
        updateScreenFull();
        return;
    }
    int w = getWidth();
    int h = getHeight();

    int minX, minY, maxX, maxY;
    if (!diffBounds(minX, minY, maxX, maxY)) {
#ifdef NATIVE_TESTING
        if (s_debugScreen) {
            printf("[DEBUG-SCREEN] updateScreenPartial() ignored (no changes).\n");
        }
#endif
        return; 
    }
    EPD_POWER_SCOPE();

#ifdef NATIVE_TESTING
    (void)fastMode;
    if (s_debugScreen) {
        printf("[DEBUG-SCREEN] updateScreenPartial() Diff Bounds: x=%d, y=%d, w=%d, h=%d\n", 
               minX, minY, (maxX - minX + 1), (maxY - minY + 1));
    }
#endif
    
#ifdef NATIVE_TESTING
    uint8_t* tempFb = allocateFramebuffer();
    if (tempFb) {
        memcpy(tempFb, backBuffer, w * h / 2);
        fillRect(minX, minY, maxX - minX + 1, maxY - minY + 1, 0xFF, tempFb);
        
        if (s_debugScreen) {
            // Flash bounded clear region to white
            display(tempFb);
            // NATIVE_SLEEP_DISABLED;
            // Flash it black to highlight the bounding box
            fillRect(minX, minY, maxX - minX + 1, maxY - minY + 1, 0x00, tempFb);
            display(tempFb);
            // NATIVE_SLEEP_DISABLED;
            // Flash back to white
            fillRect(minX, minY, maxX - minX + 1, maxY - minY + 1, 0xFF, tempFb);
            display(tempFb);
            // NATIVE_SLEEP_DISABLED;
        } else {
            display(tempFb);
        }
        freeFramebuffer(tempFb);
    }
#else
    // Hardware E-ink physical clear waveform for the bounding box area
    int physical_minX, physical_minY, physical_w, physical_h;
    if (_isPortrait) {
        physical_minX = minY;
        physical_minY = EPD_HEIGHT - 1 - maxX;
        physical_w = (maxY - minY + 1);
        physical_h = (maxX - minX + 1);
    } else {
        physical_minX = minX;
        physical_minY = minY;
        physical_w = (maxX - minX + 1);
        physical_h = (maxY - minY + 1);
    }
    alignPhysicalSpan(physical_minX, physical_w);

    Rect_t area = { 
        .x = physical_minX, 
        .y = physical_minY, 
        .width = physical_w, 
        .height = physical_h 
    };
    const int stride = area.width / 2;
    // When the area stops short of the panel's last row, the driver zeroes
    // its line buffer while the area's last row is still being sent, so that
    // row would mostly not be drawn. Draw one extra all-white (no-op) row to
    // absorb that.
    const bool padRow = area.y + area.height < EPD_HEIGHT;
    Rect_t drawArea = area;
    if (padRow) drawArea.height++;
    uint8_t* region = static_cast<uint8_t*>(malloc(stride * drawArea.height));
    if (!region) {
        Serial.println("[display] partial allocation failed; full refresh");
        updateScreenFull();
        return;
    }
    for (int py = 0; py < area.height; ++py) {
        for (int px = 0; px < area.width; px += 2) {
            const int ax = area.x + px;
            const int ay = area.y + py;
            const int lx = _isPortrait ? EPD_HEIGHT - 1 - ay : ax;
            const int ly = _isPortrait ? ax : ay;
            uint8_t a = getPixel(lx, ly, frontBuffer);
            uint8_t b = getPixel(_isPortrait ? lx : ax + 1,
                                 _isPortrait ? ax + 1 : ay, frontBuffer);
            if (s_darkMode) {
                a = 15 - a;
                b = 15 - b;
            }
            region[py * stride + px / 2] = a | (b << 4);
        }
    }
    if (padRow) memset(region + stride * area.height, 0xFF, stride);
    uint32_t t0 = millis();
    if (fastMode) {
        clearPhysicalAreaFast(area);
    } else {
        clearPhysicalArea(area, 4);
    }
    uint32_t t1 = millis();
    if (fastMode) {
        drawPhysicalAreaFast(area, region);
    } else {
        epd_draw_grayscale_image(drawArea, region);
    }
    free(region);
    Serial.printf("EPD partial (%s) %dx%d@%d,%d: clear %ums draw %ums\n",
                  fastMode ? "fast" : "4c",
                  area.width, area.height, area.x, area.y,
                  (unsigned)(t1 - t0), (unsigned)(millis() - t1));
#endif

#ifdef NATIVE_TESTING
    display(frontBuffer);
#endif
    
    memcpy(backBuffer, frontBuffer, w * h / 2);
}

void DisplayHAL::updateScreenFast() {
    // Fast 16-aligned erase + 5-frame direct grayscale waveform for low-latency
    // interactive and game updates.
    s_fastPartialMode = true;
    updateScreenPartial();
    s_fastPartialMode = false;
}

void DisplayHAL::injectTouch(int x, int y) {
    simulatedTouchX = x;
    simulatedTouchY = y;
}
