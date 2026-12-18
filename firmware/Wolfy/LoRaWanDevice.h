#pragma once

#include <atomic>
#include <Preferences.h>
#include "LoRaWan.h"
#include "PacketRadio.h"

namespace wolfy {

class WanModem : public PacketModem {
public:
    using PacketModem::PacketModem;

    void allowOnce(const std::atomic<bool>& cancelled) { attempt_ = &cancelled; }

    int16_t setOutputPower(int8_t power) override {
        return SX1262::setOutputPower(power > RadioConfig::power ? RadioConfig::power : power);
    }

protected:
    bool allowTransmit() override {
        if (!attempt_ || *attempt_) return false;
        attempt_ = nullptr;
        // Downlinks may use other channels. Keep all uplinks in the three
        // mandatory EU868 channels and reject network-assigned alternatives.
        return (freqMHz == 868.1f || freqMHz == 868.3f || freqMHz == 868.5f) &&
               getPacketType() == RADIOLIB_SX126X_PACKET_TYPE_LORA &&
               bandwidth == RADIOLIB_SX126X_LORA_BW_125_0;
    }

private:
    const std::atomic<bool>* attempt_ = nullptr;
};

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
        setADR(false);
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
#if !RADIOLIB_DEBUG
        if (!radioSettings.permits()) return false;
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
        return !busy_ && radioSettings.permits() && prepared_ && result_ == WanResult::Joined &&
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
        link_.radio.allowOnce(cancelled_);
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
        config.power = RadioConfig::power;
        if (cancelled_ || link_.radio.begin(config) != RADIOLIB_ERR_NONE || !link_.ready() ||
            node_.setDatarate(5) != RADIOLIB_ERR_NONE || node_.setTxPower(RadioConfig::power) != RADIOLIB_ERR_NONE ||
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

    PacketRadioLink<WanModem> link_;
    WanNode node_{&link_.radio, &EU868};
    WanCounters counters_;
    WanPayload payload_;
    std::atomic<bool> busy_{false}, cancelled_{false};
    bool joining_ = false, prepared_ = false;
    WanResult result_ = WanResult::Failed;
};

} // namespace wolfy
