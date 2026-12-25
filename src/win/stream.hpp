// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "store.hpp"
#include <addon.hpp>

namespace vf::win {
// The loose-resource adapter uses the same slot lookup as VISE VFS.
// Refuse a modified registration service, even when a mod installed it.
class LooseStream final : public Stream {
    P base_;
    static constexpr Id clothingType = 4;
    bool ready() const noexcept {
        std::array<B, 16> observed{};
        return base_ && load(base_ + addon::kRvaRegisterStreamingFile, observed) &&
               observed == addon::kExpectedRegisterPrologue;
    }

  public:
    explicit LooseStream(P base) : base_(base) {}
    Binding bind(const Asset& asset) override {
        need(ready(), "streamer not available for new slots (check VFS compatibility)");
        void* instance = nullptr;
        P table = 0;
        need(addon::read_verified_raw_streamer(base_, instance, table), "raw file service unavailable");
        auto path = utf8(asset.path);
        std::replace(path.begin(), path.end(), '\\', '/');
        W raw = 0xffff;
        addon::StreamAssetMeta meta{};
        need(addon::seh_bind_raw_file(instance, table, path.c_str(), &raw, &meta) &&
                 raw != addon::kInvalidRawEntryIndex && meta.file_type_id == clothingType && meta.is_resource,
             "game did not recognize this clothing file: " + asset.stem);
        return {raw, meta.file_type_id, meta.hash32, meta.hash64, true};
    }
    std::optional<Id> lookup(const Binding& b) override {
        using namespace addon;
        Id local = kInvalidLocalSlot, index = kInvalidStrIndex;
        need(ready() && b.type == clothingType &&
                 seh_find_existing_slot(
                     std::bit_cast<GetStreamingModuleFn>(base_ + kRvaGetStreamingModuleByTypeId),
                     std::bit_cast<MakeStrIndexFn>(base_ + kRvaMakeStrIndex), b.type, b.hash32, b.hash64,
                     &local, &index),
             "cannot prove the clothing slot is free");
        if (local == kInvalidLocalSlot) return std::nullopt;
        need(index != kInvalidStrIndex, "invalid clothing slot");
        return index;
    }
    Id add(const Binding& b) override {
        using namespace addon;
        Id index = kInvalidStrIndex;
        need(b.resource && b.token < kInvalidRawEntryIndex && !lookup(b) &&
                 seh_register_addon(std::bit_cast<RegisterStreamingFileFn>(base_ + kRvaRegisterStreamingFile),
                                    b.token, &index),
             "clothing registration declined");
        return index;
    }
};
} // namespace vf::win
