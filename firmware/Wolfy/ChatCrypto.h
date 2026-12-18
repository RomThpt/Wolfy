#pragma once

#include <mbedtls/gcm.h>
#include "Chat.h"

namespace wolfy {

class ChatAes {
    // Sender ID separates the two directions of this pair. The counter
    // is reserved in NVS before the first use of each nonce.
    struct Context {
        mbedtls_gcm_context gcm;
        uint8_t nonce[12];
        explicit Context(const ChatPacket& packet) {
            mbedtls_gcm_init(&gcm);
            std::memcpy(nonce, packet.bytes + 3, 4);
            std::memcpy(nonce + 4, packet.bytes + 11, 8);
        }
        ~Context() { mbedtls_gcm_free(&gcm); }
        bool key(const uint8_t* bytes) {
            return mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, bytes, 256) == 0;
        }
    };

public:
    bool encrypt(const uint8_t* key, ChatPacket& p, const uint8_t* plain) {
        Context ctx(p);
        return ctx.key(key) && mbedtls_gcm_crypt_and_tag(&ctx.gcm, MBEDTLS_GCM_ENCRYPT,
            p.body, ctx.nonce, sizeof ctx.nonce, p.bytes, p.header, plain, p.bytes + p.header,
            p.tag, p.bytes + p.header + p.body) == 0;
    }

    bool decrypt(const uint8_t* key, const ChatPacket& p, uint8_t* plain) {
        Context ctx(p);
        return ctx.key(key) && mbedtls_gcm_auth_decrypt(&ctx.gcm, p.body,
            ctx.nonce, sizeof ctx.nonce, p.bytes, p.header, p.bytes + p.header + p.body,
            p.tag, p.bytes + p.header, plain) == 0;
    }
};

} // namespace wolfy
