#pragma once

#include <cstring>
#include "Theme.h"

namespace wolfy {

enum class ThemeMode { Off, Usb, Wifi };
// Wi-Fi can commit before the browser has received its response.
enum class Transfer { Waiting, Failed, Committed, Installed };

class ThemeSerial {
public:
    // The host waits for a reply after the prefix and every block. Keep
    // incomplete blocks in RAM and bound each poll to one acknowledgement.
    template<class Port, class Store>
    Transfer poll(uint32_t now, Port& port, Store& store) {
        constexpr char hello[] = "WFY1\n";
        if (count_ && now - last_ >= 5000) return reject(port);
        while (port.available()) {
            const int c = port.read();
            if (c < 0) break;
            last_ = now;
            if (count_ < sizeof hello - 1) {
                if (c != hello[count_++]) return reject(port);
                if (count_ == sizeof hello - 1) {
                    if (!store.prepare() || port.print("READY\n") != 6) return reject(port);
                    break;
                }
                continue;
            }
            block_[used_++] = c;
            const size_t total = ++count_ - (sizeof hello - 1);
            if (used_ == sizeof block_ || total == theme::size) {
                if (!store.append(block_, used_)) return reject(port);
                used_ = 0;
                if (total == theme::size) {
                    if (port.available() || !store.commit()) return reject(port);
                    port.print("OK\n");
                    return Transfer::Installed;
                }
                if (port.print("NEXT\n") != 5) return reject(port);
                break;
            }
        }
        return Transfer::Waiting;
    }

private:
    template<class Port>
    static Transfer reject(Port& port) {
        port.print("ERR\n");
        return Transfer::Failed;
    }

    uint32_t last_ = 0;
    size_t count_ = 0, used_ = 0;
    uint8_t block_[256]{};
};

class ThemeInstall {
public:
    static constexpr uint32_t limitMs = 120000;
    using Password = char[13];

    ThemeMode mode() const { return mode_; }
    bool installed() const { return installed_; }
    bool active() const { return mode_ != ThemeMode::Off && !stopping_; }
    bool stopping() const { return stopping_; }
    const char* message() const { return stopping_ ? "Stop failed" : message_; }
    const char* password() const { return password_; }

    // Poll on every loop, including while hidden. Only completed actions
    // (0 USB, 1 Wi-Fi, 2 reset) can start a session or change the theme.
    template<class Device>
    bool update(uint32_t now, bool visible, int pressed, Device& device) {
        installed_ = false;
        if (stopping_) return stop(device, message_);
        if (!visible) {
            if (active()) return stop(device, "");
            message_ = "";
            return false;
        }
        const ThemeMode request = pressed == 0 ? ThemeMode::Usb :
                                  pressed == 1 ? ThemeMode::Wifi : ThemeMode::Off;
        if (active()) {
            // Preserve a published result even if the AP drops, the user
            // taps Stop or the deadline passes during the response window.
            if (committed_) {
                if (pressed < 0 && now - started_ < limitMs &&
                    device.poll(now) == Transfer::Waiting) return false;
                return stop(device, "Installed");
            }
            if (now - started_ >= limitMs) return stop(device, "Timed out");
            if (pressed < 0) {
                const auto status = device.poll(now);
                installed_ = status == Transfer::Committed || status == Transfer::Installed;
                if (status == Transfer::Committed) committed_ = true;
                if (committed_ || status == Transfer::Waiting) return false;
                return stop(device, status == Transfer::Installed ? "Installed" : "Upload failed");
            }
            const bool toggle = mode_ == request;
            stop(device, "Stopped");
            if (toggle || stopping_) return true;
        }
        if (pressed == 2) {
            message_ = device.reset() ? "Reset complete" : "Reset failed";
            return true;
        }
        if (request == ThemeMode::Off) return false;
        committed_ = false;
        mode_ = request;
        started_ = now;
        message_ = "";
        if (!device.start(mode_, password_)) return stop(device, "Unavailable");
        return true;
    }

private:
    template<class Device>
    bool stop(Device& device, const char* reason) {
        std::memset(password_, 0, sizeof password_);
        stopping_ = !device.stop();
        if (!stopping_) mode_ = ThemeMode::Off;
        message_ = reason;
        return true;
    }

    uint32_t started_ = 0;
    ThemeMode mode_ = ThemeMode::Off;
    Password password_{};
    const char* message_ = "";
    bool committed_ = false;
    bool installed_ = false;
    bool stopping_ = false;
};

} // namespace wolfy
