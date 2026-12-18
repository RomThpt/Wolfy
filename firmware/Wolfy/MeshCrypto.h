#pragma once

extern "C" {
#include <mbedtls/constant_time.h>
}
#include <mbedtls/md.h>
#include "Mesh.h"

namespace wolfy {

class MeshAuth {
public:
    explicit MeshAuth(const MeshProfile& profile) : profile_(profile) {}

    bool sign(const uint8_t* bytes, size_t count, uint8_t* tag) const {
        const auto* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
        uint8_t digest[32];
        if (!md || mbedtls_md_hmac(md, profile_.key(), 32, bytes, count, digest)) return false;
        std::memcpy(tag, digest, 16);
        return true;
    }

    bool verify(const uint8_t* bytes, size_t count, const uint8_t* tag) const {
        uint8_t expected[16];
        return sign(bytes, count, expected) && !mbedtls_ct_memcmp(expected, tag, 16);
    }

private:
    const MeshProfile& profile_;
};

} // namespace wolfy
