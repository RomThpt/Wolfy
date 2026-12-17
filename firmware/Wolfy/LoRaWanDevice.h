#pragma once

#include <atomic>
#include <Preferences.h>
#include "LoRaWan.h"
#include "PacketRadio.h"

namespace wolfy {

// RadioLib increments DevNonce *after* transmitting. Restore the already
// reserved value before joining so a lost power cycle cannot reuse it.
class WanNode : public LoRaWANNode {
public:
    using LoRaWANNode::LoRaWANNode;

    bool configure(const WanProfile& profile, const WanCounters& counters) {
        if (beginOTAA(profile.joinEui(), profile.devEui(), nullptr, profile.key()) !=
            RADIOLIB_ERR_NONE) return false;
        devNonce = counters.next();
        joinNonce = counters.lastJoin();
        setDutyCycle(true);
        return true;
    }

    void forget() {
        clearSession();
        clearNonces();
        joinEUI = devEUI = 0;
        erase(appKey);
        erase(nwkKey);
        erase(appSKey);
        erase(fNwkSIntKey);
        erase(sNwkSIntKey);
        erase(nwkSEncKey);
        erase(jSIntKey);
    }

private:
    template<size_t N>
    static void erase(uint8_t (&key)[N]) {
        for (volatile uint8_t& b : key) b = 0;
    }
};

class LoRaWanDevice {
public:
    bool enabled() const {
#if defined(WOLFY_LORAWAN_EU868_VERIFIED) && WOLFY_LORAWAN_EU868_VERIFIED == 1 && !RADIOLIB_DEBUG
        Preferences store;
        WanProfile profile;
        WanCounters counters;
        return store.begin("wolfy-wan", true) && load(store, profile, counters);
#else
        return false;
#endif
    }

    bool join() {
        if (!enabled() || busy_ || prepared_) return false;
        Preferences store;
        WanProfile profile;
        if (!store.begin("wolfy-wan", false) || !load(store, profile, counters_) ||
            !node_.configure(profile, counters_)) return false;

        // Only the main loop touches the expander. A partial start still
        // belongs to this session until reset succeeds.
        prepared_ = true;
        if (!link_.prepare() || !counters_.reserve(store)) return false;
        return launch(true);
    }

    bool ready() {
        return !busy_ && prepared_ && result_ == WanResult::Joined &&
               node_.isActivated() && !node_.timeUntilUplink();
    }

    bool send(WanPayload payload) {
        if (!ready()) return false;
        payload_ = payload;
        return launch(false);
    }

    WanResult poll() const { return busy_ ? WanResult::Pending : result_; }

    bool stop() {
        cancelled_ = true;
        if (busy_) return false;
        if (prepared_) link_.radio.clearPacketReceivedAction();
        node_.forget();
        result_ = WanResult::Failed;
        if (!link_.stop()) return false;
        prepared_ = false;
        return true;
    }

private:
    static bool load(Preferences& store, WanProfile& profile, WanCounters& counters) {
        return store.getBytesLength("profile") == sizeof profile.bytes &&
               store.getBytes("profile", profile.bytes, sizeof profile.bytes) == sizeof profile.bytes &&
               counters.load(store, profile);
    }

    bool launch(bool join) {
        joining_ = join;
        cancelled_ = false;
        busy_ = true;
        if (xTaskCreate(run, "wan", 8192, this, 1, nullptr) == pdPASS) return true;
        busy_ = false;
        return false;
    }

    // The blocking receive windows run outside the UI task. Do not remove
    // power, reuse SPI for another radio or erase keys while the worker runs.
    static void run(void* context) {
        auto& self = *static_cast<LoRaWanDevice*>(context);
        self.result_ = self.joining_ ? self.activate() : self.uplink();
        self.busy_ = false;
        vTaskDelete(nullptr);
    }

    WanResult activate() {
        ConfigLoRa_t config;
        config.frequency = 868.1f;
        config.power = 10;
        if (cancelled_ || link_.radio.begin(config) != RADIOLIB_ERR_NONE || !link_.ready() ||
            node_.setDatarate(5) != RADIOLIB_ERR_NONE || node_.setTxPower(10) != RADIOLIB_ERR_NONE ||
            cancelled_) return WanResult::Failed;

        LoRaWANJoinEvent_t event{};
        if (node_.activateOTAA(&event) != RADIOLIB_LORAWAN_NEW_SESSION)
            return WanResult::Failed;
        Preferences store;
        if (!store.begin("wolfy-wan", false) || !counters_.recordJoin(store, event.joinNonce))
            return WanResult::Storage;
        return WanResult::Joined;
    }

    WanResult uplink() {
        if (cancelled_) return WanResult::Failed;
        const int16_t rc = node_.sendReceive(payload_.bytes, sizeof payload_.bytes, 10, false);
        return rc >= RADIOLIB_ERR_NONE ? WanResult::Sent : WanResult::Failed;
    }

    PacketRadio link_;
    WanNode node_{&link_.radio, &EU868};
    WanCounters counters_;
    WanPayload payload_;
    std::atomic<bool> busy_{false}, cancelled_{false};
    bool joining_ = false, prepared_ = false;
    WanResult result_ = WanResult::Failed;
};

} // namespace wolfy
