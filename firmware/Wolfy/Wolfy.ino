#include <Arduino_Nesso_N1.h>
#include "Application.h"
#include "Board.h"
#include "Screens.h"
#include "Feedback.h"
#include "Motion.h"
#include "ConfigDevice.h"
#include "ChatDevice.h"
#include "HidDevice.h"
#include "HomeDevice.h"
#include "IrDevice.h"
#include "FskDevice.h"
#include "LoRaWanDevice.h"
#include "MeshDevice.h"
#include "MeshtasticDevice.h"
#include "PairDevice.h"
#include "UpdateDevice.h"
#include "NearbyDevice.h"
#include "PortDevice.h"
#include "RadioDevice.h"
#include "RadioSettings.h"
#include "ThemeDevice.h"
#include "SystemDevice.h"
#include <Preferences.h>
#include <esp_sleep.h>

namespace {
wolfy::Registers<TwoWire> registers(Wire);
wolfy::Controls controls;
wolfy::Application app;
struct Devices {
    wolfy::PortDevice ports;
    wolfy::NearbyDevice nearby;
    wolfy::RadioDevice radios;
    wolfy::ThemeDevice themes;
    wolfy::SystemDevice system;
    wolfy::DailyMotionSample dailyMotion{};
    wolfy::HidDevice hid;
    wolfy::HomeDevice home;
    wolfy::WalkieDevice walkie;
    wolfy::RadioSettings& radioSetup = wolfy::radioSettings;
    wolfy::FskDevice fsk;
    wolfy::LoRaWanDevice wan;
    wolfy::ChatDevice chat;
    wolfy::MeshDevice mesh;
    wolfy::PairDevice pair;
    wolfy::MeshtasticDevice meshtastic;
    wolfy::ConfigDevice<wolfy::Navigation> config{app.navigation};
    wolfy::UpdateDevice updates;
} devices;
NessoDisplay display;
LGFX_Sprite frame(&display);
bool buffered = false;
bool displayReady = false;
int backlight = -1;

wolfy::Motion motion(registers);
wolfy::Feedback feedback;
wolfy::NessoBuzzer buzzer;
wolfy::SettingsStore settingsStore;
wolfy::Settings lastAttempt;
bool saved = true;

bool setBacklight(bool awake) {
    if (awake == backlight) return true;
    const uint8_t mask = 1u << LCD_BACKLIGHT.pin;
    uint8_t port;
    if (!registers.read(LCD_BACKLIGHT.address, 0x05, &port, 1)) return false;
    port = awake ? port | mask : port & ~mask;
    backlight = registers.write(LCD_BACKLIGHT.address, 0x05, &port, 1) ? awake : -1;
    return backlight == awake;
}

wolfy::IrDevice sender;
} // namespace

void setup() {
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) controls.waitForNeutral();
    devices.themes.begin();
    devices.radioSetup.begin();
    Preferences prefs;
    app.companion.life().load(prefs);
    lastAttempt = settingsStore.load(prefs, wolfy::Navigation::toolCount);
    saved = !settingsStore.protectedRecord();
    app.navigation.applySettings(lastAttempt);
    pinMode(LORA_CS, OUTPUT);
    digitalWrite(LORA_CS, HIGH);
    Wire.begin(SDA, SCL, 400000);
    Wire.setTimeOut(10);
    displayReady = display.begin(); // Configures both key pull-ups and LCD_BACKLIGHT.
    if (displayReady) {
        display.setRotation(1);
        frame.setColorDepth(16);
        buffered = frame.createSprite(240, 135) != nullptr;
    }
}

void loop() {
    const uint32_t now = millis();
    const auto input = controls.poll(now, registers);
    bool redraw = app.update(now, input, registers, motion, sender, devices, displayReady);
    const auto& settings = app.navigation.settings();
    feedback.update(registers, app.companion, buzzer, settings.volume,
                    app.toolbox.toneHz(millis()));
    auto& music = app.toolbox.native.get<wolfy::MusicApp>();
    if (music.active() && !feedback.soundOk()) {
        music.audioFailed();
        app.navigation.cancelActivation();
        redraw = true;
    }
    Preferences prefs;
    auto& life = app.companion.life();
    const bool failed = life.failed();
    life.save(now, prefs);
    if (failed != life.failed()) redraw = true;
    if (std::memcmp(&settings, &lastAttempt, sizeof settings)) {
        lastAttempt = settings;
        saved = settingsStore.save(prefs, settings, wolfy::Navigation::toolCount);
        redraw = true;
    }
    if (app.sleepRequested) {
        if (saved && feedback.quiet() && setBacklight(false) &&
            esp_sleep_enable_timer_wakeup(60000000ULL) == ESP_OK)
            esp_deep_sleep_start();
        app.navigation.message = "Sleep failed";
    }
    if (redraw && displayReady && app.navigation.awake()) {
        auto draw = [](auto& canvas) {
            wolfy::renderScreen(canvas, app.navigation, app.battery.display(), app.level,
                                app.remote.model(), app.remote.configured(), app.remote.status(),
                                app.companion, saved, app.gyroReady(), app.toolbox, app.remote.climate());
        };
        if (buffered) {
            draw(frame);
            frame.pushSprite(0, 0);
        } else {
            draw(display);
        }
    }

    setBacklight(app.navigation.awake());
    delay(5);
}
