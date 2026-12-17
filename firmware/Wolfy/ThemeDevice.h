#pragma once

#include <atomic>
#include <esp_http_server.h>
#include <esp_partition.h>
#include "LocalAP.h"
#include "ThemeInstall.h"
#include "ThemeStore.h"

namespace wolfy {

class ThemeFlash {
public:
    // The animation renderer keeps a pointer into this mapping for the
    // lifetime of the sketch. Never mount or format the adjacent volume.
    void begin() {
        if (mapped_) return;
        partition_ = esp_partition_find_first(esp_partition_type_t(0x40),
                                              esp_partition_subtype_t(1), "wolfy");
        if (!partition_ || partition_->address != 0xfd0000 ||
            partition_->size != 2 * ThemeStore<ThemeFlash>::slot) return;
        if (esp_partition_mmap(partition_, 0, partition_->size, ESP_PARTITION_MMAP_DATA,
                               &mapped_, &handle_) != ESP_OK) mapped_ = nullptr;
    }

    const uint8_t* data() const { return static_cast<const uint8_t*>(mapped_); }

    bool erase(size_t offset, size_t count) {
        return esp_partition_erase_range(partition_, offset, count) == ESP_OK;
    }

    bool write(size_t offset, const void* bytes, size_t count) {
        return esp_partition_write(partition_, offset, bytes, count) == ESP_OK;
    }

private:
    const esp_partition_t* partition_ = nullptr;
    const void* mapped_ = nullptr;
    esp_partition_mmap_handle_t handle_{};
};

class ThemeDevice {
public:
    void begin() {
        flash_.begin();
        store_.load();
    }

    bool reset() { return store_.reset(); }
    const char* slotName(int i) const { return server_ ? nullptr : store_.slotName(i); }
    bool selectSlot(int i) { return !server_ && store_.selectSlot(i); }

    bool start(ThemeMode mode, ThemeInstall::Password& password) {
        if (!store_.writable()) return false;
        if (mode == ThemeMode::Usb) {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
            // Ports shares this CDC endpoint. Do not disconnect or change
            // host control lines. Discard input queued before the action.
            Serial.begin(115200);
            Serial.setTxTimeoutMs(0);
            for (int n = Serial.available(); n > 0; --n) Serial.read();
            serial_ = ThemeSerial{};
            return true;
#else
            return false;
#endif
        }
        if (mode != ThemeMode::Wifi || !ap_.start("Wolfy")) return false;
        std::memcpy(password, ap_.password(), sizeof password);
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.max_open_sockets = 2;
        config.lru_purge_enable = true;
        config.recv_wait_timeout = config.send_wait_timeout = 1;
        config.stack_size = 6144;
        if (httpd_start(&server_, &config) != ESP_OK) return false;
        httpd_uri_t root{};
        root.uri = "/";
        root.method = HTTP_GET;
        root.handler = page;
        httpd_uri_t post{};
        post.uri = "/theme";
        post.method = HTTP_POST;
        post.handler = upload;
        post.user_ctx = this;
        state_ = State::Listening;
        return httpd_register_uri_handler(server_, &root) == ESP_OK &&
               httpd_register_uri_handler(server_, &post) == ESP_OK;
    }

    Transfer poll(uint32_t now) {
        if (!server_) {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
            return serial_.poll(now, Serial, store_);
#else
            return Transfer::Failed;
#endif
        }
        if (!ap_.active()) return Transfer::Failed;
        // Pending transfers ownership of the staged slot to the UI task.
        // Leave the AP up briefly so the browser receives its response.
        const auto state = state_.load();
        if (state == State::Pending) {
            if (store_.commit()) {
                state_ = State::Accepted;
                return Transfer::Committed;
            }
            state_ = State::Rejected;
        } else if (state == State::Sent && millis() - sent_ >= 750) {
            return result_;
        }
        return Transfer::Waiting;
    }

    bool stop() {
        state_ = State::Closed;
        serial_ = ThemeSerial{};
        if (server_ && httpd_stop(server_) == ESP_OK) server_ = nullptr;
        if (!server_) store_.cancel();
        return ap_.stop() && !server_;
    }

private:
    enum class State { Closed, Listening, Pending, Accepted, Rejected, Sent };

