#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef WOLFY_VERSION
#define WOLFY_VERSION 1
#endif

namespace wolfy::firmware {

static_assert(WOLFY_VERSION > 0 && WOLFY_VERSION <= UINT32_MAX);
constexpr uint32_t version = WOLFY_VERSION;
#define WOLFY_STRINGIFY_INNER(n) #n
#define WOLFY_STRINGIFY(n) WOLFY_STRINGIFY_INNER(n)
// Referenced by the Update screen and located by the offline signer.
inline constexpr char build[] = "Wolfy:Nesso-N1:build=" WOLFY_STRINGIFY(WOLFY_VERSION);
#undef WOLFY_STRINGIFY
#undef WOLFY_STRINGIFY_INNER

constexpr uint32_t slotSize = 0x300000;
constexpr size_t blockSize = 256; // The default hardware CDC receive queue.

inline uint32_t little(const uint8_t* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
}

struct Header {
    uint8_t bytes[128]{};

    uint32_t offset() const { return little(bytes + 20); }
    uint32_t release() const { return little(bytes + 24); }
    uint32_t length() const { return little(bytes + 28); }
    const uint8_t* digest() const { return bytes + 32; }

    bool valid() const {
        constexpr char target[] = "WUP1:ArduinoNessoN1";
        static_assert(sizeof target == 20);
        return !std::memcmp(bytes, target, sizeof target) && release() > version &&
               length() >= 320 && length() <= slotSize && offset() < length();
    }

    bool matchesBuild(const uint8_t* image) const {
        char marker[40];
        const size_t size = std::snprintf(marker, sizeof marker,
                                          "Wolfy:Nesso-N1:build=%lu", (unsigned long)release()) + 1;
        return size <= length() - offset() && !std::memcmp(image + offset(), marker, size);
    }
};

inline bool application(const uint8_t* p) {
    return p[0] == 0xe9 && p[1] > 0 && p[1] <= 16 && p[12] == 13 && !p[13] &&
           p[23] == 1 && little(p + 32) == 0xabcd5432;
}

enum class State { Idle, Receiving, Verified, Installed, Failed, Timeout, Cancelled };

class Receiver {
public:
    State state() const { return state_; }
    uint32_t release() const { return header_.release(); }
    int percent() const { return received_ ? int(100 * received_ / header_.length()) : 0; }

    template<class Port, class Flash>
    State poll(uint32_t now, Port& port, Flash& flash) {
        if (state_ != State::Receiving) return state_;
        if (started_ && now - last_ >= 5000) return stop(flash, State::Timeout);
        while (port.available()) {
            const int c = port.read();
            if (c < 0) break;
            started_ = true;
            last_ = now;
            if (used_ < sizeof header_.bytes) {
                header_.bytes[used_++] = c;
                if (used_ < sizeof header_.bytes) continue;
                if (!header_.valid() || !flash.authenticate(header_) ||
                    port.print("READY\n") != 6) return reject(port, flash);
                break;
            }
            block_[buffered_++] = c;
            const bool final = received_ + buffered_ == header_.length();
            if (!final && buffered_ < sizeof block_) continue;
            if (!received_ && (!application(block_) || !flash.begin())) return reject(port, flash);
            if (!flash.append(block_, buffered_)) return reject(port, flash);
            received_ += buffered_;
            buffered_ = 0;
            if (final) {
                if (port.available() || !flash.verify(header_)) return reject(port, flash);
                state_ = State::Verified;
                port.print("CHECKED\n");
            } else if (port.print("NEXT\n") != 5) {
                return reject(port, flash);
            }
            break;
        }
        return state_;
    }

    void start() {
        *this = Receiver{};
        state_ = State::Receiving;
    }

    template<class Flash>
    State install(Flash& flash) {
        if (state_ == State::Verified)
            return stop(flash, flash.select() ? State::Installed : State::Failed);
        return state_;
    }

    template<class Flash>
    State stop(Flash& flash, State reason) {
        flash.abort();
        return state_ = reason;
    }

private:
    template<class Port, class Flash>
    State reject(Port& port, Flash& flash) {
        port.print("ERR\n");
        return stop(flash, State::Failed);
    }

    State state_ = State::Idle;
    bool started_ = false;
    uint32_t last_ = 0, received_ = 0;
    Header header_;
    uint8_t block_[blockSize]{};
    size_t used_ = 0, buffered_ = 0;
};

} // namespace wolfy::firmware
