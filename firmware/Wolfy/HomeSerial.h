#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace wolfy {

struct HomeReading {
    char profile = 0;
    char lamp = '-';
    char sensor[17]{};
    char key[9] = "00000000";
};

enum class HomeResult { Waiting, Received, Invalid };

// One outstanding request. Keep the sequence across cancellation so a
// delayed response can never be interpreted as a fresh reading.
class HomeSerial {
public:
    template<class Port>
    bool start(Port& port, int command, const HomeReading& last) {
        cancel();
        if (command < 0 || command > 2 || (command && last.lamp == '-')) return false;
        const char* verb = command == 0 ? "READ" : command == 1 ? "ON" : "OFF";
        std::snprintf(prefix_, sizeof prefix_, "WH1 %08lx ", static_cast<unsigned long>(++sequence_));
        char request[32];
        const int length = std::snprintf(request, sizeof request, "%s%s %s\n", prefix_, verb,
                                         command ? last.key : "00000000");
        waiting_ = port.print(request) == size_t(length);
        return waiting_;
    }

    template<class Port>
    HomeResult poll(Port& port, HomeReading& result) {
        if (!waiting_) return HomeResult::Invalid;
        while (port.available()) {
            const int c = port.read();
            if (c < 0) break;
            if (c == '\n') {
                waiting_ = false;
                if (!valid()) return HomeResult::Invalid;
                result = {};
                std::memcpy(result.key, line_ + 13, 8);
                result.profile = line_[22];
                result.lamp = line_[24];
                std::memcpy(result.sensor, line_ + 26, used_ - 26);
                return HomeResult::Received;
            }
            if (c < 32 || c > 126 || used_ == sizeof line_) {
                cancel();
                return HomeResult::Invalid;
            }
            line_[used_++] = char(c);
        }
        return HomeResult::Waiting;
    }

    void cancel() {
        used_ = 0;
        waiting_ = false;
    }

private:
    bool valid() const {
        if (used_ < 27 || std::memcmp(line_, prefix_, 13) || line_[21] != ' ' ||
            line_[23] != ' ' || line_[25] != ' ' || !std::strchr("HZT", line_[22]) ||
            !std::strchr("01-", line_[24])) return false;
        for (int i = 13; i < 21; ++i)
            if (!std::strchr("0123456789abcdef", line_[i])) return false;
        return (line_[24] == '-') == (std::memcmp(line_ + 13, "00000000", 8) == 0);
    }

    uint32_t sequence_ = 0;
    char prefix_[14]{}, line_[42]{};
    size_t used_ = 0;
    bool waiting_ = false;
};

} // namespace wolfy
