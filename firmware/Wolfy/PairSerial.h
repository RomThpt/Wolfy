#pragma once

#include "ChatStore.h"
#include "Mesh.h"
#include "Theme.h"

namespace wolfy {

enum class PairRole : uint8_t { None, ChatA, ChatB, MeshA, MeshB, Relay };

struct PairConfig {
    ChatRecord chat;
    MeshProfile mesh;

    void clear() {
        chat.peer.clearKey();
        chat = {};
        mesh.clear();
    }
};

enum class PairState { Idle, Hello, Receiving, Review, Confirmed, Approved, Failed };

class PairSerial {
public:
    using Challenge = uint8_t[16];

    void start(const Challenge& challenge) {
        clear();
        std::memcpy(challenge_, challenge, sizeof challenge_);
        state_ = PairState::Hello;
    }

    template<class Port>
    PairState poll(Port& port) {
        switch (state_) {
        case PairState::Hello:
            if (!read(port, 4)) return state_;
            if (port.available() || std::memcmp(buffer_, "WP1\n", 4) ||
                !send(port, "WP1!") || port.write(challenge_, sizeof challenge_) != sizeof challenge_)
                return fail(port);
            used_ = 0;
            return state_ = PairState::Receiving;
        case PairState::Receiving:
            return receive(port);
        case PairState::Review:
            if (port.available()) return fail(port);
            break;
        case PairState::Confirmed:
            if (!read(port, prefix)) return state_;
            if (port.available() || std::memcmp(buffer_, "GO1\n", 4) ||
                std::memcmp(buffer_ + 4, challenge_, sizeof challenge_)) return fail(port);
            return state_ = PairState::Approved;
        default:
            break;
        }
        return state_;
    }

    template<class Port>
    bool confirm(Port& port) {
        if (state_ != PairState::Review) return false;
        if (port.available() || !send(port, "CONFIRM\n")) {
            fail(port);
            return false;
        }
        state_ = PairState::Confirmed;
        return true;
    }

    template<class Port>
    void finish(Port& port, bool success) {
        if (success) send(port, "OK\n");
        else send(port, "ERR\n");
        clear();
    }

    template<class Port>
    void cancel(Port& port) {
        if (state_ != PairState::Idle && state_ != PairState::Failed) send(port, "ERR\n");
        clear();
    }

    void clear() {
        config_.clear();
        scrub();
        std::memset(challenge_, 0, sizeof challenge_);
        role_ = PairRole::None;
        state_ = PairState::Idle;
    }

    bool approved() const { return state_ == PairState::Approved; }
    PairRole role() const { return role_; }
    const PairConfig& config() const { return config_; }

private:
    static constexpr size_t prefix = 4 + sizeof(Challenge), header = prefix + 1 + 8;
    static constexpr size_t keySize = sizeof(ChatPeer::key);

    template<class Port>
    PairState receive(Port& port) {
        if (!read(port, header)) return state_;
        if (std::memcmp(buffer_, "KEY1", 4) ||
            std::memcmp(buffer_ + 4, challenge_, sizeof challenge_)) return fail(port);
        const auto role = static_cast<PairRole>(buffer_[prefix]);
        if (role < PairRole::ChatA || role > PairRole::Relay) return fail(port);
        const bool endpoint = role != PairRole::Relay;
        const bool mesh = role >= PairRole::MeshA;
        const size_t meshKey = header + (endpoint ? keySize : 0);
        const size_t body = meshKey + (mesh ? keySize : 0);
        if (!read(port, body + 4)) return state_;
        if (port.available() || theme::detail::crc32(buffer_, body) != le32(buffer_ + body))
            return fail(port);

        const uint8_t* ids = buffer_ + prefix + 1;
        if (endpoint) {
            const bool second = role == PairRole::ChatB || role == PairRole::MeshB;
            config_.chat.peer.local = le32(ids + (second ? 4 : 0));
            config_.chat.peer.remote = le32(ids + (second ? 0 : 4));
            std::memcpy(config_.chat.peer.key, buffer_ + header, keySize);
            if (!config_.chat.peer.valid()) return fail(port);
        }
        if (mesh) {
            config_.mesh.bytes[0] = endpoint ? 1 : 2;
            std::memcpy(config_.mesh.bytes + 1, ids, 8);
            std::memcpy(config_.mesh.bytes + 9, buffer_ + meshKey, keySize);
            if (config_.mesh.role() == MeshRole::Locked ||
                (endpoint && !std::memcmp(config_.mesh.key(), config_.chat.peer.key, keySize)))
                return fail(port);
        }
        if (!send(port, "REVIEW\n")) return fail(port);
        scrub();
        role_ = role;
        return state_ = PairState::Review;
    }

    static uint32_t le32(const uint8_t* p) {
        return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    }

    template<class Port>
    bool read(Port& port, size_t count) {
        while (used_ < count && port.available()) {
            const int c = port.read();
            if (c < 0) break;
            buffer_[used_++] = c;
        }
        return used_ >= count;
    }

    template<class Port, size_t N>
    static bool send(Port& port, const char (&message)[N]) {
        return port.write(reinterpret_cast<const uint8_t*>(message), N - 1) == N - 1;
    }

    template<class Port>
    PairState fail(Port& port) {
        finish(port, false);
        return state_ = PairState::Failed;
    }

    void scrub() {
        for (volatile uint8_t& byte : buffer_) byte = 0;
        used_ = 0;
    }

    uint8_t buffer_[header + 2 * keySize + 4]{};
    size_t used_ = 0;
    Challenge challenge_{};
    PairConfig config_;
    PairState state_ = PairState::Idle;
    PairRole role_ = PairRole::None;
};

} // namespace wolfy
