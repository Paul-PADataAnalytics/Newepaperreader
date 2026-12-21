#ifndef NATIVE_TESTING
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <esp_sleep.h>
#include <esp_timer.h>
#include <soc/io_mux_reg.h>
#include <soc/gpio_periph.h>
#include <driver/rtc_io.h>
#include "utilities.h"
#else
#include <stdio.h>
#include <unistd.h>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <dirent.h>
#endif

#include <algorithm>
#include <vector>
#include <string>
#include <cmath>

#include "DisplayHAL.h"
#include "TypographyEngine.h"
#include "ui/UIFramework.h"
#include "ui/UIKit.h"
#include "reader/AppStorage.h"
#include "reader/BookCover.h"
#include "Launcher.h"
#include "EReaderApp.h"
#include "CalendarApp.h"
#include "AppComm.h"
#include "PowerManager.h"
#include "SystemSettings.h"

#include "embedded_font.h"

uint8_t *framebuffer;
TypographyEngine typography;

#ifndef NATIVE_TESTING
// ---------------------------------------------------------------------------
// Touch interrupt path: a GPIO ISR on CPU1 wakes a high-priority task that
// reads the GT911 and pushes coordinates into a small queue. The main loop
// blocks on that queue while idle, so the CPU sleeps until something happens.
// ---------------------------------------------------------------------------
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <driver/gpio.h>

// GPIO0 is shared by the BOOT/power button and the EPD CFG_STR line. DisplayHAL
// switches it to an output only while driving the panel.
static const gpio_num_t POWER_BUTTON = GPIO_NUM_0;
static bool powerButtonDownWaiting = false;
static uint32_t lastPowerButtonUpTime = 0;

static QueueHandle_t touchEventQueue = nullptr;
static TaskHandle_t touchReaderTaskHandle = nullptr;
static SemaphoreHandle_t touchReadMutex = nullptr;
static volatile uint32_t s_touchWakeups = 0;
static volatile uint32_t s_touchDowns = 0;
// Light-sleep residency, reported by STATUS.
static uint32_t s_lightSleeps = 0;
static uint32_t s_timerWakes = 0;
static uint64_t s_lightSleepUs = 0;
static int64_t s_statsSinceUs = 0;

enum class TouchPhase : uint8_t {
    NONE = 0,
    DOWN = 1,
    UP   = 2
};

struct TouchEvent {
    int16_t x;
    int16_t y;
    TouchPhase phase;
    uint32_t ms; // when the controller reported it (debounce uses this, so
                 // taps queued during a slow refresh keep their spacing)
};

static const int TOUCH_QUEUE_LEN = 32;

#ifndef NATIVE_TESTING
static const uint32_t POWER_BUTTON_DEBOUNCE_MS = 50;

static bool checkPowerButtonDebouncedPress(uint32_t now) {
    const bool rawPressed = digitalRead(POWER_BUTTON) == LOW;
    bool pressed = false;
    if (rawPressed) {
        if (!powerButtonDownWaiting &&
            static_cast<int32_t>(now - lastPowerButtonUpTime) >= (int32_t)POWER_BUTTON_DEBOUNCE_MS) {
            powerButtonDownWaiting = true;
            pressed = true;
        }
    } else {
        if (powerButtonDownWaiting) lastPowerButtonUpTime = now;
        powerButtonDownWaiting = false;
    }
    return pressed;
}

static void waitForPowerButtonRelease() {
    while (digitalRead(POWER_BUTTON) == LOW) delay(10);
    delay(POWER_BUTTON_DEBOUNCE_MS);
}
#endif

static void IRAM_ATTR touchIsrHandler(void *arg) {
    if (touchReaderTaskHandle) {
        BaseType_t higherPriorityTaskWoken = pdFALSE;
        vTaskNotifyGiveFromISR(touchReaderTaskHandle, &higherPriorityTaskWoken);
        portYIELD_FROM_ISR(higherPriorityTaskWoken);
    }
}

