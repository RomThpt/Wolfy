#pragma once

#include <Arduino.h>
#include <cstdio>
#include <esp_http_server.h>
#include <esp_random.h>
#include "LinkPage.h"
#include "LinkSession.h"
#include "Theme.h"

namespace wolfy {

class LinkServer {
public:
    bool start(uint8_t level) {
        level_ = level;
        uint8_t bytes[16];
        esp_fill_random(bytes, sizeof bytes); // LocalAP has already enabled Wi-Fi.
        session_.start(bytes);
        // Snapshot the palette on the foreground task before accepting requests.
        const int length = std::snprintf(head_, sizeof head_,
            "<!doctype html><html lang=en><meta charset=utf-8>"
            "<meta name=viewport content='width=device-width,initial-scale=1'>"
            "<meta name=wolfy content='%s'>"
            "<style>:root{--bg:#%06x;--panel:#%06x;--accent:#%06x;--text:#%06x;--muted:#%06x}</style>",
            session_.token(), rgb(1), rgb(2), rgb(4), rgb(5), rgb(6));
        if (length < 0 || size_t(length) >= sizeof head_) return false;
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.max_open_sockets = 2;
        config.lru_purge_enable = true;
        config.recv_wait_timeout = config.send_wait_timeout = 1;
        return httpd_start(&server_, &config) == ESP_OK &&
               route("/", HTTP_GET) && route("/status", HTTP_GET) && route("/find", HTTP_POST);
    }

    bool publish(uint8_t level) {
        level_ = level;
        return server_ && session_.active();
    }
    bool takeFind() { return session_.take(); }

    bool stop() {
        session_.close();
        if (server_ && httpd_stop(server_) != ESP_OK) return false;
        server_ = nullptr;
        session_.erase();
        std::memset(head_, 0, sizeof head_);
        return true;
    }

private:
    static unsigned rgb(int index) {
        const auto c = theme::color(index);
        return ((c & 0xf800u) << 8) | ((c & 0x07e0u) << 5) | ((c & 0x001fu) << 3);
    }

    bool route(const char* path, httpd_method_t method) {
        httpd_uri_t uri{};
        uri.uri = path;
        uri.method = method;
        uri.user_ctx = this;
        uri.handler = [](httpd_req_t* req) {
            return static_cast<LinkServer*>(req->user_ctx)->respond(req);
        };
        return httpd_register_uri_handler(server_, &uri) == ESP_OK;
    }

    esp_err_t respond(httpd_req_t* request) {
        char host[24], key[33];
        if (!session_.active() || request->content_len ||
            httpd_req_get_hdr_value_str(request, "Host", host, sizeof host) != ESP_OK ||
            !LinkSession::local(host))
            return httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Link unavailable");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        if (!std::strcmp(request->uri, "/")) {
            httpd_resp_set_hdr(request, "Content-Security-Policy",
                "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
                "connect-src 'self'; frame-ancestors 'none'; base-uri 'none'");
            if (httpd_resp_sendstr_chunk(request, head_) != ESP_OK ||
                httpd_resp_sendstr_chunk(request, linkPage) != ESP_OK) return ESP_FAIL;
            return httpd_resp_send_chunk(request, nullptr, 0);
        }
        if (httpd_req_get_hdr_value_str(request, "X-Wolfy-Link", key, sizeof key) != ESP_OK ||
            !session_.accepts(key))
            return httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Reopen Link");
        httpd_resp_set_type(request, "application/json");
        if (!std::strcmp(request->uri, "/status")) {
            char body[24];
            std::snprintf(body, sizeof body, "{\"battery\":%u}", unsigned(level_.load()));
            return httpd_resp_sendstr(request, body);
        }
        if (request->method != HTTP_POST || std::strcmp(request->uri, "/find") || !session_.queue(millis()))
            return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Request unavailable");
        httpd_resp_set_status(request, "202 Accepted");
        return httpd_resp_sendstr(request, "{\"queued\":true}");
    }

    char head_[320]{};
    LinkSession session_;
    httpd_handle_t server_ = nullptr;
    std::atomic<uint8_t> level_{0};
};

} // namespace wolfy
