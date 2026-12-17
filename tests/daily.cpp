#include <cassert>
#include <string>
#include <vector>
#include "FocusApp.h"
#include "GamesApp.h"
#include "MotionApp.h"

using namespace wolfy;

struct Devices { DailyMotionSample dailyMotion{}; };

struct Canvas {
    float size = 1;
    int moon = -1, net = -1;
    Rect outline{};
    std::vector<std::string> labels;
    std::vector<Rect> bounds;
    std::vector<int> pattern;

    void setTextSize(float scale) { size = scale; }
    void setTextColor(uint16_t) {}
    void fillRect(int x, int y, int w, int h, uint16_t) {
        assert(x >= 0 && y >= 32 && w > 0 && h > 0 && x + w <= 240 && y + h <= 135);
        if (w == 34 && h == 5) net = x + w / 2;
    }
    void fillRoundRect(int x, int y, int w, int h, int r, uint16_t color) {
        fillRect(x, y, w, h, color);
        if (r == 8 && color == ui::amber) {
            assert(!outline.w);
            outline = {x, y, w, h};
        }
    }
    void fillCircle(int x, int y, int r, uint16_t color) {
        fillRect(x - r, y - r, 2*r + 1, 2*r + 1, color);
        moon = x;
    }
    void drawString(const char* text, int x, int y) {
        const int w = int(std::strlen(text)) * int(6 * size);
        const int h = int(8 * size);
        fillRect(x, y, w, h, 0);
        for (auto r : bounds)
            assert(x + w <= r.x || r.x + r.w <= x || y + h <= r.y || r.y + r.h <= y);
        bounds.push_back({x, y, w, h});
        labels.emplace_back(text);
        if (labels.back() == "<" || labels.back() == ">") pattern.push_back(*text == '<' ? 1 : 2);
    }
    bool has(const char* text) const {
        for (const auto& t : labels) if (t == text) return true;
        return false;
    }
};

struct Suite {
    NativeRegistry<FocusApp, MotionApp, GamesApp> apps;
    Devices devices;
    uint32_t now = UINT32_MAX - 100;
    int index = -1;

    bool poll(uint32_t delta = 0, int press = -1, DailyMotionSample sample = {}) {
        devices.dailyMotion = sample;
        now += delta;
        return apps.update(index, now, press, devices, "Off");
    }
    void open(int app) {
        index = app;
        assert(poll(0, 0)); // A held release on entry cannot start an activity.
    }
    Canvas view(int focus = 0) {
        Canvas c;
        apps.render(index, c, focus);
        const auto target = apps.descriptors[index].controls[focus];
        assert(c.outline.x == target.x && c.outline.y == target.y &&
               c.outline.w == target.w && c.outline.h == target.h);
        return c;
    }
};

static void focus() {
    Suite s;
    auto& timer = s.apps.get<FocusApp>();
    s.open(0);
    assert(!timer.active() && s.view().has("25:00"));
    s.poll(0, 0);
    assert(!s.poll(500));
    s.poll(500, 0);
    assert(!timer.active() && s.view().has("24:59"));
    s.poll(3600000, 0);
    assert(s.view().has("24:59") && !timer.takeEvent());
    s.poll(1499000, 0);
    assert(!timer.active() && s.view().has("Break"));
    assert(timer.takeEvent() == LifeEvent::Focus && !timer.takeEvent());
    s.poll(0, 0);
    assert(s.view().has("05:00"));
    s.poll(300000);
    assert(s.view().has("Work") && !timer.takeEvent());
    s.poll(0, 2);
    for (int i = 0; i < 110; ++i) s.poll(0, 4);
    assert(s.view(4).has("99:00"));
    for (int i = 0; i < 110; ++i) s.poll(0, 3);
    assert(s.view(3).has("01:00"));
    s.poll(0, 0);
    s.poll(59000, 4);
    assert(s.view().has("00:01"));
    s.poll(1000);
    assert(timer.takeEvent() == LifeEvent::Focus && !timer.takeEvent());
    s.poll(0, 2);
    s.poll(0, 0);
    s.poll(3723000, 0);
    assert(s.view().has("01:02:03"));
    s.poll(0, 0);
    s.poll(UINT32_MAX);
    assert(s.view().has("99:59:59") && !timer.takeEvent());
    s.poll(0, 2);
    s.poll(0, 0);
    s.poll(1500000, 1);
    assert(!timer.active() && !timer.takeEvent());
    s.poll(0, 0);
    s.open(-1);
    s.poll(1500000);
    s.open(0);
    assert(!timer.active() && !timer.takeEvent() && s.view().has("25:00"));
}