static void touchReaderTask(void *param) {
    (void)param;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        PowerManager::boostCpu();
        xSemaphoreTake(touchReadMutex, portMAX_DELAY);
        s_touchWakeups++;

        int tx = -1, ty = -1;
        bool down = DisplayHAL::getTouch(tx, ty);
        if (down) s_touchDowns++;
        // The GT911 pulses INT at its scan rate (~100Hz) even with nothing
        // touching it. Only forward state changes and held presses, so an
        // idle panel doesn't wake the main loop 100 times a second.
        static bool lastDown = false;
        bool wasDown = lastDown;
        bool forward = down || wasDown;
        lastDown = down;
        // Held-press repeats only refresh the position; never let them fill
        // the queue and crowd out the press/release transitions of fast
        // typing while the main loop is busy refreshing the panel.
        if (down && wasDown && touchEventQueue &&
            uxQueueMessagesWaiting(touchEventQueue) >= TOUCH_QUEUE_LEN / 2) {
            forward = false;
        }
        if (!forward) {
            xSemaphoreGive(touchReadMutex);
            vTaskDelay(pdMS_TO_TICKS(2));
            continue;
        }
        TouchEvent ev{};
        ev.x = static_cast<int16_t>(tx);
        ev.y = static_cast<int16_t>(ty);
        ev.phase = down ? TouchPhase::DOWN : TouchPhase::UP;
        ev.ms = millis();

        if (touchEventQueue) {
            xQueueSend(touchEventQueue, &ev, 0);
        }
        xSemaphoreGive(touchReadMutex);
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
#endif

#ifdef NATIVE_TESTING
#include <chrono>
static uint32_t millis() {
    using namespace std::chrono;
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
#endif

// EReaderApp is always APP_READER (index 0).
static EReaderApp* activeReader() {
    if (Launcher::getInstance().getActiveAppIndex() != APP_READER) return nullptr;
    return static_cast<EReaderApp*>(Launcher::getInstance().getActiveApp());
}

void exitToSystemLauncher() {
    Launcher::getInstance().requestExit();
}

void launchSettingsApp() {
    Launcher::getInstance().requestLaunch(APP_SETTINGS);
}

static void enterLockMode(PowerManager::SleepReason reason);
static uint32_t s_testTimerWakeSec = 0;
static uint32_t s_testRefreshSec = 0;
#ifndef NATIVE_TESTING
static uint32_t s_usbSleepTestUntil = 0;
// Set when the last deep sleep armed a timer to redraw an app's sleep screen.
RTC_DATA_ATTR static bool s_sleepRefreshArmed = false;
#endif

namespace {
struct TapList {
    static const int MAX = 24;
    int16_t x[MAX];
    int16_t y[MAX];
    int count = 0;
    void add(int px, int py) {
        if (count >= MAX) return;
        x[count] = (int16_t)px;
        y[count] = (int16_t)py;
        count++;
    }
};
} // namespace

static bool activeAppWantsQueuedTaps() {
    Application* app = Launcher::getInstance().getActiveApp();
    return app && app->wantsQueuedTaps();
}

// Normal apps get one tap per loop iteration (later ones are stale once a
// refresh has run). Text-entry apps get the whole batch, then one
// onInputBatchEnd() to redraw for all of it.
static void dispatchTaps(const TapList& taps) {
    if (taps.count == 0) return;
    Launcher& launcher = Launcher::getInstance();
    Application* app = launcher.getActiveApp();
    const bool batch = app && app->wantsQueuedTaps();
    const int n = batch ? taps.count : 1;
    for (int i = 0; i < n; i++) {
#ifndef NATIVE_TESTING
        Serial.printf("Handling touch at %d, %d\n", taps.x[i], taps.y[i]);
#else
        printf("Handling touch at %d, %d\n", taps.x[i], taps.y[i]);
#endif
        launcher.handleTouch(taps.x[i], taps.y[i]);
        if (i + 1 < n && launcher.getActiveApp() != app) break;
        if (i + 1 < n && !app->wantsQueuedTaps()) break;
    }
    Application* cur = launcher.getActiveApp();
    if (batch && cur == app && cur->wantsQueuedTaps()) cur->onInputBatchEnd();
}

// ---------------------------------------------------------------------------
// Serial console (development): "T x y" raw touch, "TL x y" touch in
// on-screen coordinates, "S" screenshot, "SLEEP", "STATUS".
// ---------------------------------------------------------------------------
void processSerialCommands() {
#ifndef NATIVE_TESTING
    if (!Serial.available()) return;
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.startsWith("T ") || cmd.startsWith("TL ")) {
        bool logical = cmd.startsWith("TL ");
        int firstSpace = cmd.indexOf(' ');
        int secondSpace = cmd.indexOf(' ', firstSpace + 1);
        if (secondSpace != -1) {
            int x = cmd.substring(firstSpace + 1, secondSpace).toInt();
            int y = cmd.substring(secondSpace + 1).toInt();
            if (logical) {
                // Deterministic test tap at on-screen coordinates, straight
                // to the UI (bypasses the GT911 press/release debouncing).
                PowerManager::noteUserActivity();
                PowerManager::boostCpu();
                TapList one;
                one.add(x, y);
                dispatchTaps(one);
            } else {
                DisplayHAL::injectTouch(x, y);
                if (touchReaderTaskHandle) xTaskNotifyGive(touchReaderTaskHandle);
            }
        }
    } else if (cmd.startsWith("TLB ")) {
        // Several on-screen taps delivered as one batch, like fast typing
        // that queued up during a refresh: "TLB x1 y1 x2 y2 ...".
        PowerManager::noteUserActivity();
        PowerManager::boostCpu();
        TapList taps;
        int pos = 4;
        while (pos < (int)cmd.length()) {
            int sp1 = cmd.indexOf(' ', pos);
            if (sp1 < 0) break;
            int sp2 = cmd.indexOf(' ', sp1 + 1);
            int x = cmd.substring(pos, sp1).toInt();
            int y = cmd.substring(sp1 + 1, sp2 < 0 ? cmd.length() : sp2).toInt();
            taps.add(x, y);
            if (sp2 < 0) break;
            pos = sp2 + 1;
        }
        uint32_t t0 = millis();
        dispatchTaps(taps);
        Serial.printf("TLB %d taps handled in %ums\n", taps.count, (unsigned)(millis() - t0));
    } else if (cmd == "S") {
        Serial.println("SCREENSHOT_START");
        Serial.println("P5");
        Serial.printf("%d %d\n", DisplayHAL::getWidth(), DisplayHAL::getHeight());
        Serial.println("255");
        Serial.write(framebuffer, 960 * 540 / 2);
        Serial.println();
        Serial.println("SCREENSHOT_END");
    } else if (cmd == "SLEEP") {
        enterLockMode(PowerManager::SLEEP_DEV_COMMAND);
    } else if (cmd.startsWith("SLEEPT ")) {
        // Development: sleep, but also wake on a timer so the full
        // sleep/resume cycle can be tested without pressing the button.
        s_testTimerWakeSec = (uint32_t)cmd.substring(7).toInt();
        enterLockMode(PowerManager::SLEEP_DEV_COMMAND);
    } else if (cmd.startsWith("SLEEPR ")) {
        // Development: sleep, redrawing the app's own sleep screen (e.g. the
        // calendar) after n seconds instead of at midnight.
        s_testRefreshSec = (uint32_t)cmd.substring(7).toInt();
        enterLockMode(PowerManager::SLEEP_DEV_COMMAND);
    } else if (cmd.startsWith("USBSLEEP ")) {
        // Development: allow idle light sleep for n seconds despite the USB
        // host, to measure battery-like idle behaviour. The console is
        // unreachable meanwhile and for a while after. Counters restart.
        s_usbSleepTestUntil = (millis() + (uint32_t)cmd.substring(9).toInt() * 1000u) | 1u;
        s_lightSleeps = s_timerWakes = 0;
        s_lightSleepUs = 0;
        s_statsSinceUs = esp_timer_get_time();
        Serial.println("USBSLEEP started");
    } else if (cmd == "EPDT") { // TEMP diagnostic
        gpio_set_level(POWER_BUTTON, 1);
        gpio_set_direction(POWER_BUTTON, GPIO_MODE_OUTPUT);
        epd_poweron(); delay(20); uint32_t on = analogReadMilliVolts(BATT_PIN);
        epd_poweroff(); delay(300); uint32_t off = analogReadMilliVolts(BATT_PIN);
        epd_poweroff_all(); delay(300); uint32_t all = analogReadMilliVolts(BATT_PIN);
        epd_poweroff(); delay(300); uint32_t off2 = analogReadMilliVolts(BATT_PIN);
        gpio_set_direction(POWER_BUTTON, GPIO_MODE_INPUT);
        gpio_pullup_en(POWER_BUTTON);
        gpio_pulldown_dis(POWER_BUTTON);
        Serial.printf("EPDT on=%u off=%u all=%u off2=%u slpsel0=%d slpsel12=%d slpsel13=%d slpsel47=%d\n",
                      (unsigned)on, (unsigned)off, (unsigned)all, (unsigned)off2,
                      (int)REG_GET_BIT(GPIO_PIN_MUX_REG[0], SLP_SEL), (int)REG_GET_BIT(GPIO_PIN_MUX_REG[12], SLP_SEL),
                      (int)REG_GET_BIT(GPIO_PIN_MUX_REG[13], SLP_SEL), (int)REG_GET_BIT(GPIO_PIN_MUX_REG[47], SLP_SEL));
    } else if (cmd == "STATUS") {
        Serial.printf("STATUS lastSleep=[%s] usbHost=%d gt911=%d/%d touch=%u/%u batt=%.3fV (%d%%) usb=%d cpu=%uMHz idle=%ums heap=%u psram=%u ble=%d conn=%d app=%d\n",
                      PowerManager::lastSleepSummary(), PowerManager::isUsbHostActive() ? 1 : 0,
                      DisplayHAL::touchInitOk() ? 1 : 0, DisplayHAL::touchResponds() ? 1 : 0,
                      (unsigned)s_touchWakeups, (unsigned)s_touchDowns,
                      DisplayHAL::getBatteryVoltage(), DisplayHAL::getBatteryPercent(),
                      PowerManager::isUsbConnected() ? 1 : 0, (unsigned)getCpuFrequencyMhz(),
                      (unsigned)PowerManager::msSinceActivity(), (unsigned)ESP.getFreeHeap(),
                      (unsigned)ESP.getFreePsram(), AppComm::isInitialized() ? 1 : 0,
                      AppComm::isConnected() ? 1 : 0, Launcher::getInstance().getActiveAppIndex());
        uint64_t upUs = esp_timer_get_time() - s_statsSinceUs;
        Serial.printf("STATUS lightSleep n=%u timerWakes=%u slept=%ums of %ums (%u%%)\n",
                      (unsigned)s_lightSleeps, (unsigned)s_timerWakes, (unsigned)(s_lightSleepUs / 1000),
                      (unsigned)(upUs / 1000), (unsigned)(upUs ? s_lightSleepUs * 100 / upUs : 0));
    }
#endif
}

void setup() {
    PowerManager::restoreAfterWake();
#ifndef NATIVE_TESTING
    Serial.begin(115200);
    Serial.println("Starting LilyGO EPD47 E-Reader System v3.1.0...");
#else
    printf("Starting LilyGO EPD47 E-Reader System v3.1.0 (Native Mock)...\n");
#endif

#ifndef NATIVE_TESTING
    // ext0 left GPIO0 routed to the RTC mux; give it back to the digital
    // GPIO matrix so the EPD driver can drive CFG_STR again. The EPD isn't
    // initialised yet, so GPIO0 can be read safely here. Wait (bounded) for
    // the wake press to be released so the driver never fights a held button.
    rtc_gpio_deinit(POWER_BUTTON);
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
        gpio_set_direction(POWER_BUTTON, GPIO_MODE_INPUT);
        uint32_t waitStart = millis();
        while (gpio_get_level(POWER_BUTTON) == 0 && millis() - waitStart < 3000) delay(5);
    }
#endif

    DisplayHAL::init();

#ifndef NATIVE_TESTING
    touchEventQueue = xQueueCreate(TOUCH_QUEUE_LEN, sizeof(TouchEvent));
    touchReadMutex = xSemaphoreCreateMutex();
    if (!touchEventQueue || !touchReadMutex) {
        Serial.println("[power] touch queue/mutex allocation failed");
        return;
    }
    xTaskCreatePinnedToCore(touchReaderTask, "touchReader", 4096, nullptr, 24,
                            &touchReaderTaskHandle, 1);

    // Ignore a button that was still held while DisplayHAL initialized.
    powerButtonDownWaiting = digitalRead(POWER_BUTTON) == LOW;

    gpio_install_isr_service(0);
    gpio_set_intr_type(static_cast<gpio_num_t>(TOUCH_INT), GPIO_INTR_NEGEDGE);
    gpio_isr_handler_add(static_cast<gpio_num_t>(TOUCH_INT), touchIsrHandler, nullptr);
#endif

    DisplayHAL::frontBuffer = DisplayHAL::allocateFramebuffer();
    DisplayHAL::backBuffer = DisplayHAL::allocateFramebuffer();
    framebuffer = DisplayHAL::frontBuffer;
    if (!framebuffer || !DisplayHAL::backBuffer) {
        printf("Failed to allocate framebuffers!\n");
        return;
    }
    memset(DisplayHAL::frontBuffer, 0xFF, 960 * 540 / 2);
    memset(DisplayHAL::backBuffer, 0xFF, 960 * 540 / 2);

    // The whole system is portrait-only.
    DisplayHAL::setPortrait(true);

    AppStorage::initialize();
    SystemSettings::load();
    SystemSettings::applyTimezone();
    DisplayHAL::setDarkMode(SystemSettings::get().darkMode);
    EReaderApp::setReadingFontSize(SystemSettings::get().readingFontSize);
    UIFramework::init();

#ifndef NATIVE_TESTING
    // The embedded copy is memory-mapped from flash: no SD read, no PSRAM
    // copy - noticeably faster boot (and every wake is a boot).
    if (!typography.loadFontFromMemory(data_Roboto_Regular_ttf, data_Roboto_Regular_ttf_len, 36.0f)) {
        typography.loadFont("/sd/data/Roboto-Regular.ttf", 36.0f);
    }
#else
    if (!typography.loadFont("data/Roboto-Regular.ttf", 32)) {
        if (!typography.loadFont("Roboto-Regular.ttf", 32)) {
            printf("Failed to load Roboto-Regular.ttf\n");
        }
    }
#endif

    Launcher::getInstance().init();

#ifndef NATIVE_TESTING
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    Serial.printf("Wake cause: %d\n", (int)cause);
    if (cause == ESP_SLEEP_WAKEUP_TIMER && s_sleepRefreshArmed) {
        // Timed wake only to redraw an app's sleep screen (the calendar
        // after midnight): reopen the app without showing it and go
        // straight back to sleep. The BOOT button still wakes normally.
        AppStorage::SavedSystemState saved = AppStorage::loadSystemState();
        if (saved.valid && saved.appIndex >= 0 && saved.appIndex < APP_COUNT && saved.appIndex != APP_READER) {
            Launcher::getInstance().launchApp(saved.appIndex, false);
            enterLockMode(PowerManager::SLEEP_SCREEN_REFRESH); // never returns
        }
        s_sleepRefreshArmed = false;
    }
#endif

    if (SystemSettings::get().bleEnabled) {
        AppComm::init();
    }

    bool resumed = false;
#ifndef NATIVE_TESTING
    // Waking from lock mode (BOOT button ext0) restores the app that was open,
    // and for the e-reader the exact page. Any other reset boots to home.
    if (cause == ESP_SLEEP_WAKEUP_EXT0 || cause == ESP_SLEEP_WAKEUP_TIMER) {
        AppStorage::SavedSystemState saved = AppStorage::loadSystemState();
        if (saved.valid && saved.appIndex >= 0 && saved.appIndex < APP_COUNT) {
            if (saved.appIndex == APP_READER && saved.internalState == 1 && !saved.path.empty()) {
                Launcher::getInstance().launchApp(APP_READER, false);
                EReaderApp* reader = activeReader();
                if (reader) {
                    reader->resumeAtPath(saved.path);
                    resumed = true;
                }
            } else {
                Launcher::getInstance().launchApp(saved.appIndex);
                resumed = true;
            }
        }
    }
#endif
    if (!resumed) {
        Launcher::getInstance().drawMenu();
    }
    PowerManager::noteUserActivity();
}

