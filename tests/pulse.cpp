#include "Pulse.h"

#include <cassert>
#include <climits>

using namespace wolfy;

static void peaks() {
    Pulse pulse;
    uint32_t t = UINT32_MAX - 1100;
    auto push = [&](int value) {
        pulse.push(t, value);
        t += 250;
    };
    for (int i = 0; i < 4; ++i) push(-88);
    assert(!pulse.peakCount() && !pulse.alert());
    push(-78);
    assert(pulse.alert() && pulse.sample(0).peak && pulse.peak(0) == -78);
    push(-66);
    assert(pulse.alert() && pulse.peak(0) == -66 && pulse.peakCount() == 1);
    push(-66);
    assert(pulse.alert() && !pulse.sample(0).peak);
    push(-66);
    assert(!pulse.alert());
    for (int i = 0; i < 75; ++i) push(-66);
    assert(pulse.peakCount() == 1);
    for (int high = -70; high <= -67; ++high) {
        for (int i = 0; i < 4; ++i) push(-88);
        push(-79); // Below threshold.
        assert(!pulse.sample(0).peak);
        push(high);
        assert(pulse.sample(0).peak && pulse.peak(0) == high);
    }
    assert(pulse.peakCount() == 3 && pulse.peak(1) == -68 && pulse.peak(2) == -69);
}

static void statistics() {
    Pulse pulse;
    const auto& stats = pulse.stats();
    assert(!stats.count && !stats.mean());
    pulse.push(0, -89);
    pulse.push(250, -88);
    assert(stats.mean() == -89 && stats.minimum == -89 && stats.maximum == -88);
    pulse.push(500, -88);
    assert(stats.mean() == -88);
    for (int i = 3; i < 240; ++i) pulse.push(i * 250, -128);
    assert(pulse.count() == 50 && stats.count == 240);
    assert(stats.mean() == -128 && stats.minimum == -128 && stats.maximum == -88);
}

static void rolling() {
    Pulse pulse;
    for (int i = 0; i < 1000; ++i) {
        pulse.push(i * 250, -(i % 129));
        assert(pulse.count() == (i < 50 ? i + 1 : 50));
        for (int age = 0; age < pulse.count(); ++age)
            assert(pulse.sample(age).dbm == -((i - age) % 129));
    }
}

static void timing(int dbm, int hz, uint32_t period) {
    Pulse pulse;
    const uint32_t start = UINT32_MAX - 15;
    assert(!pulse.toneHz(start));
    pulse.push(start, dbm);
    assert(pulse.toneHz(start) == hz && pulse.toneHz(start + 34) == hz);
    assert(!pulse.toneHz(start + 35) && !pulse.toneHz(start + period - 1));
    assert(pulse.toneHz(start + period) == hz);
    assert(pulse.toneHz(start + 8 * period + 10) == hz);
    assert(!pulse.toneHz(start + 8 * period + 45));
}

int main() {
    peaks();
    statistics();
    rolling();
    timing(INT_MIN, 800, 1000);
    timing(-88, 1600, 680);
    timing(-72, 2000, 520);
    timing(INT_MAX, 2800, 200);
}
