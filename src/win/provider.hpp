// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "store.hpp"
#include <viceframework_provider.h>
#include <cwchar>
namespace vf::win {
static_assert(sizeof(vf_garment_v1) == 104 && sizeof(vf_provider_table_v1) == 6676);
static_assert(maxItems == VF_PROVIDER_CAPACITY);
using ReadProvider = bool (*)(const fs::path&, const std::string&, vf_provider_table_v1&);

inline bool validTable(const vf_provider_table_v1& t) noexcept {
    return t.magic == VF_PROVIDER_MAGIC && t.size == sizeof t && t.count <= VF_PROVIDER_CAPACITY &&
           t.state <= VF_PROVIDER_STOPPED;
}
inline bool sharedStock(ReadProvider read, const fs::path& plugins, const std::string& module, U supplier,
                        bool& pending) {
    vf_provider_table_v1 t{};
    pending = false;
    if (!read || !read(plugins, module, t) || !validTable(t) || !supplier || t.shared_supplier != supplier)
        return false;
    pending = t.state == VF_PROVIDER_WAITING;
    return t.state == VF_PROVIDER_READY;
}

// The descriptor is an explicit handoff of the sale, never ownership of
// the provider's model. Require one exact key and one exact kit. Cross-check
// the actor and routing against both the declaration and the live catalog.
inline Verdict agreement(ReadProvider read, const fs::path& plugins, const Item& x, U& flags) {
    vf_provider_table_v1 t{};
    if (!read || !read(plugins, x.provider, t))
        return Verdict::fail("missing or ambiguous loaded provider " + x.provider + ".asi");
    if (!validTable(t) || t.state == VF_PROVIDER_STOPPED)
        return Verdict::fail("unavailable provider table for " + x.provider);
    if (t.state == VF_PROVIDER_WAITING) return Verdict::later("waiting for provider " + x.provider);
    const auto key = x.key();
    const vf_garment_v1* match = nullptr;
    for (U j = 0; j < t.count; ++j) {
        const auto& g = t.garments[j];
        const auto n = strnlen_s(g.key, sizeof g.key);
        if (!n || n >= sizeof g.key) return Verdict::fail("invalid provider key");
        const bool same = std::string_view(g.key, n) == key;
        if (g.product != x.sku && !same) continue;
        if (match || !same || g.product != x.sku) return Verdict::fail("provider product conflict");
        match = &g;
    }
    const U actor = x.actor == Actor::lucia ? VF_ACTOR_LUCIA : VF_ACTOR_JASON;
    if (!match || match->actor != actor || match->template_id != x.base ||
        match->supplier != x.sale.supplier || match->rack != x.sale.rack || match->anchor != x.sale.anchor ||
        (match->flags & ~(VF_PROVIDER_EARLY_KIT | VF_PROVIDER_KEEP_TITLE)))
        return Verdict::fail("provider did not authorize this item, template or destination");
    flags = match->flags;
    return Verdict::ok();
}

class Resident {
    struct Attachment {
        Q tag;
        P object;
        bool operator==(const Attachment&) const = default;
    };
    static_assert(sizeof(Attachment) == 16);
    using Maps = std::array<std::array<Attachment, 4>, maxParts>;
    Kit saved_{};
    Maps savedMaps_{};
    static bool valid(const Kit& k, U sku, U layer, Maps& maps) noexcept {
        if (!k.rec.n || k.rec.n > maxParts || k.rec.limit < k.rec.n || k.rec.id != sku ||
            k.rec.parent == sku || k.rec.layer != layer || !layer)
            return false;
        bool normal = false;
        for (U i = 0; i < k.rec.n; ++i) {
            const auto& p = k.parts[i];
            if (!p.state || p.state == UINT32_MAX || !p.drawable || p.drawable == UINT64_MAX ||
                B(p.aux) > 1 || p.assetCount > p.assetMax || p.assetCount > maps[i].size())
                return false;
            // Part stores a pointer. A provider can invalidate the array or
            // change an attachment in place without touching that pointer.
            if (p.assetCount && !bytes(p.assets, maps[i].data(), sizeof(Attachment) * p.assetCount))
                return false;
            for (U j = 0; j < p.assetCount; ++j) {
                Q probe = 0;
                if (!load(maps[i][j].object, probe)) return false;
            }
            for (U j = 0; j < i; ++j)
                if (p.state == k.parts[j].state) return false;
            normal |= p.state == normalFit;
        }
        return normal;
    }

  public:
    U layer() const noexcept { return saved_.rec.layer; }
    bool take(const Book& b, U sku, U layerId) noexcept {
        Kit k{};
        Maps maps{};
        if (!b.read(sku, k) || !valid(k, sku, layerId, maps)) return false;
        saved_ = k;
        savedMaps_ = maps;
        return true;
    }
    bool unchanged(const Book& b, U sku) const noexcept {
        Kit k{};
        Maps maps{};
        return saved_.rec.id == sku && b.read(sku, k) && valid(k, sku, saved_.rec.layer, maps) &&
               maps == savedMaps_ && !memcmp(&saved_.rec, &k.rec, sizeof(Record)) &&
               !memcmp(saved_.parts.data(), k.parts.data(), k.rec.n * stride);
    }
};
} // namespace vf::win
