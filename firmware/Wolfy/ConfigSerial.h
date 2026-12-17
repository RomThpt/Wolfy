#pragma once

#include <cstring>
#include "Settings.h"
#include "Theme.h"

namespace wolfy {

enum class ConfigState { Waiting, Review, Exported, Failed };

// A request is either GET1 LF or PUT1 LF followed by one WFS1 file.
// Receiving a valid file never changes the live settings by itself.
class ConfigSerial {
    static constexpr size_t length = 4 + sizeof(Settings) + 4;

public:
    template<class Port, class Nav>
    ConfigState poll(Port& port, const Nav& nav) {
        while (port.available() && used_ < sizeof request_) {
            const int c = port.read();
            if (c < 0) break;
            request_[used_++] = c;
            if (used_ == 5) {
                if (!std::memcmp(request_, "GET1\n", 5)) {
                    if (port.available() || !nav.settings().valid(Nav::toolCount)) return reject(port);
                    encode(nav.settings());
                    return port.write(file(), length) == length ? ConfigState::Exported : ConfigState::Failed;
                }
                if (std::memcmp(request_, "PUT1\n", 5)) return reject(port);
            }
        }
        if (used_ < sizeof request_) return ConfigState::Waiting;
        if (port.available() || std::memcmp(file(), "WFS1", 4)) return reject(port);
        const auto crc = theme::detail::crc32(file(), length - 4);
        for (int i = 0; i < 4; ++i)
            if (file()[length - 4 + i] != uint8_t(crc >> (8 * i))) return reject(port);
        std::memcpy(&candidate_, file() + 4, sizeof candidate_);
        if (!candidate_.valid(Nav::toolCount) || port.print("REVIEW\n") != 7) return reject(port);
        pending_ = true;
        return ConfigState::Review;
    }

    template<class Nav>
    bool apply(Nav& nav) {
        if (!pending_) return false;
        pending_ = false;
        return nav.applySettings(candidate_);
    }

private:
    uint8_t* file() { return request_ + 5; }

    void encode(const Settings& settings) {
        std::memcpy(file(), "WFS1", 4);
        std::memcpy(file() + 4, &settings, sizeof settings);
        const auto crc = theme::detail::crc32(file(), length - 4);
        for (int i = 0; i < 4; ++i) file()[length - 4 + i] = uint8_t(crc >> (8 * i));
    }

    template<class Port>
    ConfigState reject(Port& port) {
        port.print("ERR\n");
        return ConfigState::Failed;
    }

    uint8_t request_[5 + length]{};
    size_t used_ = 0;
    bool pending_ = false;
    Settings candidate_{};
};

} // namespace wolfy
