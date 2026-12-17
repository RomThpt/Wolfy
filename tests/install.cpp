#include "ThemeView.h"
#include "ThemeStore.h"

#include <cassert>
#include <string>

using namespace wolfy;

struct Flash {
    uint8_t bytes[131072];
    bool present = true, torn = false;
    int changes = 0;

    Flash() { std::memset(bytes, 0xff, sizeof bytes); }
    const uint8_t* data() const { return present ? bytes : nullptr; }

    bool erase(size_t offset, size_t count) {
        assert(offset + count <= sizeof bytes && !(offset % 4096) && !(count % 4096));
        std::memset(bytes + offset, 0xff, count);
        ++changes;
        return true;
    }

    bool write(size_t offset, const void* src, size_t count) {
        assert(offset + count <= sizeof bytes);
        for (size_t i = 0; i < count; ++i) {
            const auto value = static_cast<const uint8_t*>(src)[i];
            assert((bytes[offset + i] & value) == value); // Flash only clears bits.
        }
        std::memcpy(bytes + offset, src, torn ? count / 2 : count);
        ++changes;
        return !torn;
    }
};

using Store = ThemeStore<Flash>;
static uint8_t bytes[theme::size];

static void renameTheme(const char* name) {
    std::memset(bytes + 4, 0, 24);
    std::memcpy(bytes + 4, name, std::strlen(name));
    const auto crc = theme::detail::crc32(bytes, sizeof bytes - 4);
    for (int i = 0; i < 4; ++i) bytes[52320 + i] = crc >> (8 * i);
    assert(theme::valid(bytes, sizeof bytes));
}

static void restore(Flash& flash, const char* name) {
    Store boot(flash);
    boot.load();
    assert(!std::strcmp(theme::name(), name));
}

static void interruptedClaim() {
    Flash flash;
    Store store(flash);
    flash.bytes[0] = 'W';
    assert(!store.prepare() && !flash.changes);
    flash.bytes[0] = 0xff;
    assert(store.prepare() && store.append(bytes, sizeof bytes) && store.commit());
    flash.torn = true;
    assert(!store.prepare()); // First use of the other slot.
    const auto changes = flash.changes;
    restore(flash, "Pines");
    assert(!store.prepare() && flash.changes == changes);
    assert(!store.reset()); // Interrupt reset too.
    restore(flash, "Pines");
    flash.torn = false;
    assert(store.reset());
    restore(flash, "Evergreen");
    assert(!store.prepare() && flash.changes == changes + 2);
    assert(flash.bytes[Store::slot] == 'W');
}

static void storage() {
    Flash flash;
    Store store(flash);
    flash.present = false;
    restore(flash, "Evergreen");
    assert(!store.prepare());
    flash.present = true;
    flash.bytes[120000] = 0;
    assert(!store.prepare() && !flash.changes);
    flash.bytes[120000] = 0xff;
    assert(store.prepare() && store.append(bytes, sizeof bytes));
    restore(flash, "Evergreen"); // Fully received, still uncommitted.
    assert(store.commit());
    restore(flash, "Pines");
    renameTheme("Lake");
    assert(store.prepare() && store.append(bytes, 1000) && !store.commit());
    restore(flash, "Pines");
    assert(store.prepare() && !store.append(bytes, sizeof bytes + 1));
    bytes[100] ^= 1;
    assert(store.prepare() && store.append(bytes, sizeof bytes) && !store.commit());
    bytes[100] ^= 1;
    restore(flash, "Pines");
    assert(store.prepare() && store.append(bytes, sizeof bytes));
    flash.torn = true;
    assert(!store.commit());
    flash.torn = false;
    restore(flash, "Pines");
    assert(store.prepare() && store.append(bytes, sizeof bytes) && store.commit());
    restore(flash, "Lake");
    flash.bytes[Store::slot + 6000] ^= 1; // Damage the newest committed bitmap.
    restore(flash, "Pines");
    store.load();
    assert(store.reset());
    restore(flash, "Evergreen");
    assert(store.prepare() && store.append(bytes, sizeof bytes) && store.commit());
    restore(flash, "Lake");
    theme::apply(nullptr);
}

