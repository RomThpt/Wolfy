#include "LifeView.h"

#include <cassert>
#include <string>

using namespace wolfy;

struct Storage {
    bool begin(const char* name, bool readOnly) {
        assert(!opened && !std::strcmp(name, "wolfy"));
        writing = !readOnly;
        if (writing) ++attempts;
        opened = available;
        return opened;
    }
    void end() {
        assert(opened);
        opened = false;
    }
    bool isKey(const char* key) {
        assert(opened && !std::strcmp(key, "life1"));
        return present;
    }
    uint32_t getUInt(const char* key, uint32_t fallback) {
        return isKey(key) ? value : fallback;
    }
    size_t putUInt(const char* key, uint32_t word) {
        assert(writing && opened && !std::strcmp(key, "life1"));
        if (!writable) return 0;
        present = true;
        value = word;
        return sizeof(word);
    }
    bool available = true;
    bool writable = true;
    bool present = false;
    bool opened = false;
    bool writing = false;
    uint32_t value = 0;
    int attempts = 0;
};

static void persistence() {
    Life life;
    Storage prefs;
    life.load(prefs);
    life.save(0, prefs);
    assert(!life.dirty() && !life.failed() && prefs.attempts == 0);
    const uint32_t start = UINT32_MAX - 100;
    for (unsigned i = 0; i < 30; ++i) {
        life.record(start + i, LifeEvent::Howl);
        life.save(start + i, prefs);
    }
    life.save(start + 4999, prefs);
    assert(life.dirty() && life.xp() == 30 && prefs.attempts == 0);
    life.save(start + 5000, prefs);
    assert(!life.dirty() && !life.failed() && !prefs.opened && prefs.attempts == 1);
    Life restored;
    restored.load(prefs);
    assert(restored.level() == 2 && restored.xp() == 30);
    assert(restored.badges() == 2 && restored.mood() == Mood::Happy);
    life.record(start + 5001, LifeEvent::Miss);
    prefs.writable = false;
    life.save(start + 64999, prefs);
    assert(prefs.attempts == 1);
    life.save(start + 65000, prefs);
    assert(life.dirty() && life.failed() && prefs.attempts == 2 && !prefs.opened);
    prefs.available = false;
    life.save(start + 125000, prefs);
    assert(life.failed() && prefs.attempts == 3);
    prefs.available = prefs.writable = true;
    life.save(start + 184999, prefs);
    assert(prefs.attempts == 3);
    life.save(start + 185000, prefs);
    assert(!life.dirty() && !life.failed() && prefs.attempts == 4);
    restored.load(prefs);
    assert(restored.mood() == Mood::Shy && restored.xp() == 30);

    const uint32_t previous = prefs.value;
    prefs.available = false;
    restored.load(prefs);
    prefs.available = true;
    restored.record(0, LifeEvent::Pet);
    restored.save(5000, prefs);
    assert(restored.failed() && prefs.value == previous);
    for (uint32_t invalid : {0u, 0xffffffffu, 0x01000fffu, 0x01007000u}) {
        prefs.value = invalid;
        restored.load(prefs);
        assert(restored.failed() && restored.xp() == 0);
        restored.record(0, LifeEvent::Tool);
        restored.save(5000, prefs);
        assert(restored.failed() && prefs.value == invalid);
    }
}

