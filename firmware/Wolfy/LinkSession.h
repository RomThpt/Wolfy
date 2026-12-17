#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wolfy {

// The HTTP task may queue one Find. Only the foreground poll consumes it.
class LinkSession {
    enum class State { Closed, Idle, Pending };

public:
    void start(const uint8_t (&random)[16]) {
        constexpr char hex[] = "0123456789abcdef";
        for (size_t i = 0; i < sizeof random; ++i) {
            token_[2 * i] = hex[random[i] >> 4];
            token_[2 * i + 1] = hex[random[i] & 15];
        }
        sent_ = false;
        state_ = State::Idle;
    }

    static bool local(const char* host) {
        return !std::strcmp(host, "192.168.4.1") || !std::strcmp(host, "192.168.4.1:80");
    }
    const char* token() const { return token_; }
    bool active() const { return state_ != State::Closed; }
    bool accepts(const char* value) const { return active() && !std::strcmp(value, token_); }

    // Called on the single HTTP server task.
    bool queue(uint32_t now) {
        if (sent_ && now - last_ < 2000) return false;
        auto idle = State::Idle;
        if (!state_.compare_exchange_strong(idle, State::Pending)) return false;
        last_ = now;
        sent_ = true;
        return true;
    }

    bool take() {
        auto pending = State::Pending;
        return state_.compare_exchange_strong(pending, State::Idle);
    }
    void close() { state_ = State::Closed; }
    // Only erase after the HTTP task has stopped reading the token.
    void erase() { std::memset(token_, 0, sizeof token_); }

private:
    std::atomic<State> state_{State::Closed};
    char token_[33]{};
    uint32_t last_ = 0;
    bool sent_ = false;
};

} // namespace wolfy
