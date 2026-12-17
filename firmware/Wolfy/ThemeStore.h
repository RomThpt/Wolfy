#pragma once

#include <cstring>
#include "Theme.h"

namespace wolfy {

// Two mapped slots. The first sector of each is claimed once, only on
// erased flash. A torn upload can then be distinguished from unrelated data.
template<class Flash>
class ThemeStore {
    struct Record {
        uint32_t sequence, inverse, kind, check;
    };
    static constexpr uint32_t custom = 0x57465931, builtin = 0x57465930;
    static constexpr char owner[] = "Wolfy Theme Slot v1";
    static constexpr size_t sector = 4096;
    static constexpr size_t payload = sector + sizeof(Record);

public:
    static constexpr size_t slot = 65536;
    static_assert(payload + theme::size <= slot);

    explicit ThemeStore(Flash& flash) : flash_(flash) {}

    void load() {
        staged_ = usingCustom_ = false;
        current_ = -1;
        sequence_ = 0;
        theme::apply(nullptr);
        if (!flash_.data()) return;
        for (int i = 0; i < 2; ++i) {
            if (!owned(i)) continue;
            Record r;
            std::memcpy(&r, at(i) + sector, sizeof r);
            if (r.inverse != ~r.sequence || r.check != ~r.kind ||
                (r.kind != builtin && r.kind != custom)) continue;
            if (r.kind == custom && !theme::valid(at(i) + payload, theme::size)) continue;
            if (current_ < 0 || r.sequence - sequence_ < 0x80000000u) {
                select(i, r);
            }
        }
    }

    bool writable() const {
        if (!flash_.data()) return false;
        for (int i = 0; i < 2; ++i) {
            if (!owned(i) && !erased(i, 0)) return false;
        }
        return true;
    }

    bool prepare() {
        staged_ = false;
        if (!writable()) return false;
        const size_t base = next() * slot;
        if (!owned(next()) && (!flash_.write(base, owner, sizeof owner) || !owned(next()))) {
            return false;
        }
        received_ = 0;
        staged_ = erased(next(), sector) || flash_.erase(base + sector, slot - sector);
        return staged_;
    }

    bool append(const uint8_t* bytes, size_t count) {
        if (!staged_ || count > theme::size - received_ ||
            !flash_.write(next() * slot + payload + received_, bytes, count)) {
            staged_ = false;
            return false;
        }
        received_ += count;
        return true;
    }

    // Only the UI task publishes a record. The complete mapped payload must
    // pass validation before the final metadata write makes it bootable.
    bool commit() {
        return staged_ && received_ == theme::size &&
               theme::valid(at(next()) + payload, received_) && publish(custom);
    }

    bool reset() {
        return !usingCustom_ || (prepare() && publish(builtin));
    }

private:
    const uint8_t* at(int i) const { return flash_.data() + i * slot; }
    int next() const { return current_ == 0 ? 1 : 0; }
    bool owned(int i) const { return std::memcmp(at(i), owner, sizeof owner) == 0; }

    bool erased(int i, size_t offset) const {
        const auto* bytes = at(i);
        for (; offset < slot; ++offset) {
            if (bytes[offset] != 0xff) return false;
        }
        return true;
    }

    bool publish(uint32_t kind) {
        staged_ = false;
        const Record record{sequence_ + 1, ~(sequence_ + 1), kind, ~kind};
        if (!flash_.write(next() * slot + sector, &record, sizeof record) ||
            std::memcmp(at(next()) + sector, &record, sizeof record)) return false;
        select(next(), record);
        return true;
    }

    void select(int i, Record r) {
        current_ = i;
        sequence_ = r.sequence;
        usingCustom_ = r.kind == custom;
        theme::apply(usingCustom_ ? at(i) + payload : nullptr);
    }

    Flash& flash_;
    int current_ = -1;
    uint32_t sequence_ = 0;
    size_t received_ = 0;
    bool staged_ = false;
    bool usingCustom_ = false;
};

} // namespace wolfy