static void outcomes() {
    Companion wolf;
    wolf.setSound(true);
    wolf.enter(0);
    assert(wolf.pet(0) && !wolf.pet(349) && wolf.life().xp() == 1);
    assert(wolf.howl(350));
    assert(!wolf.twist(700, 0) && wolf.twist(740, 200));
    assert(wolf.life().xp() == 3 && wolf.life().badges() == 7);
    wolf.leave();
    assert(!wolf.pet(0) && !wolf.howl(0));
    wolf.event(0, LifeEvent::Tool);
    assert(!wolf.light() && !wolf.beep() && wolf.pose() == Pose::Idle);
    wolf.enter(100);
    assert(wolf.pose() == Pose::Success && wolf.life().mood() == Mood::Proud);
    wolf.event(200, LifeEvent::Focus);
    assert(wolf.pose() == Pose::Focus);
    wolf.event(300, LifeEvent::Win);
    assert(wolf.pose() == Pose::Win);
    wolf.event(400, LifeEvent::Theme);
    assert(wolf.pose() == Pose::Paint);
    wolf.event(500, LifeEvent::Miss);
    assert(wolf.pose() == Pose::Miss && !wolf.light() && !wolf.beep());
    assert(wolf.life().xp() == 23 && wolf.life().mood() == Mood::Shy);
    wolf.leave();
    wolf.event(501, LifeEvent::Tool);
    wolf.enter(502, true);
    assert(wolf.pose() == Pose::Wake && !wolf.light() && !wolf.beep());
    wolf.leave();
    wolf.enter(600);
    assert(wolf.pose() == Pose::Idle && wolf.life().level() == 2);
    for (int i = 0; i < 15; ++i) wolf.event(1000, LifeEvent::Win);
    assert(wolf.life().xp() == 103);
    wolf.update(2199, -1, false);
    assert(wolf.pose() == Pose::Win);
    wolf.update(2200, -1, false);
    assert(wolf.pose() == Pose::Meteor && !wolf.beep());
    wolf.update(3400, -1, false);
    assert(wolf.pose() == Pose::Idle);
    wolf.update(18999, -1, false);
    assert(wolf.pose() == Pose::Doze);
    wolf.update(19000, -1, false);
    assert(wolf.pose() == Pose::Night && !wolf.beep() && !wolf.light());
    wolf.update(19001, 15, false);
    assert(wolf.pose() == Pose::Tired);
    wolf.update(19002, 10, true);
    assert(wolf.pose() == Pose::Charging);
    for (int i = 0; i < 20000; ++i) wolf.event(20000, LifeEvent::Win);
    assert(wolf.life().xp() == 2474 && wolf.life().level() == 99);
}

static void motion() {
    Companion wolf;
    uint32_t now = UINT32_MAX - 60;
    auto sample = [&](float z) { return wolf.acceleration(now += 40, 0, 0, z); };
    assert(!sample(1));
    wolf.enter(now);
    assert(!sample(-1) && !sample(-1));
    assert(!sample(1) && !sample(-1) && sample(-1));
    assert(wolf.pose() == Pose::Flip && wolf.light());
    assert(!sample(1) && !sample(-1) && !sample(-1));
    now += 1800;
    assert(!sample(1) && !sample(2) && !sample(2));
    wolf.accelLost();
    assert(!sample(1) && !sample(2));
    now += 120;
    assert(!sample(1) && !sample(2));
    assert(!sample(NAN) && !sample(1) && !sample(2));
    assert(!sample(1) && sample(2));
    assert(wolf.pose() == Pose::Shake && wolf.life().mood() == Mood::Playful);
    assert(wolf.life().xp() == 2 && wolf.life().badges() == 24);
    now += 1800;
    assert(!sample(1) && !sample(-1));
    wolf.leave();
    wolf.enter(now);
    assert(!sample(-1) && !sample(-1));
}

struct Canvas {
    void setTextSize(float size) { assert(size == 1); }
    void setTextColor(uint16_t) {}
    void drawString(const char* text, int x, int y) {
        assert(layout::title.contains(x, y));
        assert(layout::title.contains(x + int(std::strlen(text)) * 6 - 1, y + 7));
        labels += text;
    }
    void fillRect(int x, int y, int w, int h, uint16_t color) {
        assert(x >= 0 && y >= 0 && x + w <= 80 && y + h <= 80);
        if (h == 2) ++marks;
        if (color == 0x1234) custom = true;
    }
    int marks = 0;
    bool custom = false;
    std::string labels;
};

static void render() {
    Canvas title;
    Companion wolf;
    for (int i = 0; i < 3000; ++i) wolf.life().record(0, LifeEvent::Shake);
    ui::lifeTitle(title, wolf);
    assert(title.labels == "WolfyLv 99  2474 XPPlayful  1/9 badges");

    static uint8_t bytes[theme::size];
    std::memcpy(bytes, theme::detail::evergreenHeader, 96);
    std::memset(bytes + 96, 0x99, sizeof(bytes) - 100);
    bytes[44] = 0x34;
    bytes[45] = 0x12;
    const auto crc = theme::detail::crc32(bytes, sizeof(bytes) - 4);
    for (int i = 0; i < 4; ++i) bytes[sizeof(bytes) - 4 + i] = crc >> (8 * i);
    assert(theme::valid(bytes, sizeof(bytes)));
    for (bool custom : {false, true}) {
        theme::apply(custom ? bytes : nullptr);
        for (int p = int(Pose::Shake); p <= int(Pose::Night); ++p) {
            for (int frame = 0; frame < 4; ++frame) {
                Canvas canvas;
                theme::drawSprite(canvas, 0, 0, Pose(p), frame);
                assert(canvas.marks > 0 && canvas.custom == custom);
            }
        }
    }
    theme::apply(nullptr);
}

int main() {
    persistence();
    outcomes();
    motion();
    render();
}
