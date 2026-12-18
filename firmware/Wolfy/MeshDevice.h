#pragma once

#include <Preferences.h>
#include <bootloader_random.h>
#include <esp_random.h>
#include <utility>
#include "ChatCrypto.h"
#include "ChatRadio.h"
#include "ChatStore.h"
#include "MeshCrypto.h"

namespace wolfy {

class MeshDevice {
public:
    static bool demo(const char* message, ChatText& recipient) {
        struct DemoCounter {
            // Each demonstration uses a new pair key and processes one packet.
            bool next(uint64_t& value) const { value = 1; return true; }
            bool accept(uint64_t value) const { return value == 1; }
        } senderCounter, receiverCounter;
        struct DemoStore {
            uint8_t bytes[24]{1, 0, 0, 0, 2};
            size_t getBytesLength(const char*) const { return sizeof bytes; }
            size_t getBytes(const char*, void* data, size_t count) const {
                std::memcpy(data, bytes, count);
                return count;
            }
            size_t putBytes(const char*, const void* data, size_t count) {
                std::memcpy(bytes, data, count);
                return count;
            }
        } seen;

        ChatPeer peer{1, 2};
        MeshProfile profile{{2, 1, 0, 0, 0, 2}};
        bootloader_random_enable();
        esp_fill_random(peer.key, sizeof peer.key);
        esp_fill_random(profile.bytes + 9, sizeof peer.key);
        bootloader_random_disable();

        ChatAes cipher;
        ChatCodec sender(peer, cipher, senderCounter);
        MeshAuth auth(profile);
        ChatPacket packet;
        MeshFrame frame;
        MeshRelay relay;
        const bool forwarded = relay.load(seen, profile) && sender.seal(packet, message) &&
                               frame.wrap(packet, 1, auth) &&
                               relay.forward(frame, profile, auth, seen) == MeshResult::Forwarded;
        std::swap(peer.local, peer.remote);
        ChatCodec receiver(peer, cipher, receiverCounter);
        const bool delivered = forwarded && frame.unwrap(packet, auth) && receiver.open(packet, recipient);
        peer.clearKey();
        profile.clear();
        return delivered;
    }

    MeshRole arm() {
        if (!meshPolicy.permits(true) || !load()) {
            clear();
            return MeshRole::Locked;
        }
        return profile_.role();
    }

    bool start() {
        active_ = meshPolicy.permits(true) && profile_.role() != MeshRole::Locked && radio_.start();
        return active_;
    }

    MeshResult receive(ChatText& text) {
        if (!active_) return MeshResult::Error;
        MeshFrame frame;
        const auto result = radio_.read(frame.bytes);
        if (result == ChatRead::Idle) return MeshResult::Idle;
        if (result != ChatRead::Received) return MeshResult::Error;
        MeshAuth auth(profile_);
        if (profile_.role() == MeshRole::Relay) {
            Preferences store;
            if (!store.begin("wolfy-mesh", false)) return MeshResult::Error;
            const auto outcome = relay_.forward(frame, profile_, auth, store);
            if (outcome != MeshResult::Forwarded) return outcome;
            return radio_.send(frame.bytes, true)
                       ? MeshResult::Forwarded : MeshResult::TxFailed;
        }

        ChatPacket packet;
        ChatCodec codec(store_.peer(), cipher_, store_);
        if (frame.unwrap(packet, auth) && codec.open(packet, text)) return MeshResult::Received;
        return store_.failed() ? MeshResult::Error : MeshResult::Idle;
    }

    bool send(const char* text) {
        if (!active_ || profile_.role() != MeshRole::Endpoint) return false;
        ChatCodec codec(store_.peer(), cipher_, store_);
        ChatPacket packet;
        MeshFrame frame;
        MeshAuth auth(profile_);
        return codec.seal(packet, text) && frame.wrap(packet, MeshFrame::maxHops, auth) &&
               radio_.send(frame.bytes, true);
    }

    bool stop() {
        clear();
        return radio_.stop();
    }

private:
    bool load() {
        Preferences store;
        if (!store.begin("wolfy-mesh", true) ||
            store.getBytesLength("route") != sizeof profile_.bytes ||
            store.getBytes("route", profile_.bytes, sizeof profile_.bytes) != sizeof profile_.bytes)
            return false;

        if (profile_.role() == MeshRole::Relay) return relay_.load(store, profile_);
        if (profile_.role() != MeshRole::Endpoint || !store_.load()) return false;
        const auto& peer = store_.peer();
        return profile_.direction(peer.local, peer.remote) >= 0 &&
               mbedtls_ct_memcmp(profile_.key(), peer.key, sizeof peer.key) != 0;
    }

    void clear() {
        active_ = false;
        profile_.clear();
        store_.clear();
        relay_ = {};
    }

    MeshProfile profile_;
    MeshRelay relay_;
    ChatStore<Preferences> store_;
    ChatAes cipher_;
    ChatRadio<sizeof(MeshFrame::bytes)> radio_{meshPolicy};
    bool active_ = false;
};

} // namespace wolfy
