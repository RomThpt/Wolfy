#pragma once

#include "Chat.h"

namespace wolfy {

// A pair and both watermarks are one NVS blob. Missing state is never
// initialized automatically. Provision a new pair key after any state loss.
struct ChatRecord {
    ChatPeer peer;
    uint64_t sent = 0, received = 0;
};
static_assert(sizeof(ChatRecord) == 56);

template<class Preferences>
class ChatStore {
public:
    bool load() {
        clear();
        Preferences prefs;
        if (!prefs.begin("wolfy-chat", true)) return false;
        const bool ok = read(prefs, current_) && current_.peer.valid();
        prefs.end();
        if (!ok) clear();
        return ok;
    }

    bool next(uint64_t& counter) {
        if (current_.sent == UINT64_MAX) return false;
        ChatRecord candidate = current_;
        ++candidate.sent;
        const bool ok = save(candidate);
        candidate.peer.clearKey();
        if (!ok) return false;
        counter = current_.sent;
        return true;
    }

    bool accept(uint64_t counter) {
        if (counter <= current_.received) return false;
        ChatRecord candidate = current_;
        candidate.received = counter;
        const bool ok = save(candidate);
        candidate.peer.clearKey();
        return ok;
    }

    const ChatPeer& peer() const { return current_.peer; }
    bool failed() const { return failed_; }
    void clear() {
        current_.peer.clearKey();
        current_ = {};
        failed_ = false;
    }

private:
    static bool read(Preferences& prefs, ChatRecord& value) {
        return prefs.getBytes("pair1", &value, sizeof value) == sizeof value;
    }

    bool save(const ChatRecord& candidate) {
        if (failed_ || !current_.peer.valid()) return false;
        Preferences prefs;
        failed_ = true;
        if (!prefs.begin("wolfy-chat", false)) return false;
        ChatRecord stored;
        const bool ok = read(prefs, stored) && !std::memcmp(&current_, &stored, sizeof stored) &&
                        prefs.putBytes("pair1", &candidate, sizeof candidate) == sizeof candidate &&
                        read(prefs, stored) && !std::memcmp(&candidate, &stored, sizeof stored);
        prefs.end();
        stored.peer.clearKey();
        if (ok) current_ = candidate;
        failed_ = !ok;
        return ok;
    }

    ChatRecord current_;
    bool failed_ = false;
};

} // namespace wolfy