    static esp_err_t page(httpd_req_t* request) {
        static constexpr char html[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Wolfy · Install theme</title>
<style>
*{box-sizing:border-box}body{margin:0;min-height:100svh;display:grid;place-items:center;
background:#051612;color:#effff7;font:1rem/1.5 system-ui,sans-serif}
main{width:min(28rem,92vw);padding:2rem;border:1px solid #285745;border-radius:20px;background:#0b241e}
header{display:flex;align-items:center;gap:.75rem;color:#6df6ae;font-weight:700;letter-spacing:.14em}
h1{font-size:1.9rem;letter-spacing:-.04em;margin:1.5rem 0 .4rem}
p{margin:0 0 1.5rem;color:#bbd5c9}input,button{width:100%;border-radius:.7rem;font:inherit}
input{padding:1rem .75rem;border:1px dashed #578b75;background:#061b15}
input::file-selector-button{border:0;border-radius:.35rem;background:#20473a;color:white;padding:.55rem;margin-right:.6rem}
button{margin-top:1rem;border:0;background:#6df6ae;color:#05291e;font-weight:700;padding:.85rem;cursor:pointer}
button:disabled{opacity:.55;cursor:default}output{display:block;margin-top:1rem;color:#cbefde}
</style><main><header><svg width="36" height="32" viewBox="0 0 36 32" aria-hidden="true">
<path fill="currentColor" d="M1 1L12 8 18 7 24 8 35 1 32 19 23 25 21 30H15L13 25 4 19Z"/>
<path fill="#0b241e" d="M7 14L15 17 13 19 9 18ZM29 14L21 17 23 19 27 18ZM15 25H21L18 28Z"/>
</svg>WOLFY</header><h1>Install a theme</h1>
<p>Choose a .wfy file from the theme packer. Keep this device connected to Wolfy until installation finishes.</p>
<form><input aria-label="Theme file" type="file" accept=".wfy" required>
<button>Install on Wolfy</button></form>
<output aria-live="polite">Local connection · No internet needed</output></main>
<script>
const form=document.querySelector('form'),statusLine=document.querySelector('output');
form.onsubmit=async event=>{
  event.preventDefault();
  const file=form.elements[0].files[0];
  if(!file || file.size!==52324){statusLine.textContent='Choose a Wolfy v1 file (52,324 bytes).';return}
  form.elements[1].disabled=true;
  statusLine.textContent='Sending and checking the theme…';
  try {
    const response=await fetch('/theme',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:file});
    statusLine.textContent=response.ok?'Installed. You can close this page.':'Upload rejected. Restart Wi-Fi on Wolfy to retry.';
  } catch {
    statusLine.textContent='Connection lost. Check the active theme on Wolfy.';
  }
};
</script></html>)HTML";
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
        return httpd_resp_sendstr(request, html);
    }

    static esp_err_t upload(httpd_req_t* request) {
        auto& self = *static_cast<ThemeDevice*>(request->user_ctx);
        char type[32];
        if (self.state_ != State::Listening || request->content_len != theme::size ||
            httpd_req_get_hdr_value_str(request, "Content-Type", type, sizeof type) != ESP_OK ||
            std::strcmp(type, "application/octet-stream")) {
            httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Expected a binary .wfy file");
            return ESP_FAIL;
        }
        bool ok = self.store_.prepare();
        uint8_t bytes[1024];
        size_t remaining = theme::size;
        while (ok && remaining && self.state_ == State::Listening) {
            const size_t count = remaining < sizeof bytes ? remaining : sizeof bytes;
            const int n = httpd_req_recv(request, reinterpret_cast<char*>(bytes), count);
            ok = n > 0 && self.state_ == State::Listening && self.store_.append(bytes, n);
            if (ok) remaining -= n;
        }
        State expected = State::Listening;
        if (!self.state_.compare_exchange_strong(expected, ok ? State::Pending : State::Rejected)) {
            return ESP_FAIL;
        }
        while (self.state_ == State::Pending) delay(5);
        if (self.state_ == State::Closed) return ESP_FAIL;
        const bool accepted = self.state_ == State::Accepted;
        if (!accepted) httpd_resp_set_status(request, "400 Bad Request");
        const auto sent = httpd_resp_sendstr(request, accepted ? "Installed" : "Upload failed");
        self.result_ = accepted ? Transfer::Installed : Transfer::Failed;
        self.sent_ = millis();
        self.state_ = State::Sent;
        return accepted ? sent : ESP_FAIL;
    }

    ThemeFlash flash_;
    ThemeStore<ThemeFlash> store_{flash_};
    ThemeSerial serial_;
    LocalAP ap_;
    httpd_handle_t server_ = nullptr;
    std::atomic<State> state_{State::Closed};
    Transfer result_ = Transfer::Waiting;
    uint32_t sent_ = 0;
};

} // namespace wolfy
