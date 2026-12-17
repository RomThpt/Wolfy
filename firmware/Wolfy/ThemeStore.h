#pragma once

#include <cstring>
#include "Theme.h"

namespace wolfy {

// Two mapped slots. The first sector of each is claimed once, only on
// erased flash. A torn upload can then be distinguished from unrelated data.
template<class Flash>
class ThemeStore {
    struct Record {
        uint32_t sequence, inverse;
    };
    static constexpr char owner[] = "Wolfy Theme Slot v1";
    static constexpr size_t sector = 4096;
    static constexpr size_t payload = sector + sizeof(Record);
    static constexpr size_t journal = payload + theme::size;
    static constexpr size_t entry = sizeof(Record) + sizeof(uint32_t);

public:
    static constexpr size_t slot = 65536;
    static constexpr size_t resetOffset = slot - sizeof(uint32_t);
    static_assert(payload + theme::size <= resetOffset);

    explicit ThemeStore(Flash& flash) : flash_(flash) {}

    void load() {
        staged_ = false;
        current_ = -1;
        sequence_ = 0;
        theme::apply(nullptr);
        if (!flash_.data()) return;
        for (int i = 0; i < 2; ++i) {
            if (!owned(i)) continue;
            Record latest;
            if (!readRecord(i, sector, latest)) continue;
            size_t marker = resetOffset;
            for (size_t offset = journal; offset + entry <= resetOffset; offset += entry) {
                Record r;
                if (readRecord(i, offset, r) && r.sequence - latest.sequence < 0x80000000u) {
                    latest = r;
                    marker = offset + sizeof r;
                }
            }
            if (!resetMarked(i, marker) && !theme::valid(at(i) + payload, theme::size)) continue;
            if (current_ < 0 || latest.sequence - sequence_ < 0x80000000u)
                select(i, latest, marker);
        }
    }

    // A partial ownership stamp is indistinguishable from unrelated data.
    // Block further uploads until storage can be recovered outside the app.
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
        if (!staged_ || received_ != theme::size ||
            !theme::valid(at(next()) + payload, received_)) return false;
        staged_ = false;
        const Record record{sequence_ + 1, ~(sequence_ + 1)};
        if (!flash_.write(next() * slot + sector, &record, sizeof record) ||
            std::memcmp(at(next()) + sector, &record, sizeof record)) return false;
        select(next(), record);
        return true;
    }

    const char* slotName(int i) const {
        Record r;
        if (i < 0 || i > 1 || !flash_.data() || !owned(i) || !readRecord(i, sector, r) ||
            !theme::valid(at(i) + payload, theme::size)) return nullptr;
        return reinterpret_cast<const char*>(at(i) + payload + 4);
    }

    // Append only in the selected slot. Each selection has its own reset
    // word, so an earlier reset survives even a torn attempt to undo it.
    bool selectSlot(int i) {
        if (staged_ || !slotName(i)) return false;
        if (i == current_ && !resetMarked(i, marker_)) return true;
        for (size_t offset = journal; offset + entry <= resetOffset; offset += entry) {
            if (!erased(i, offset, offset + entry)) continue;
            const Record record{sequence_ + 1, ~(sequence_ + 1)};
            if (!flash_.write(i * slot + offset, &record, sizeof record) ||
                std::memcmp(at(i) + offset, &record, sizeof record)) return false;
            select(i, record, offset + sizeof record);
            return true;
        }
        return false;
    }

    void cancel() { staged_ = false; }

    bool reset() {
        // Each reset word is separate from the artwork.
        // Clearing every bit commits the reset even if the other slot is
        // unusable. A torn write leaves the current theme valid and retryable.
        if (current_ < 0 || resetMarked(current_, marker_)) return true;
        constexpr uint32_t marker = 0;
        if (!flash_.write(current_ * slot + marker_, &marker, sizeof marker) ||
            !resetMarked(current_, marker_)) return false;
        theme::apply(nullptr);
        return true;
    }

private:
    const uint8_t* at(int i) const { return flash_.data() + i * slot; }
    int next() const { return current_ == 0 ? 1 : 0; }
    bool owned(int i) const { return std::memcmp(at(i), owner, sizeof owner) == 0; }

    bool readRecord(int i, size_t offset, Record& r) const {
        std::memcpy(&r, at(i) + offset, sizeof r);
        return r.inverse == ~r.sequence;
    }

    bool erased(int i, size_t offset, size_t end = slot) const {
        const auto* bytes = at(i);
        for (; offset < end; ++offset) {
            if (bytes[offset] != 0xff) return false;
        }
        return true;
    }

    bool resetMarked(int i, size_t offset) const {
        uint32_t marker;
        std::memcpy(&marker, at(i) + offset, sizeof marker);
        return marker == 0;
    }

    void select(int i, Record r, size_t marker = resetOffset) {
        marker_ = marker;
        current_ = i;
        sequence_ = r.sequence;
        theme::apply(resetMarked(i, marker) ? nullptr : at(i) + payload);
    }

    Flash& flash_;
    int current_ = -1;
    uint32_t sequence_ = 0;
    size_t received_ = 0, marker_ = resetOffset;
    bool staged_ = false;
};

} // namespace wolfy
