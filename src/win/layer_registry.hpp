// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "viceframework.hpp"
#include <shared_mutex>
#include <mutex>

namespace vf::win {
// Readers get a copy. A provider, kit or catalogue can disappear between
// menu actions. Do not retain references to a pack or to a game object.
class LayerRegistry {
    struct Entry {
        const void* owner{};
        vf_layer_profile_v1 value{};
    };
    mutable std::shared_mutex lock_;
    std::array<Entry, maxItems> rows_{};

  public:
    bool put(const void* owner, const Item& x, Id slot) {
        if (!owner || !slot || !x.sku || !x.base || !x.sale.anchor ||
            !compatibleLayer(x.layer, x.base, x.sale.anchor, slot))
            return false;
        const auto layer = x.layer == Layer::automatic ? inferLayer(x.base, x.sale.anchor, slot) : x.layer;
        const vf_layer_profile_v1 row{
            VF_LAYER_ABI,  x.actor == Actor::lucia ? 1u : 2u,
            x.sku,         x.base,
            x.sale.anchor, slot,
            Id(layer),     x.source == Source::restyle ? x.base : x.source == Source::kit ? x.donor : 0u};
        std::unique_lock guard(lock_);
        Entry* empty = nullptr;
        for (auto& e : rows_) {
            if (e.owner && (e.owner == owner || e.value.item == x.sku)) return false;
            if (!e.owner && !empty) empty = &e;
        }
        if (!empty) return false;
        *empty = {owner, row};
        return true;
    }
    void erase(const void* owner) noexcept {
        std::unique_lock guard(lock_);
        for (auto& e : rows_)
            if (e.owner == owner) e = {};
    }
    bool get(Id item, vf_layer_profile_v1& result) const {
        result = {};
        if (!item) return false;
        std::shared_lock guard(lock_);
        for (const auto& e : rows_) {
            if (!e.owner || e.value.item != item) continue;
            result = e.value;
            return true;
        }
        return false;
    }
};
inline LayerRegistry layers;
} // namespace vf::win