static void motion() {
    Suite s;
    auto& tracker = s.apps.get<MotionApp>();
    s.open(1);
    assert(!tracker.active());
    s.poll(0, 0);
    assert(s.view().has("No IMU"));
    const DailyMotionSample level{true, 0, 0, 1}, peak{true, 0, 0, 1.25f};
    s.poll(40, -1, level);
    assert(s.view().has("Still"));
    s.poll(40, -1, peak);
    s.poll(40, -1, peak);
    s.poll(40, -1, level);
    s.poll(40, -1, peak);
    assert(tracker.steps() == 1 && s.view().has("Moving"));
    for (int i = 0; i < 15; ++i) s.poll(40, -1, level);
    assert(s.view().has("Still"));
    s.poll(40, -1, peak);
    assert(tracker.steps() == 2);
    s.poll(100);
    assert(s.view().has("No IMU"));
    s.poll(40, -1, level);
    s.poll(40, -1, {true, NAN, 0, 1});
    assert(s.view().has("No IMU"));
    s.poll(40, 0);
    assert(!tracker.active() && tracker.steps() == 2);
    s.poll(40, 1);
    assert(!tracker.steps());
    s.poll(0, 0);
    s.open(-1);
    assert(!tracker.active());
}

static void games(bool tilt) {
    Suite s;
    auto& game = s.apps.get<GamesApp>();
    s.open(2);
    assert(!game.active() && s.view().has("Moon Net"));
    auto move = [&](int button) {
        if (tilt) {
            s.poll(40, -1, {true, 0, 0, 1});
            const DailyMotionSample direction{true, button == 1 ? -0.5f : 0.5f, 0, 0.87f};
            s.poll(40, -1, direction);
            s.poll(40, -1, direction); // Holding cannot repeat.
        } else s.poll(120, button);
    };
    s.poll(0, 0);
    assert(s.view().has("No IMU / buttons"));
    for (int drop = 0; drop < 4; ++drop) {
        const auto start = s.now;
        const auto c = s.view();
        assert(c.net >= 0 && c.moon >= 0 && c.net != c.moon);
        const int button = c.net < c.moon ? 2 : 1;
        move(button);
        if (s.view().net != c.moon) move(button);
        assert(s.view().net == c.moon);
        s.poll(2500 - (s.now - start));
    }
    assert(!game.active() && s.view().has("You won!"));
    assert(game.takeEvent() == LifeEvent::Win && !game.takeEvent());
    s.poll(0, 0);
    s.poll(2500);
    assert(game.takeEvent() == LifeEvent::Miss && !game.takeEvent());
    s.poll(0, 2);
    assert(s.view().has("Echo Pass"));
    s.poll(0, 0);
    auto pattern = s.view().pattern;
    assert(pattern.size() == 4);
    s.poll(3000);
    assert(s.view().has("Your turn") && s.view().pattern.empty());
    for (int button : pattern) move(button);
    assert(!game.active() && game.takeEvent() == LifeEvent::Win && !game.takeEvent());
    s.poll(0, 0);
    const int wrong = 3 - s.view().pattern[0];
    s.poll(3000);
    move(wrong);
    assert(game.takeEvent() == LifeEvent::Miss);
    s.poll(0, 0);
    s.poll(18000);
    assert(game.takeEvent() == LifeEvent::Miss);
    s.poll(0, 0);
    s.poll(10, 0);
    assert(!game.active() && !game.takeEvent());
    s.poll(0, 0);
    s.open(-1);
    assert(!game.active() && !game.takeEvent());
}

int main() {
    focus();
    motion();
    games(false);
    games(true);
    Suite s;
    for (int i = 0; i < 50; ++i) {
        for (int app = 0; app < s.apps.count; ++app) {
            s.open(app);
            for (int j = 0; j < s.apps.descriptors[app].count; ++j) s.view(j);
        }
        s.open(-1);
    }
}
