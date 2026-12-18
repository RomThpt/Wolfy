#pragma once

#include <iterator>
#include "DesktopLayout.h"
#include "NativeApps.h"
#include "Settings.h"

namespace wolfy::menu {

constexpr int firstNative = 8;
constexpr int count = firstNative + NativeApps::count;
constexpr int setup = -1;
template<class App>
constexpr int id = firstNative + NativeApps::indexOf<App>();

struct Group {
    const int* ids;
    int size;

    template<size_t N>
    constexpr Group(const int (&items)[N]) : ids(items), size(N) {}

    int find(int tool) const {
        for (int i = 0; i < size; ++i)
            if (ids[i] == tool) return i;
        return -1;
    }
};

// Only the menu order changes. Registration IDs stay in the settings record.
constexpr int messages[]{id<MeshtasticApp>, id<ChatApp>, id<MeshApp>};
constexpr int radio[]{6, 5, id<FskApp>, id<LoRaWanApp>};
constexpr int control[]{0, id<HomeApp>, id<MediaApp>, id<AirMouseApp>};
constexpr int tools[]{1, 4, id<SensorsApp>, id<ScopeApp>, id<MotionApp>, id<FocusApp>};
constexpr int play[]{id<MusicApp>, id<GamesApp>};
constexpr int settings[]{setup, 2, 3, 7, id<SystemApp>, id<LibraryApp>, id<UpdateApp>,
                         id<RadioSettingsApp>, id<PairApp>, id<WalkieApp>};
constexpr Group groups[]{messages, radio, control, tools, play, settings};
static_assert(std::size(groups) == std::size(ui::categories));

constexpr bool complete() {
    bool seen[count]{};
    for (auto group : groups) {
        for (int i = 0; i < group.size; ++i) {
            const int tool = group.ids[i];
            if (tool == setup) continue;
            if (tool < 0 || tool >= count || seen[tool]) return false;
            seen[tool] = true;
        }
    }
    for (bool present : seen) if (!present) return false;
    return true;
}
static_assert(complete(), "List each registered tool in one menu");

// Apply the saved permutation independently within each group. The first
// saved member takes the lowest registration ID's place in the menu, etc.
// This keeps identity order equal to the designed order even after adding
// a new category. Cross-category moves cannot change category membership.
class Order {
public:
    Order() { load(Settings{}); }

    void load(const Settings& prefs) {
        items_[id<WalkieApp>] = id<WalkieApp>; // Developer stays last.
        for (auto group : groups) {
            int rank = 0;
            for (int slot = 0; slot < count; ++slot) {
                const int tool = prefs.tool(slot);
                if (tool == id<WalkieApp> || group.find(tool) < 0) continue;
                while (rank == id<WalkieApp> || group.find(rank) < 0) ++rank;
                items_[rank++] = tool;
            }
        }
    }

    int at(Group group, int index) const {
        const int tool = group.ids[index];
        return tool == setup ? setup : items_[tool];
    }

    int find(Group group, int tool) const {
        for (int i = 0; i < group.size; ++i)
            if (at(group, i) == tool) return i;
        return -1;
    }

    int neighbor(int tool, int step) const {
        if (tool < 4 || tool == id<WalkieApp>) return -1;
        for (auto group : groups) {
            const int index = find(group, tool);
            if (index < 0 || index + step < 0 || index + step >= group.size) continue;
            const int other = at(group, index + step);
            if (other >= 4 && other != id<WalkieApp>) return other;
        }
        return -1;
    }

private:
    uint8_t items_[count]{};
};

} // namespace wolfy::menu
