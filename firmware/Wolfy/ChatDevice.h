#pragma once

#include <Preferences.h>
#include <utility>
#include <bootloader_random.h>
#include <esp_random.h>
#include "ChatCrypto.h"
#include "ChatRadio.h"
#include "ChatStore.h"

namespace wolfy {

class ChatDevice {
public:
    bool transmitEnabled() const { return radioSettings.permits(); }

    const char* start(bool demo) {
        demo_ = demo;
        if (demo) {
            // RF remains off. The local pair never uses a provisioned key.
            demoPeer_.local = 1;
            demoPeer_.remote = 2;
            bootloader_random_enable();
            esp_fill_random(demoPeer_.key, sizeof demoPeer_.key);
            bootloader_random_disable();
            return demoPeer_.valid() ? nullptr : "Demo unavailable";
        }
        const auto settings = radioSettings.state();
        if (!settings.config.france || !settings.antenna || !settings.available) return "Check Radio Settings";
        if (!store_.load()) return "Pair unavailable";
        return radio_.start() ? nullptr : "Radio unavailable";
    }

    bool stop() {
        store_.clear();
        demoPeer_.clearKey();
        demoPeer_ = {};
        counters_[0] = counters_[1] = {};
        demo_ = false;
        return radio_.stop();
    }

    ChatRead receive(ChatText& inbox) {
        if (demo_) return ChatRead::Idle;
        ChatPacket packet;
        const auto result = radio_.read(packet.bytes);
        if (result != ChatRead::Received) return result;
        ChatCodec codec(store_.peer(), aes_, store_);
        if (codec.open(packet, inbox)) return ChatRead::Received;
        return store_.failed() ? ChatRead::Error : ChatRead::Idle;
    }

    bool send(const char* text, bool antenna) {
        if (demo_ || !antenna || !transmitEnabled()) return false;
        ChatPacket packet;
        ChatCodec codec(store_.peer(), aes_, store_);
        return codec.seal(packet, text) && radio_.send(packet.bytes, antenna);
    }

    bool local(bool side, const char* text, ChatText& recipient) {
        if (!demo_) return false;
        ChatPeer peer = demoPeer_;
        if (side) std::swap(peer.local, peer.remote);
        ChatPacket packet;
        ChatCodec sender(peer, aes_, counters_[side]);
        const bool sealed = sender.seal(packet, text);
        std::swap(peer.local, peer.remote);
        ChatCodec receiver(peer, aes_, counters_[!side]);
        const bool opened = sealed && receiver.open(packet, recipient);
        peer.clearKey();
        return opened;
    }

private:
    struct DemoCounter {
        uint64_t tx = 0, rx = 0;
        bool next(uint64_t& n) {
            if (tx == UINT64_MAX) return false;
            n = ++tx;
            return true;
        }
        bool accept(uint64_t n) {
            if (n <= rx) return false;
            rx = n;
            return true;
        }
    } counters_[2];
    bool demo_ = false;
    ChatPeer demoPeer_;
    ChatStore<Preferences> store_;
    ChatAes aes_;
    ChatRadio<> radio_;
};

} // namespace wolfy
