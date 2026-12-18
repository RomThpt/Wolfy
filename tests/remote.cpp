#include <cassert>
#include <cstring>
#include "Remote.h"
#include "Routes.h"

using namespace wolfy;

// Synthetic values for the fake transmitter only.
constexpr NecTv profile{"Test TV", 100, 0, 2, 3, 255, true};
constexpr IrPulse off[]{{3200, 1600}, {400, 400}, {400, 2000}};
constexpr IrPulse fan[]{{3200, 1600}, {400, 1200}, {400, 2000}};
constexpr IrPulse cool22[]{{3200, 1600}, {400, 400}, {400, 400}, {400, 2000}};
constexpr IrPulse cool24[]{{3200, 1600}, {400, 400}, {400, 1200}, {400, 2000}};
constexpr ClimateProfile ac{"Test AC", off, fan, cool22, cool24, true};
static_assert(profile.ready() && ac.ready());

struct FakeSender {
    bool success = true;
    int calls = 0;
    uint32_t last = 0;
    IrFrame expectedAc{};

    bool send(IrFrame frame) {
        ++calls;
        assert(frame.valid());
        if (expectedAc.size()) {
            assert(frame.size() == expectedAc.size());
            for (size_t i = 0; i < frame.size(); ++i)
                assert(frame[i].mark == expectedAc[i].mark && frame[i].space == expectedAc[i].space);
        } else {
            assert(frame.size() == 34 && frame[0].mark == 9000 && frame[0].space == 4500);
            assert(frame[33].mark == 560 && frame[33].space == 32767);
            uint8_t bytes[4]{};
            for (int i = 0; i < 32; ++i) {
                auto p = frame[1 + i];
                assert(p.mark == 560 && (p.space == 560 || p.space == 1690));
                if (p.space == 1690) bytes[i / 8] |= 1 << (i % 8);
            }
            assert(bytes[0] == profile.address && bytes[0] + bytes[1] == 255);
            assert(bytes[2] + bytes[3] == 255);
            last = bytes[2];
        }
        return success;
    }
};

static void checkDisabled(Remote remote) {
    FakeSender sender;
    assert(!remote.configured());
    assert(std::strcmp(remote.model(), "") == 0);
    constexpr Action controls[]{
        Action::Power, Action::Mute, Action::VolumeDown, Action::VolumeUp
    };
    for (Action action : controls) {
        remote.update(0, action, sender);
        assert(std::strcmp(remote.status(), "No remote configured") == 0);
    }
    assert(sender.calls == 0);
}

static void disabledProfiles() {
    checkDisabled(Remote{});
    NecTv invalid = profile;
    invalid.verified = false;
    checkDisabled(Remote{invalid});
    invalid = profile;
    invalid.model = "";
    checkDisabled(Remote{invalid});
    invalid = profile;
    invalid.address = 256;
    checkDisabled(Remote{invalid});
    invalid = profile;
    invalid.power = invalid.mute;
    checkDisabled(Remote{invalid});
    invalid = profile;
    invalid.volumeDown = 256;
    checkDisabled(Remote{invalid});
}

static void disabledClimate() {
    auto check = [](ClimateProfile invalid) {
        Remote remote{profile, invalid};
        FakeSender sender;
        remote.update(1, Action::NextProfile, sender);
        assert(remote.climate() && !sender.calls);
        checkDisabled(remote);
    };
    check({});
    auto bad = ac;
    bad.verified = false;
    check(bad);
    bad = ac;
    bad.model = nullptr;
    check(bad);
    bad = ac;
    bad.cool24 = {};
    check(bad);
    constexpr IrPulse duplicate[]{{3200, 1600}, {400, 400}, {400, 3000}};
    constexpr IrPulse zero[]{{3000, 1500}, {0, 1000}};
    constexpr IrPulse overflow[]{{3000, 1500}, {400, 32768}};
    constexpr IrPulse longMark[]{{10001, 1500}, {400, 1000}};
    constexpr IrPulse longFrame[]{{10000, 32000}, {10000, 32000}, {10000, 32000},
                                  {10000, 32000}, {10000, 32000}, {10000, 32000}};
    const IrFrame invalid[]{duplicate, zero, overflow, longMark, longFrame};
    for (auto frame : invalid) {
        bad.cool24 = frame;
        check(bad);
    }
}