// ---------------------------------------------------------------------------
// Sleep screen
// ---------------------------------------------------------------------------

// Reads one pixel from a raw physical-layout (960x540) framebuffer image.
static inline uint8_t rawPhysicalPixel(const uint8_t* buf, int x, int y) {
    uint8_t b = buf[(y * 960 + x) >> 1];
#ifndef NATIVE_TESTING
    return (x & 1) ? (b >> 4) : (b & 0x0F);
#else
    return (x & 1) ? (b & 0x0F) : (b >> 4);
#endif
}

static std::vector<std::string> listSleepImages() {
    std::vector<std::string> rawImages;
#ifdef NATIVE_TESTING
    const char* testDirs[] = {"data/images", "images"};
    for (const char* dirPath : testDirs) {
        DIR* d = opendir(dirPath);
        if (!d) continue;
        struct dirent* entry;
        while ((entry = readdir(d)) != nullptr) {
            std::string name = entry->d_name;
            if (name.length() > 4 && name.substr(name.length() - 4) == ".raw") {
                rawImages.push_back(std::string(dirPath) + "/" + name);
            }
        }
        closedir(d);
        if (!rawImages.empty()) break;
    }
#else
    File dir = SD.open("/images");
    if (dir && dir.isDirectory()) {
        File file = dir.openNextFile();
        while (file) {
            std::string name = file.name();
            size_t slash = name.find_last_of('/');
            if (slash != std::string::npos) name = name.substr(slash + 1);
            if (name.length() > 4 && name.substr(name.length() - 4) == ".raw" && name[0] != '.') {
                rawImages.push_back("/images/" + name);
            }
            file = dir.openNextFile();
        }
    }
#endif
    return rawImages;
}