static void library() {
    Flash flash;
    Store store(flash);
    assert(!store.slotName(-1) && !store.slotName(2) && !store.selectSlot(0));
    for (const char* name : {"Pines", "Lake"}) {
        renameTheme(name);
        assert(store.prepare() && store.append(bytes, sizeof bytes));
        assert(!store.selectSlot(0));
        assert(store.commit());
    }
    assert(!std::strcmp(store.slotName(0), "Pines") && !std::strcmp(store.slotName(1), "Lake"));
    const int writes = flash.changes;
    assert(store.selectSlot(1) && flash.changes == writes);
    flash.torn = true;
    assert(!store.selectSlot(0));
    restore(flash, "Lake");
    flash.torn = false;
    assert(store.selectSlot(0) && flash.changes == writes + 2);
    restore(flash, "Pines");
    store.load();
    flash.torn = true;
    assert(!store.reset());
    restore(flash, "Pines");
    flash.torn = false;
    assert(store.reset());
    restore(flash, "Evergreen");
    flash.torn = true;
    assert(!store.selectSlot(0));
    restore(flash, "Evergreen");
    flash.torn = false;
    assert(store.selectSlot(0));
    restore(flash, "Pines");
    assert(store.selectSlot(1));
    restore(flash, "Lake");
    flash.bytes[Store::slot + 6000] ^= 1;
    assert(!store.slotName(1) && !store.selectSlot(1));
    store.load();
    assert(!std::strcmp(theme::name(), "Pines"));
    assert(store.prepare() && store.append(bytes, 64));
    store.cancel();
    assert(!store.selectSlot(1) && store.selectSlot(0));
    restore(flash, "Pines");
    theme::apply(nullptr);
}

struct Port {
    std::string input, output;
    size_t index = 0;
    bool available() const { return index < input.size(); }
    int read() { return uint8_t(input[index++]); }
    size_t print(const char* response) {
        output += response;
        return std::strlen(response);
    }
};

static void serial() {
    Flash flash;
    Store store(flash);
    Port p;
    ThemeSerial usb;
    p.input = "WFY0\n";
    assert(usb.poll(0, p, store) == Transfer::Failed && p.output == "ERR\n");
    assert(!flash.changes);
    p = {};
    usb = {};
    p.input = "WFY1\nabc";
    assert(usb.poll(0, p, store) == Transfer::Waiting && p.output == "READY\n");
    assert(usb.poll(1, p, store) == Transfer::Waiting);
    assert(usb.poll(5001, p, store) == Transfer::Failed && p.output == "READY\nERR\n");

    for (int attempt = 0; attempt < 3; ++attempt) {
        p = {};
        usb = {};
        p.input = "WF";
        assert(usb.poll(0, p, store) == Transfer::Waiting && p.output.empty());
        p.input += "Y1\n";
        assert(usb.poll(1, p, store) == Transfer::Waiting && p.output == "READY\n");
        for (size_t i = 0; i < 204; ++i) {
            p.output.clear();
            p.input.append(reinterpret_cast<char*>(bytes + i * 256), 256);
            assert(usb.poll(2 + i, p, store) == Transfer::Waiting && p.output == "NEXT\n");
        }
        p.output.clear();
        p.input.append(reinterpret_cast<char*>(bytes + 204 * 256), 100);
        if (attempt == 0) p.input.back() ^= 1;
        if (attempt == 1) p.input += 'x';
        if (attempt == 2) {
            assert(usb.poll(206, p, store) == Transfer::Installed && p.output == "OK\n");
            restore(flash, "Lake");
        } else {
            assert(usb.poll(206, p, store) == Transfer::Failed && p.output == "ERR\n");
            restore(flash, "Evergreen");
        }
    }
    theme::apply(nullptr);
}

