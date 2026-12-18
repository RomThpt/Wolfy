#pragma once

#include "PairSerial.h"

namespace wolfy {

enum class PairRead { Missing, Present, Invalid };

class PairStore {
public:
    template<class Store>
    static bool remove(Store& chat, Store& mesh) {
        // Disable the route before touching either replay record.
        return mesh.erase("route") && mesh.erase("seen") && chat.erase("pair1");
    }

    template<class Store>
    static bool install(Store& chat, Store& mesh, const PairConfig& config) {
        ChatRecord previousChat;
        MeshProfile previousMesh;
        const auto pair = chat.read("pair1", &previousChat, sizeof previousChat);
        const auto route = mesh.read("route", previousMesh.bytes, sizeof previousMesh.bytes);
        const bool fresh = pair != PairRead::Invalid && route != PairRead::Invalid &&
                           (pair == PairRead::Missing || unused(previousChat.peer.key, config)) &&
                           (route == PairRead::Missing || unused(previousMesh.key(), config));
        previousChat.peer.clearKey();
        previousMesh.clear();
        if (!fresh || !remove(chat, mesh)) return false;

        const auto role = config.mesh.role();
        if (role == MeshRole::Relay) {
            uint8_t seen[24]{};
            std::memcpy(seen, config.mesh.bytes + 1, 8);
            return save(mesh, "seen", seen) && save(mesh, "route", config.mesh.bytes);
        }
        // An endpoint route stays locked until its new pair record exists.
        return (role != MeshRole::Endpoint || save(mesh, "route", config.mesh.bytes)) &&
               save(chat, "pair1", config.chat);
    }

private:
    static bool unused(const uint8_t* key, const PairConfig& config) {
        return (!config.chat.peer.valid() || std::memcmp(key, config.chat.peer.key, sizeof(ChatPeer::key))) &&
               (config.mesh.role() == MeshRole::Locked ||
                std::memcmp(key, config.mesh.key(), sizeof(ChatPeer::key)));
    }

    template<class Store, class T>
    static bool save(Store& store, const char* name, const T& value) {
        uint8_t check[sizeof value]{};
        const bool ok = store.write(name, &value, sizeof value) &&
                        store.read(name, check, sizeof check) == PairRead::Present &&
                        !std::memcmp(&value, check, sizeof value);
        for (volatile uint8_t& byte : check) byte = 0;
        return ok;
    }
};

} // namespace wolfy