static bool readRawImage(const std::string& path, uint8_t* out) {
    const size_t want = 960 * 540 / 2;
#ifdef NATIVE_TESTING
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    size_t n = fread(out, 1, want, f);
    fclose(f);
    return n == want;
#else
    File f = SD.open(path.c_str(), FILE_READ);
    if (!f) return false;
    size_t n = f.read(out, want);
    f.close();
    return n == want;
#endif
}

#ifndef NATIVE_TESTING
RTC_DATA_ATTR static uint32_t s_sleepImageIdx = 0;
#else
static uint32_t s_sleepImageIdx = 0;
#endif

static void drawSleepScreen(const std::string& bookTitle, const std::string& bookAuthor = "",
                            const std::string& bookPath = "", const std::string& readingStatus = "") {
    DisplayHAL::setPortrait(true);
    const int mode = SystemSettings::get().sleepScreen;

    // Show the open book's cover ONLY when entering sleep while actively
    // reading a book; extract/cache its cover on demand if not yet cached.
    std::string coverId;
    if (!bookPath.empty()) {
        const std::string sdPath = AppStorage::toSdPath(bookPath);
        coverId = BookCover::cacheIdForFile(sdPath);
        if (!coverId.empty() && !BookCover::hasLarge(coverId) && BookCover::isEpub(sdPath)) {
            BookCover::ensureLarge(sdPath, coverId);
        }
        if (!BookCover::hasLarge(coverId)) coverId.clear();
    }

    std::vector<std::string> images;
    if (bookPath.empty() && mode == SLEEP_SCREEN_PICTURES) images = listSleepImages();

    uint8_t* raw = nullptr;
    if (!images.empty()) {
        raw = DisplayHAL::allocateFramebuffer();
        bool ok = false;
        for (size_t a = 0; raw && a < images.size() && !ok; a++) {
            size_t idx = (s_sleepImageIdx + a) % images.size();
            if (readRawImage(images[idx], raw)) {
                ok = true;
                s_sleepImageIdx = (uint32_t)(idx + 1);
            }
        }
        if (!ok && raw) {
            DisplayHAL::freeFramebuffer(raw);
            raw = nullptr;
        }
    }

    // Same brightening curve the image viewer uses, applied to the 16 levels.
    uint8_t lut[16];
    float gamma = SystemSettings::imageGamma();
    for (int i = 0; i < 16; i++) lut[i] = (uint8_t)lroundf(15.0f * powf(i / 15.0f, gamma));

    int battery = DisplayHAL::getBatteryPercent();

    UIFramework::performFullScreenDraw(framebuffer, [&]() {
        using namespace UI;
        if (raw) {
            // Raw files are stored in the panel's physical landscape layout;
            // map into the portrait framebuffer (logical (lx,ly) is
            // physical (ly, 539 - lx)).
            for (int ly = 0; ly < H; ly++) {
                for (int lx = 0; lx < W; lx++) {
                    DisplayHAL::setPixel(lx, ly, lut[rawPhysicalPixel(raw, ly, 539 - lx)], framebuffer);
                }
            }
            int bh = 92;
            int by = H - bh - 28;
            fillRoundRect(MARGIN, by, W - 2 * MARGIN, bh, 18, WHITE);
            strokeRoundRect(MARGIN, by, W - 2 * MARGIN, bh, 18, 2, BLACK);
            textCentered("Sleeping", W / 2, by + 12, FONT_BODY, BLACK, true);
            textCentered("Press the BOOT button to wake  \xC2\xB7  " + std::to_string(battery) + "%",
                         W / 2, by + 52, FONT_CAPTION, DARK);
        } else if (!coverId.empty()) {
            int top = 40;
            int maxCoverH = BookCover::LARGE_H;
            if (!readingStatus.empty()) {
                textCentered(ellipsize(readingStatus, W - 2 * MARGIN, FONT_SMALL + 2, true),
                             W / 2, 14, FONT_SMALL + 2, BLACK, true);
                hRule(48, LIGHT, MARGIN, W - MARGIN, 1);
                top = 60;
                maxCoverH = BookCover::LARGE_H - 20;
            }
            int coverW = 0, coverH = 0;
            BookCover::drawLarge(coverId, framebuffer, MARGIN, top, W - 2 * MARGIN, maxCoverH, &coverW, &coverH);
            strokeRoundRect((W - coverW) / 2 - 2, top - 2, coverW + 4, coverH + 4, 0, 2, BLACK);
            int y = textWrapped(bookTitle, MARGIN * 2, top + coverH + 26, W - MARGIN * 4,
                                FONT_BODY + 2, BLACK, 2, 4, true);
            if (!bookAuthor.empty() && bookAuthor != "Unknown Author") {
                textCentered(ellipsize(bookAuthor, W - MARGIN * 4, FONT_SMALL), W / 2, y + 4, FONT_SMALL, DARK);
            }
            hRule(H - 136, LIGHT, MARGIN * 3, W - MARGIN * 3, 2);
            textCentered("Sleeping", W / 2, H - 118, FONT_BODY, BLACK, true);
            textCentered("Press the BOOT button to wake  \xC2\xB7  " + std::to_string(battery) + "%",
                         W / 2, H - 76, FONT_CAPTION, DARK);
        } else {
            if (!readingStatus.empty()) {
                textCentered(ellipsize(readingStatus, W - 2 * MARGIN, FONT_SMALL + 2, true),
                             W / 2, 14, FONT_SMALL + 2, BLACK, true);
                hRule(48, LIGHT, MARGIN, W - MARGIN, 1);
            }
            icon(ICON_BOOK, (W - 160) / 2, 230, 160);
            textCentered("Sleeping", W / 2, 420, 52.0f, BLACK, true);
            if (!bookTitle.empty()) {
                textCentered("You were reading", W / 2, 520, FONT_SMALL, DARK);
                textWrapped(bookTitle, MARGIN * 2, 556, W - MARGIN * 4, FONT_BODY + 2, BLACK, 2, 6, true);
            }
            hRule(H - 190, LIGHT, MARGIN * 3, W - MARGIN * 3, 2);
            batteryIcon(W / 2 - 50, H - 150, battery, false, BLACK);
            text(std::to_string(battery) + "%", W / 2 - 8, H - 156, FONT_SMALL, INK, true);
            textCentered("Press the BOOT button to wake", W / 2, H - 100, FONT_SMALL, DARK);
        }
    });

    if (raw) DisplayHAL::freeFramebuffer(raw);
}