struct Device {
    bool running = false, failStop = false;
    int resets = 0;
    Transfer outcome = Transfer::Waiting;

    bool start(ThemeMode mode, ThemeInstall::Password& password) {
        assert(!running && !*password && mode != ThemeMode::Off);
        if (mode == ThemeMode::Wifi) std::strcpy(password, "ABCDEFGHIJKL");
        running = true;
        return true;
    }

    Transfer poll(uint32_t) { assert(running); return outcome; }
    bool stop() { assert(running); running = failStop; return !running; }
    bool reset() { assert(!running); ++resets; return true; }
};

struct Canvas {
    float size = 1;
    std::string labels;
    void setTextSize(float scale) { size = scale; }
    void setTextColor(uint16_t) {}
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
    void drawString(const char* label, int x, int y) {
        assert(y >= 32 && y + 8 * size <= 135);
        assert(x >= 0 && x + std::strlen(label) * 6 * size <= (x < 170 ? 166 : 240));
        labels += label;
    }
};

static bool shows(const ThemeInstall& app, const char* text) {
    Canvas c;
    ui::themes(c, 0, app);
    return c.labels.find(text) != std::string::npos;
}

static void publishedBeforeDisconnect() {
    // The browser may still be receiving its confirmation. Neither a tap,
    // a timeout nor loss of the AP can revoke an already committed upload.
    for (int i = 0; i < 3; ++i) {
        ThemeInstall app;
        Device device;
        assert(app.update(0, true, 1, device));
        device.outcome = Transfer::Committed;
        assert(!app.update(1, true, -1, device));
        device.outcome = Transfer::Waiting;
        assert(!app.update(2, true, -1, device));
        if (i == 0) device.outcome = Transfer::Failed;
        assert(app.update(i == 1 ? ThemeInstall::limitMs : 3, true, i == 2 ? 1 : -1, device));
        assert(!device.running && shows(app, "Installed"));
    }
}

static void sessions() {
    ThemeInstall app;
    Device device;
    assert(!app.update(0, true, -1, device));
    assert(!app.update(1, false, 1, device));
    assert(!device.running && shows(app, "Evergreen"));
    assert(app.update(2, true, 0, device) && shows(app, "USB ready"));
    assert(app.update(3, true, 1, device) && shows(app, "ABCDEFGHIJKL"));
    device.failStop = true;
    assert(app.update(4, false, -1, device) && app.stopping() && !*app.password());
    device.failStop = false;
    assert(app.update(5, true, 2, device) && !device.running && !device.resets);
    assert(app.update(6, true, 2, device) && device.resets == 1);

    const uint32_t first = UINT32_MAX - 100;
    assert(app.update(first, true, 1, device));
    assert(!app.update(first + ThemeInstall::limitMs - 1, true, -1, device));
    assert(app.update(first + ThemeInstall::limitMs, true, 0, device));
    assert(!device.running && !*app.password() && shows(app, "Timed out"));

    for (int i = 0; i < 50; ++i) {
        assert(app.update(i, true, i % 2, device));
        assert(app.update(i, i % 4 < 2, i % 2, device));
        assert(!device.running && !app.active() && !*app.password());
    }
    device.outcome = Transfer::Installed;
    assert(app.update(100, true, 1, device));
    assert(app.update(110, true, -1, device) && shows(app, "Installed"));
    assert(!device.running && !app.active());
}

int main() {
    std::memcpy(bytes, theme::detail::evergreenHeader, 96);
    for (int i = 0; i < 52224; ++i) {
        bytes[96 + i] = theme::detail::pixel(i * 2) << 4 | theme::detail::pixel(i * 2 + 1);
    }
    renameTheme("Pines");
    interruptedClaim();
    storage();
    library();
    serial();
    sessions();
    publishedBeforeDisconnect();
}
