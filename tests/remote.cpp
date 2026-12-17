#include <cassert>
#include <cstring>
#include "Remote.h"

using namespace wolfy;

// Synthetic values for the fake transmitter only.
constexpr RemoteProfile profile{"Test TV", "TEST", 100, 1, 2, 3, 4, true};

struct FakeSender {
    bool success = true;
    int calls = 0;
    uint32_t last = 0;

    bool send(const char* protocol, uint32_t address, uint32_t command) {
        assert(std::strcmp(protocol, profile.protocol) == 0);
        assert(address == profile.address);
        ++calls;
        last = command;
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
    RemoteProfile invalid = profile;
    invalid.verified = false;
    checkDisabled(Remote{invalid});
    invalid = profile;
    invalid.model = "";
    checkDisabled(Remote{invalid});
    invalid = profile;
    invalid.protocol = nullptr;
    checkDisabled(Remote{invalid});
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
    rig.sample(tap(layout::tools[0]));
    rig.sample({});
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
    assert(rig.nav.screen() == Screen::Launcher && rig.sender.calls == 4);
    assert(std::strcmp(rig.remote.status(), "") == 0);
}

static void keysWithoutTouch() {
    Rig rig;
    constexpr Input down{false, true, false, 0, 0, false};
    constexpr Input up{false, false, false, 0, 0, false};
    rig.sample(down);
    rig.sample(up);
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
    feedback();
    touchAndWake();
    keysWithoutTouch();
}
