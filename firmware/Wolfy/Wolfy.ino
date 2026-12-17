#include <Arduino_Nesso_N1.h>
#include "Application.h"
#include "Board.h"
#include "Screens.h"
#include "Feedback.h"
#include "Motion.h"
#include "NearbyDevice.h"
#include "PortDevice.h"
#include "RadioDevice.h"
#include "ThemeDevice.h"
#include "SystemDevice.h"
#include <Preferences.h>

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
} devices;
NessoDisplay display;
LGFX_Sprite frame(&display);
bool buffered = false;
bool displayReady = false;
int backlight = -1;

wolfy::Motion motion(registers);
wolfy::Feedback feedback;
bool soundSaved = true;

bool saveSound(bool enabled) {
    Preferences prefs;
    if (!prefs.begin("wolfy", false)) return false;
    const bool saved = prefs.putBool("sound", enabled) == 1;
    prefs.end();
    return saved;
}

// Keep the transmitter disconnected until the profile and driver are verified.
struct DisabledSender {
    bool send(const char*, uint32_t, uint32_t) { return false; }
} sender;
} // namespace

void setup() {
    devices.themes.begin();
    Preferences prefs;
    if (prefs.begin("wolfy", true)) {
        app.companion.setSound(prefs.getBool("sound", false));
        prefs.end();
    }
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
    const bool sound = app.companion.sound();
    const bool redraw = app.update(now, input, registers, motion, sender, devices, displayReady);
    feedback.update(registers, app.companion);
    if (sound != app.companion.sound()) soundSaved = saveSound(app.companion.sound());
    if (redraw && displayReady) {
        auto draw = [](auto& canvas) {
            wolfy::renderScreen(canvas, app.navigation, app.battery.display(), app.level,
                                app.remote.model(), app.remote.configured(), app.remote.status(),
                                app.companion, soundSaved, app.gyroReady(), app.toolbox);
        };
        if (buffered) {
            draw(frame);
            frame.pushSprite(0, 0);
        } else {
            draw(display);
        }
    }

    // PI4IOE5V6408 output port. Preserve adjacent outputs and retry failed writes.
    const bool awake = app.navigation.awake();
    if (awake != backlight) {
        const uint8_t mask = 1u << LCD_BACKLIGHT.pin;
        uint8_t port;
        if (registers.read(LCD_BACKLIGHT.address, 0x05, &port, 1)) {
            port = awake ? port | mask : port & ~mask;
            backlight = registers.write(LCD_BACKLIGHT.address, 0x05, &port, 1) ? awake : -1;
        }
    }
    delay(5);
}
