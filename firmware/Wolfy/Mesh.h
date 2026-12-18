#pragma once

#include "Chat.h"

namespace wolfy {

// Independent of direct Chat. Relays must have their own explicit approval.
#if defined(WOLFY_MESH_EU868_VERIFIED) && WOLFY_MESH_EU868_VERIFIED == 1
inline constexpr ChatPolicy meshPolicy{ChatRegion::EU868, true, true};
#else
inline constexpr ChatPolicy meshPolicy{};
#endif
enum class MeshRole { Locked, Endpoint, Relay, Demo };
enum class MeshResult { Idle, Received, Forwarded, TxFailed, Error };

struct MeshProfile {
    // Role (1 = endpoint, 2 = relay), two ordered IDs, separate group key.
    uint8_t bytes[41]{};
    const uint8_t* key() const { return bytes + 9; }
    MeshRole role() const {
        if (bytes[0] != 1 && bytes[0] != 2) return MeshRole::Locked;
        if (!id(0) || !id(1) || id(0) == id(1)) return MeshRole::Locked;
        bool blank = true, erased = true;
        for (int i = 0; i < 32; ++i) {
            if (key()[i] != 0) blank = false;
            if (key()[i] != 255) erased = false;
        }
        if (blank || erased) return MeshRole::Locked;
        return bytes[0] == 1 ? MeshRole::Endpoint : MeshRole::Relay;
    }
    int direction(uint32_t from, uint32_t to) const {
        if (from == id(0) && to == id(1)) return 0;
        if (from == id(1) && to == id(0)) return 1;
        return -1;
    }
    void clear() {
        for (volatile uint8_t& b : bytes) b = 0;
    }

private:
    uint32_t id(int i) const {
        const auto* p = bytes + 1 + 4 * i;
        return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
    }
};

// The outer MAC covers the mutable forwarding budget and opaque Chat packet.
// Relays never need the two endpoints' AES key.
struct MeshFrame {
    static constexpr uint8_t maxHops = 2;
    static constexpr size_t authenticated = 2 + sizeof(ChatPacket::bytes);
    uint8_t bytes[authenticated + 16]{};
    uint8_t hops() const { return bytes[1]; }

    template<class Auth>
    bool wrap(const ChatPacket& packet, uint8_t budget, Auth& auth) {
        if (!packet.validHeader() || budget > maxHops) return false;
        bytes[0] = 1;
        bytes[1] = budget;
        std::memcpy(bytes + 2, packet.bytes, sizeof packet.bytes);
        return auth.sign(bytes, authenticated, bytes + authenticated);
    }

    template<class Auth>
    bool unwrap(ChatPacket& packet, Auth& auth) const {
        if (bytes[0] != 1 || hops() > maxHops ||
            !auth.verify(bytes, authenticated, bytes + authenticated)) return false;
        std::memcpy(packet.bytes, bytes + 2, sizeof packet.bytes);
        return packet.validHeader();
    }
};
static_assert(sizeof(MeshFrame::bytes) == 82);

class MeshRelay {
public:
    template<class Store>
    bool load(Store& store, const MeshProfile& profile) {
        return profile.role() == MeshRole::Relay && read(store, saved_) &&
               !std::memcmp(saved_, profile.bytes + 1, 8);
    }

    // Call only during an explicitly started relay session. A failure to
    // persist the new watermark prevents forwarding, even after a reboot.
    template<class Auth, class Store>
    MeshResult forward(MeshFrame& frame, const MeshProfile& profile, Auth& auth, Store& store) {
        ChatPacket packet;
        if (!frame.hops() || !frame.unwrap(packet, auth)) return MeshResult::Idle;
        const int direction = profile.direction(packet.source(), packet.destination());
        if (profile.role() != MeshRole::Relay || direction < 0 ||
            std::memcmp(saved_, profile.bytes + 1, 8)) return MeshResult::Idle;
        auto* mark = saved_ + 8 + 8 * direction;
        uint64_t previous = 0;
        for (int i = 7; i >= 0; --i) previous = (previous << 8) | mark[i];
        if (packet.counter() <= previous) return MeshResult::Idle;

        uint8_t check[sizeof saved_];
        if (!read(store, check) || std::memcmp(check, saved_, sizeof check))
            return MeshResult::Error;
        for (int i = 0; i < 8; ++i) mark[i] = uint8_t(packet.counter() >> (8 * i));
        if (store.putBytes("seen", saved_, sizeof saved_) != sizeof saved_ ||
            !read(store, check) || std::memcmp(check, saved_, sizeof check) ||
            !frame.wrap(packet, frame.hops() - 1, auth)) return MeshResult::Error;
        return MeshResult::Forwarded;
    }

private:
    uint8_t saved_[24]{};
    template<class Store>
    static bool read(Store& store, uint8_t* data) {
        return store.getBytesLength("seen") == sizeof saved_ &&
               store.getBytes("seen", data, sizeof saved_) == sizeof saved_;
    }
};

} // namespace wolfy