// ---------------------------------------------------------------------------
// Lock mode (deep sleep)
// ---------------------------------------------------------------------------

#ifdef NATIVE_TESTING
static bool isSystemSleeping = false;
#endif

// Saves a resume breadcrumb, shows the sleep screen, then shuts everything
// down and deep-sleeps with ONLY the BOOT button armed (touch never wakes it, so it
// can live in a bag). esp_deep_sleep_start() never returns: waking resets
// the chip and setup() restores the breadcrumb.
static void enterLockMode(PowerManager::SleepReason reason) {
#ifndef NATIVE_TESTING
    // The shared pin must stay an input until the user releases it; driving
    // CFG_STR high against a held button would short the output to ground.
    waitForPowerButtonRelease();
#endif
    PowerManager::recordSleep(reason);
    AppStorage::SavedSystemState state;
    state.appIndex = Launcher::getInstance().getActiveAppIndex();
    state.isPortrait = true;
    state.internalState = 0;
    state.path = "";

    std::string bookTitle;
    std::string bookAuthor;
    std::string bookPath;
    std::string readingStatus;
    Application* app = Launcher::getInstance().getActiveApp();
    if (app) app->onBeforeSleep();
    EReaderApp* reader = activeReader();
    if (reader && reader->isReadingBook()) {
        readingStatus = reader->getReadingStatusLine();
        reader->prepareForSleep();
        state.internalState = 1; // EReaderApp::STATE_READ
        state.path = reader->getCurrentBookPath();
        bookPath = reader->getCurrentBookPath();
        bookTitle = reader->getCurrentBookTitle();
        bookAuthor = reader->getCurrentBookAuthor();
    }
    AppStorage::saveSystemState(state);

    uint32_t refreshSec = 0;
    if (!reader && app && app->drawSleepScreen()) {
        refreshSec = app->sleepScreenRefreshSec();
        if (refreshSec && s_testRefreshSec) refreshSec = s_testRefreshSec;
    } else if (CalendarApp::drawUpcomingSleepScreen()) {
        refreshSec = CalendarApp::upcomingSleepScreenRefreshSec();
        if (refreshSec && s_testRefreshSec) refreshSec = s_testRefreshSec;
    } else {
        drawSleepScreen(bookTitle, bookAuthor, bookPath, readingStatus);
    }

#ifndef NATIVE_TESTING
    Serial.println("Entering deep sleep (BOOT button wakes)");
    Serial.flush();
    AppComm::deinit();
    // Powers the EPD down, so GPIO0 (CFG_STR) is free to become the wake input.
    PowerManager::prepareHardwareForDeepSleep();

    rtc_gpio_pullup_en(POWER_BUTTON);
    rtc_gpio_pulldown_dis(POWER_BUTTON);
    esp_sleep_enable_ext0_wakeup(POWER_BUTTON, 0);
    s_sleepRefreshArmed = false;
    if (s_testTimerWakeSec > 0) {
        esp_sleep_enable_timer_wakeup((uint64_t)s_testTimerWakeSec * 1000000ULL);
    } else if (refreshSec > 0) {
        s_sleepRefreshArmed = true;
        esp_sleep_enable_timer_wakeup((uint64_t)refreshSec * 1000000ULL);
    }
    esp_deep_sleep_start(); // never returns
#else
    (void)refreshSec;
    printf("NATIVE_TESTING: simulated sleep (click to wake)\n");
    isSystemSleeping = true;
#endif
}