static void feedback() {
    Remote remote(profile);
    FakeSender sender;
    assert(remote.configured());
    assert(std::strcmp(remote.model(), "Test TV") == 0);
    remote.update(0, Action::Zero, sender);
    remote.update(1, Action::Reset, sender);
    assert(sender.calls == 0);
    assert(std::strcmp(remote.status(), "") == 0);

    const uint32_t start = UINT32_MAX - 100;
    remote.update(start, Action::Power, sender);
    assert(std::strcmp(remote.status(), "Sent") == 0);
    remote.update(start + 999, Action::None, sender);
    assert(std::strcmp(remote.status(), "Sent") == 0);
    remote.update(start + 1000, Action::None, sender);
    assert(std::strcmp(remote.status(), "") == 0);
    assert(sender.calls == 1);

    remote.update(1100, Action::Mute, sender);
    sender.success = false;
    remote.update(1200, Action::Mute, sender);
    assert(std::strcmp(remote.status(), "Send failed") == 0);
    remote.update(2100, Action::None, sender);
    assert(std::strcmp(remote.status(), "Send failed") == 0);
    remote.update(2200, Action::None, sender);
    assert(std::strcmp(remote.status(), "") == 0);
    assert(sender.calls == 3);
}

struct Rig {
    Navigation nav;
    Remote remote{profile};
    FakeSender sender;
    uint32_t now = 0;

    void sample(Input input, uint32_t elapsed = 1) {
        now += elapsed;
        remote.update(now, nav.update(now, input), sender);
        if (nav.screen() != Screen::Remote) remote.reset();
    }
};

static Input tap(Rect rect) {
    return {false, false, true, rect.x + rect.w / 2, rect.y + rect.h / 2};
}

static void touchAndWake() {
    Rig rig;
    routes::open(rig.nav, 0, [&](Input input) { rig.sample(input); });
    assert(rig.nav.screen() == Screen::Remote && rig.nav.focus() == 3);
    rig.sample({}, 30000);
    assert(!rig.nav.awake());
    rig.sample(tap(layout::remote[0]));
    rig.sample({});
    assert(rig.nav.awake() && rig.sender.calls == 0);

    rig.sample(tap(layout::remote[0]));
    rig.sample(tap(layout::remote[1]));
    rig.sample({});
    assert(rig.sender.calls == 0);

    constexpr uint32_t expected[]{
        profile.power, profile.mute, profile.volumeDown, profile.volumeUp
    };
    for (int i = 0; i < 4; ++i) {
        const auto finger = tap(layout::remote[i]);
        rig.sample(finger);
        rig.sample(finger, 2000);
        assert(rig.sender.calls == i);
        rig.sample({});
        rig.sample({});
        assert(rig.sender.calls == i + 1 && rig.sender.last == expected[i]);
    }
    rig.sample(tap(layout::back));
    rig.sample({});
    assert(rig.nav.screen() == Screen::Category && rig.sender.calls == 4);
    assert(std::strcmp(rig.remote.status(), "") == 0);
}

static void switchProfiles() {
    Rig rig;
    rig.remote = Remote{profile, ac};
    routes::open(rig.nav, 0, [&](Input input) { rig.sample(input); }, true);
    rig.sample({true});
    rig.sample({});
    assert(rig.nav.focus() == 4);
    rig.sample({false, true});
    rig.sample({});
    assert(rig.remote.climate() && rig.remote.configured() && !rig.sender.calls);
    assert(!std::strcmp(rig.remote.model(), "Test AC"));
    rig.sample(tap(layout::title));
    rig.sample(tap(layout::remote[1]));
    rig.sample({});
    assert(rig.remote.climate() && !rig.sender.calls);
    const IrFrame frames[]{off, fan, cool22, cool24};
    for (int i = 0; i < 4; ++i) {
        rig.sender.expectedAc = frames[i];
        rig.sample(tap(layout::remote[i]));
        rig.sample(tap(layout::remote[i]), 1500);
        assert(rig.sender.calls == i);
        rig.sample({});
        assert(rig.sender.calls == i + 1 && !std::strcmp(rig.remote.status(), "Sent"));
    }
    rig.sample({}, 1000);
    assert(rig.remote.climate() && !*rig.remote.status());
    rig.sender.success = false;
    rig.remote.update(rig.now, Action::VolumeUp, rig.sender);
    assert(!std::strcmp(rig.remote.status(), "Send failed"));
    rig.sample(tap(layout::title));
    rig.sample({});
    assert(!rig.remote.climate() && !*rig.remote.status() && rig.sender.calls == 5);
}

static void keysWithoutTouch() {
    Rig rig;
    constexpr Input down{false, true, false, 0, 0, false};
    constexpr Input up{false, false, false, 0, 0, false};
    routes::open(rig.nav, 0, [&](Input input) {
        input.touchAvailable = false;
        rig.sample(input);
    }, true);
    assert(rig.nav.screen() == Screen::Remote && rig.sender.calls == 0);
    rig.sample(down);
    rig.sample(up, 699);
    assert(rig.sender.calls == 1 && rig.sender.last == profile.volumeUp);
    rig.sample(down);
    rig.sample(down, 700);
    assert(rig.nav.screen() == Screen::Launcher);
    rig.sample(up);
    assert(rig.nav.screen() == Screen::Launcher && rig.sender.calls == 1);
}

int main() {
    disabledProfiles();
    disabledClimate();
    switchProfiles();
    feedback();
    touchAndWake();
    keysWithoutTouch();
}
