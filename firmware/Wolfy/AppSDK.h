#pragma once

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include "Layout.h"

namespace wolfy {

// Controls are in KEY1 order. A read-only app needs only its title.
struct AppDescriptor {
    const char* title;
    const Rect* controls = nullptr;
    int count = 0;

    constexpr AppDescriptor(const char* name) : title(name) {}

    template<size_t N>
    constexpr AppDescriptor(const char* name, const Rect (&buttons)[N])
        : title(name), controls(buttons), count(N) {}

    constexpr bool valid() const {
        int length = 0;
        for (; title[length]; ++length) {
            if (title[length] < 32 || title[length] > 126) return false;
        }
        if (!length || length > 14) return false;
        for (int i = 0; i < count; ++i) {
            const Rect a = controls[i];
            if (a.x < 0 || a.y < layout::header.h || a.w <= 0 || a.h <= 0 ||
                a.x + a.w > 240 || a.y + a.h > 135) return false;
            for (int j = 0; j < i; ++j) {
                const Rect b = controls[j];
                if (a.x < b.x + b.w && b.x < a.x + a.w &&
                    a.y < b.y + b.h && b.y < a.y + a.h) return false;
            }
        }
        return true;
    }
};

// Compile-time registration keeps the host canvas, sprite and LCD paths identical.
template<class... Apps>
class NativeRegistry {
    static_assert((Apps::descriptor.valid() && ...), "Check app name and hit targets");

public:
    static constexpr int count = sizeof...(Apps);
    static constexpr AppDescriptor descriptors[]{Apps::descriptor...};

    template<class App>
    static constexpr int indexOf() {
        constexpr bool matches[]{std::is_same_v<App, Apps>...};
        for (int i = 0; i < count; ++i)
            if (matches[i]) return i;
        return -1;
    }

    template<class App>
    App& get() { return std::get<App>(apps_); }

    template<class App>
    const App& get() const { return std::get<App>(apps_); }

    template<class Devices>
    bool update(int index, uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        const bool changed = active_ != index;
        if (changed) {
            if (active_ >= 0)
                visit(apps_, active_, [&](auto& app) { app.leave(devices); });
            active_ = index;
        }
        bool redraw = false;
        if (active_ >= 0) {
            visit(apps_, active_, [&](auto& app) {
                redraw = app.update(now, changed ? -1 : pressed, devices, radioStatus);
            });
        }
        return changed || redraw;
    }

    template<class Canvas>
    void render(int index, Canvas& canvas, int focus) const {
        visit(apps_, index, [&](const auto& app) { app.render(canvas, focus); });
    }

private:
    template<class Tuple, class Callback>
    static void visit(Tuple& apps, int index, Callback callback) {
        std::apply([&](auto&... app) {
            ((index-- == 0 ? callback(app) : void()), ...);
        }, apps);
    }

    int active_ = -1;
    std::tuple<Apps...> apps_;
};

} // namespace wolfy