void requestSleepNow() {
    enterLockMode(PowerManager::SLEEP_USER_MENU);
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

#ifndef NATIVE_TESTING
// Light sleep is only worth entering for at least this long.
static const uint32_t MIN_LIGHT_SLEEP_MS = 20;
// Safety net for anything polled from loop() that has no wake source.
static const uint32_t MAX_LIGHT_SLEEP_MS = 60000;

// How long the device can stay in light sleep with nothing but the touch
// panel or power button able to wake it.
static uint32_t lightSleepBudgetMs() {
    uint32_t ms = MAX_LIGHT_SLEEP_MS;
    ms = std::min(ms, Launcher::getInstance().msUntilUpdate());
    // Wake in time to go to deep sleep when the inactivity timeout runs out.
    uint32_t autoSleep = PowerManager::msUntilAutoSleep();
    if (autoSleep != UINT32_MAX) ms = std::min(ms, autoSleep + 50);
    return ms;
}

// The USB Serial/JTAG link (the development console) stops working once the
// chip light-sleeps, and a USB host powers the device anyway.
static bool usbConsoleNeedsAwake() {
    if (s_usbSleepTestUntil != 0) {
        int32_t left = (int32_t)(s_usbSleepTestUntil - millis());
        if (left > 0) return false;
        // After a USBSLEEP test, give the host time to bring the link back
        // (it may no longer be sending the SOFs isUsbHostActive() looks for).
        if (left > -600000) return true;
        s_usbSleepTestUntil = 0;
    }
    return PowerManager::isUsbHostActive();
}

static bool sleepUntilInput() {
    if (!PowerManager::canLightSleep() || usbConsoleNeedsAwake()) return false;
    const uint32_t budgetMs = lightSleepBudgetMs();
    if (budgetMs < MIN_LIGHT_SLEEP_MS) return false;
    if (!touchReadMutex || xSemaphoreTake(touchReadMutex, 0) != pdTRUE) return false;
    const gpio_num_t touchPin = static_cast<gpio_num_t>(TOUCH_INT);
    if (digitalRead(TOUCH_INT) == LOW || digitalRead(POWER_BUTTON) == LOW ||
        uxQueueMessagesWaiting(touchEventQueue) > 0) {
        xSemaphoreGive(touchReadMutex);
        return false;
    }
    Serial.flush();
    PowerManager::relaxCpu();
    gpio_sleep_sel_dis(touchPin);
    gpio_sleep_sel_dis(POWER_BUTTON);
    gpio_intr_disable(touchPin);
    esp_err_t err = gpio_wakeup_enable(touchPin, GPIO_INTR_LOW_LEVEL);
    if (err == ESP_OK) err = gpio_wakeup_enable(POWER_BUTTON, GPIO_INTR_LOW_LEVEL);
    if (err == ESP_OK) err = esp_sleep_enable_gpio_wakeup();
    if (err == ESP_OK) err = esp_sleep_enable_timer_wakeup((uint64_t)budgetMs * 1000ULL);
    const int64_t sleepStart = esp_timer_get_time();
    if (err == ESP_OK) err = esp_light_sleep_start();
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    if (err == ESP_OK) {
        s_lightSleeps++;
        s_lightSleepUs += (uint64_t)(esp_timer_get_time() - sleepStart);
        if (cause == ESP_SLEEP_WAKEUP_TIMER) s_timerWakes++;
    }
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    gpio_wakeup_disable(touchPin);
    gpio_wakeup_disable(POWER_BUTTON);
    gpio_set_intr_type(touchPin, GPIO_INTR_NEGEDGE);
    gpio_intr_enable(touchPin);
    xSemaphoreGive(touchReadMutex);
    if (err != ESP_OK) {
        Serial.printf("[power] light sleep failed: %s\n", esp_err_to_name(err));
        delay(10);
        return false;
    }
    if (cause == ESP_SLEEP_WAKEUP_GPIO &&
        digitalRead(POWER_BUTTON) != LOW && touchReaderTaskHandle) {
        // The sleeping CPU missed the falling edge; read the touch now.
        xTaskNotifyGive(touchReaderTaskHandle);
    }
    return true;
}
#endif

void loop() {
    if (AppComm::hasPending()) PowerManager::boostCpu();
    processSerialCommands();
    AppComm::poll();

    uint32_t now = millis();
#ifndef NATIVE_TESTING
    const bool powerButtonPressed = checkPowerButtonDebouncedPress(now);
#else
    const bool powerButtonPressed = false;
#endif

    // Edge-triggered tap detector: fire once on the first DOWN after the
    // line has been clear for a short debounce window.
    static bool touchDownWaiting = false;
    static bool touchFired = false;
    static uint32_t lastUpTime = 0;
    const uint32_t TAP_DEBOUNCE_MS = 20;

    int tx = -1, ty = -1;
    bool gotTouchEvent = false;
    TapList taps;

#ifndef NATIVE_TESTING
    // Text entry wants every tap, including a second finger landing before
    // the first lifts (the controller then reports one point that jumps).
    const bool typing = activeAppWantsQueuedTaps();
    static int lastDownX = -1, lastDownY = -1;
    TouchEvent ev{};
    while (touchEventQueue && xQueueReceive(touchEventQueue, &ev, 0) == pdTRUE) {
        if (ev.phase == TouchPhase::DOWN) {
            gotTouchEvent = true;
            if (typing && touchDownWaiting && touchFired &&
                (abs(ev.x - lastDownX) > 40 || abs(ev.y - lastDownY) > 40)) {
                touchFired = false; // rollover: treat as a new press
                lastUpTime = ev.ms - TAP_DEBOUNCE_MS;
            }
            touchDownWaiting = true;
            tx = lastDownX = ev.x;
            ty = lastDownY = ev.y;
            if (!touchFired && (typing || taps.count == 0) &&
                static_cast<int32_t>(ev.ms - lastUpTime) >= (int32_t)TAP_DEBOUNCE_MS) {
                taps.add(ev.x, ev.y);
                touchFired = true;
            }
        } else {
            // GT911 also pulses INT for noise/heartbeats; only the release of
            // a press we actually saw counts as activity.
            if (touchDownWaiting) {
                gotTouchEvent = true;
                lastUpTime = ev.ms;
            }
            touchDownWaiting = false;
            touchFired = false;
        }
    }
#else
    gotTouchEvent = DisplayHAL::getTouch(tx, ty);
    if (gotTouchEvent) {
        touchDownWaiting = true;
    } else if (touchDownWaiting) {
        touchDownWaiting = false;
        touchFired = false;
        lastUpTime = now;
    }
#endif

    if (gotTouchEvent) {
        PowerManager::noteUserActivity();
        PowerManager::boostCpu();
    }

#ifdef NATIVE_TESTING
    if (isSystemSleeping) {
        if (gotTouchEvent) {
            isSystemSleeping = false;
            touchFired = true;
            PowerManager::noteUserActivity();
            if (Launcher::getInstance().getActiveApp()) {
                Launcher::getInstance().getActiveApp()->draw();
            } else {
                Launcher::getInstance().drawMenu();
            }
        }
        DisplayHAL::handleEvents();
        if (DisplayHAL::windowShouldClose()) exit(0);
        usleep(10000);
        return;
    }
#endif

    if (powerButtonPressed || PowerManager::shouldAutoSleep()) {
        enterLockMode(powerButtonPressed ? PowerManager::SLEEP_BUTTON :
                                          PowerManager::SLEEP_TIMEOUT); // hardware: never returns
        return;
    }

    uint32_t loopStartTime = millis();

    Launcher::getInstance().loop();

#ifndef NATIVE_TESTING
    if (taps.count == 0 && touchDownWaiting && !touchFired &&
        static_cast<int32_t>(now - lastUpTime) >= (int32_t)TAP_DEBOUNCE_MS) {
        taps.add(tx, ty);
        touchFired = true;
    }
    dispatchTaps(taps);
#else
    if (gotTouchEvent && !touchFired) {
        touchFired = true;
        taps.add(tx, ty);
        dispatchTaps(taps);
    }
    if (!gotTouchEvent) touchFired = false;
    DisplayHAL::handleEvents();
    if (DisplayHAL::windowShouldClose()) exit(0);
#endif

    // Taps that landed while a slow e-ink refresh was running are stale -
    // except while typing, where every key press counts.
    if ((millis() - loopStartTime) > 200 && !activeAppWantsQueuedTaps()) {
#ifndef NATIVE_TESTING
        TouchEvent dump;
        while (touchEventQueue && xQueueReceive(touchEventQueue, &dump, 0) == pdTRUE) { }
#endif
        touchDownWaiting = false;
        touchFired = false;
    }

    // Idle: block until a touch arrives (or ~30ms passes for button/BLE/
    // serial polling) instead of spinning the CPU at full speed.
    if (!AppComm::hasPending()) {
        PowerManager::idleTick();
#ifndef NATIVE_TESTING
        TouchEvent peek;
        if (sleepUntilInput()) return;
        if (touchEventQueue) xQueuePeek(touchEventQueue, &peek, pdMS_TO_TICKS(10));
        else delay(10);
#else
        usleep(10000);
#endif
    }
}

#ifdef NATIVE_TESTING
#include <string.h>
int main(int argc, char** argv) {
    const char* dumpPgm = nullptr;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--debug-screen") == 0) {
            DisplayHAL::setDebugScreen(true);
        } else if (strcmp(argv[i], "--dump-pgm") == 0 && i + 1 < argc) {
            dumpPgm = argv[++i];
        }
    }
    setup();
    if (dumpPgm) {
        DisplayHAL::dumpVisible(dumpPgm);
        printf("Dumped screen PGM to %s\n", dumpPgm);
        return 0;
    }
    while (true) {
        loop();
    }
    return 0;
}
#endif
