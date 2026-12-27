// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "panels.hpp"
#include "../layer_registry.hpp"
#include "catalog.hpp"

namespace vf::win::fitting {
// Fit the first shirt over a selected inner piece. A jacket being worn
// over it must not become the direct contact surface for the bra.
constexpr U dressLayer = 0xe067789f, coatLayer = 0xb82d0dba, knitLayer = 0x690ffee0, hoodLayer = 0x70d4be6a;
constexpr U jeansLayer = 0x1d4c528a, trainingLayer = 0x4e347dc1, swimLayer = 0x1fa32872;

constexpr U bodiceLayer = 0x96b79275, coverallLayer = 0xac82ad6b;
constexpr bool onePiece(U slot) noexcept {
    return slot == dressLayer || slot == swimLayer || slot == coverallLayer;
}
constexpr U lowerRank(U slot) noexcept {
    return slot == shortsLayer || slot == skirts || slot == jeansLayer || slot == trainingLayer ? 1
           : onePiece(slot)                                                                     ? 2
                                                                                                : 0;
}
constexpr U rank(U slot) noexcept {
    if (slot == meshLayer || slot == tankLayer || slot == cropLayer || slot == bodiceLayer) return 1;
    if (slot == shirtSlot || onePiece(slot)) return 2;
    if (slot == knitLayer || slot == hoodLayer) return 3;
    return slot == coatLayer ? 4 : 0;
}
inline bool lowerCandidate(U key, U slot, U role) noexcept {
    if (!key || !lowerRank(slot) || key == stockLower) return false;
    if (!role) role = knownLayer(key, slot);
    return onePiece(slot) ? role == VF_LAYER_ONE_PIECE : role == VF_LAYER_BOTTOM;
}
inline bool upperCandidate(U key, U slot, U role) noexcept {
    if (!key || !rank(slot)) return false;
    if (!role) role = knownLayer(key, slot);
    if (onePiece(slot)) return role == VF_LAYER_ONE_PIECE;
    return role == VF_LAYER_TOP || role == VF_LAYER_OUTERWEAR;
}
struct Garment {
    U key{}, layer{};
};
// Only the registry can associate an original model with a layer. Templates
// are fit hints, never proof that a model has stock straps or trim.
inline Garment interpret(U id, U slot, const vf_layer_profile_v1& row) noexcept {
    if (!id || !slot || row.item != id || row.actor != 1 || row.slot != slot || row.abi != VF_LAYER_ABI ||
        !row.base || !row.anchor || !row.layer)
        return {id, 0};
    if (row.layer == VF_LAYER_INNER_TOP && (slot == innerTopSlot || slot == meshLayer))
        return {row.cut ? row.cut : id, row.layer};
    if (row.layer == VF_LAYER_INNER_BOTTOM && (slot == lowerLayer || slot == trainingLayer))
        return {row.cut ? row.cut : id, row.layer};
    if (!upperCandidate(id, slot, row.layer) && !lowerCandidate(id, slot, row.layer)) return {id, 0};
    const bool known = row.cut && outerLayer(row.cut) == slot && knownLayer(row.cut, slot) == row.layer;
    return {known ? row.cut : id, row.layer};
}
inline Garment garment(U id, U slot) noexcept {
    if (!id || !slot || id == stockLower) return {};
    if (const U role = knownLayer(id, slot)) return {id, role};
    vf_layer_profile_v1 row{};
    try {
        if (layers.get(id, row)) return interpret(id, slot, row);
    } catch (...) {
        // An unavailable or changing registry must not enable fitting.
    }
    return {};
}
struct Choice {
    P actor{}, look{}, fits{}, items{};
    U outer{}, inner{}, topSlot{}, innerSlot{}, outerState{}, innerState{};
    U packOuter{}, packInner{}, physical{}, outerFit{}, innerPhysical{};
    bool bottomHalf{};
    std::array<P, 3> outside{}, inside{};
    bool operator==(const Choice&) const = default;
    bool sameGarments(const Choice& o) const noexcept {
        if (!outer || family(outer) != family(o.outer) || outerState != o.outerState ||
            bottomHalf != o.bottomHalf || physical != o.physical || outerFit != o.outerFit)
            return false;
        return inner == o.inner && innerPhysical == o.innerPhysical && innerState == o.innerState &&
               packInner == o.packInner && packOuter == o.packOuter;
    }
    bool sameOutfit(const Choice& o) const noexcept {
        return sameGarments(o) && outside == o.outside && inside == o.inside;
    }
    // Some models reuse the exact same draw at two distances. Give its
    // nearest eligible level sole ownership, including during retirement.
    bool drawable(U tier) const noexcept {
        if (tier >= std::size(cuts)) return false;
        const auto present = [&](U row) {
            return draw::address(outside[row]) && (tailoredCut(outer) || draw::address(inside[row]));
        };
        const auto [row, level] = cuts[tier];
        if (!present(row)) return false;
        for (U j = 0; j < tier; ++j) {
            const U prior = cuts[j].lod;
            if (cuts[j].level != level || !present(prior)) continue;
            if (outside[row] == outside[prior] || outside[row] == inside[prior] ||
                (inside[row] && (inside[row] == outside[prior] || inside[row] == inside[prior])))
                return false;
        }
        return true;
    }
    // The worn and preview colors often refer to the same draw. Trim
    // is identical, even if another distance or the inner is loading.
    bool sameTrim(const Choice& o, const Parts& resource) const noexcept {
        if (!tailoredCut(outer) || family(outer) != family(o.outer) || outerState != o.outerState ||
            !resource.mesh || resource.lodLevel >= std::size(cuts))
            return false;
        const auto row = cuts[resource.lodLevel].lod;
        if (!fixedDrape(outer, inner) || !fixedDrape(o.outer, o.inner)) {
            if (inner != o.inner || inside[row] != o.inside[row]) return false;
        }
        return outside[row] == resource.mesh && o.outside[row] == resource.mesh;
    }
    // The local mirror can show a different inner piece on the same
    // top while the player still wears the old combination. Only let
    // that exact mirror drive the shared local draw until it closes.
    bool previewOf(const Choice& player, const Parts& resource, P owner) const noexcept {
        if (!owner || !actor || actor == owner || player.actor != owner || (!inner && !tailoredCut(outer)) ||
            !outer || physical != player.physical || outerFit != player.outerFit ||
            family(outer) != family(player.outer) || outerState != player.outerState || !resource.mesh ||
            resource.lodLevel >= std::size(cuts))
            return false;
        const auto row = cuts[resource.lodLevel].lod;
        return outside[row] == resource.mesh && player.outside[row] == resource.mesh &&
               (!inner || (inside[row] && inside[row] != resource.mesh));
    }
    // Only the player's fitting-room mirror may adjust a shared lining
    // while showing a different shirt. Check its actual layer and model.
    bool previewLining(const Choice& player, const Parts& resource, P owner) const noexcept {
        if (!owner || !actor || actor == owner || player.actor != owner || !outer || !inner ||
            inner != player.inner || packInner != player.packInner || bottomHalf != player.bottomHalf ||
            !innerPhysical || innerPhysical != player.innerPhysical || innerState != player.innerState ||
            !resource.mesh || resource.lodLevel >= std::size(cuts))
            return false;
        const auto row = cuts[resource.lodLevel].lod;
        return inside[row] == resource.mesh && player.inside[row] == resource.mesh && outside[row] &&
               outside[row] != resource.mesh;
    }
    bool drivesRetained(const Choice& peer, const Parts& resource, const geo::Mirror& seen) const noexcept {
        if (!geo::presentation.retained(seen) || actor != seen.player || peer.actor != seen.actor ||
            peer.look != seen.look || bottomHalf != peer.bottomHalf || !resource.mesh ||
            resource.lodLevel >= std::size(cuts) || !outer)
            return false;
        const auto row = cuts[resource.lodLevel].lod;
        // A shared primary panel must still be the same cut in the same
        // physical slot. Never grant this permission for any other draw.
        if (resource.mesh == outside[row])
            return physical && physical == peer.physical && outerState == peer.outerState &&
                   family(outer) == family(peer.outer) && outerFit == peer.outerFit &&
                   packOuter == peer.packOuter && peer.outside[row] == resource.mesh;
        return inner && inner == peer.inner && packInner == peer.packInner && innerPhysical &&
               innerPhysical == peer.innerPhysical && innerState == peer.innerState &&
               inside[row] == resource.mesh && peer.inside[row] == resource.mesh;
    }
    bool lower() const noexcept { return bottomHalf; }
    bool resolve(P ped, bool bottom = false, bool checkingOwner = false) noexcept {
        *this = {};
        if (!draw::address(ped)) return false;
        const P info = peek<P>(ped + 32), handler = peek<P>(ped + 40);
        if (!draw::address(info) || peek<Q>(info + 96) != Costume::lucia || !draw::address(handler))
            return false;
        look = peek<P>(handler + 0x150);
        draw::Wardrobe w{};
        if (!draw::readLook(look, w) || w.capacity < w.count || w.capacity > 64 || w.models < w.count ||
            w.models > 64 || !draw::address(w.fits))
            return false;
        actor = ped;
        items = w.items;
        fits = w.fits;
        bottomHalf = bottom;
        const U slot = bottom ? lowerLayer : innerTopSlot;
        __try {
            for (U j = 0; j < w.count; j++) {
                const auto* entry = reinterpret_cast<const volatile U*>(items + 272 * j + 16);
                const U sku = entry[0], layer = entry[3];
                const U priority = bottom ? lowerRank(layer) : rank(layer);
                if (layer != slot && !priority) continue;
                const auto resolved = garment(sku, layer);
                const U key = resolved.key;
                if (bottom && layer == slot && sku == stockLower) continue;
                const U innerRole = bottom ? VF_LAYER_INNER_BOTTOM : VF_LAYER_INNER_TOP;
                if (layer == slot || resolved.layer == innerRole) {
                    if (inner || !key || resolved.layer != innerRole || outerLayer(key) ||
                        entry[1] != baseState || entry[2] != baseState)
                        return false;
                    inner = key;
                    innerPhysical = layer;
                    innerState = entry[2];
                    innerSlot = j;
                    packInner = sku == key ? 0 : sku;
                    continue;
                }
                if (bottom ? !lowerCandidate(key, layer, resolved.layer)
                           : !upperCandidate(key, layer, resolved.layer))
                    continue;
                if (outer) {
                    const U prior = bottom ? lowerRank(physical) : rank(physical);
                    if (priority == prior) return false;
                    if (priority > prior) continue;
                }
                // Static masks apply only to their fingerprinted base state.
                // A stock tee tucked by the game can use another resolved
                // fit. Inspect that actual draw as a new pair.
                if (!entry[1] || !entry[2] ||
                    (outerLayer(key) && (entry[1] != baseState || entry[2] != baseState)))
                    return false;
                physical = layer;
                outerFit = entry[1];
                outer = key;
                outerState = entry[2];
                topSlot = j;
                packOuter = sku == key ? 0 : sku;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        if (!outer && (!checkingOwner || !inner)) return false;
        if (!checkingOwner && ((!inner && !tailoredCut(outer)) || (net(outer) && band(inner)))) return false;
        draw::Fit a{}, b{};
        if ((outer && !load(fits + sizeof(a) * topSlot, a)) ||
            (inner && !load(fits + sizeof(b) * innerSlot, b)))
            return false;
        for (U j = 0; j < 3; j++) {
            outside[j] = a.rows[j].model;
            inside[j] = b.rows[j].model;
            if (outside[j] && outside[j] == inside[j]) return false;
        }
        // All draws must resolve independently, even during preview streaming.
        if ((outer && !draw::address(outside[2])) ||
            ((!outer || (!checkingOwner && !tailoredCut(outer))) && !draw::address(inside[2])))
            return false;
        return peek<P>(ped + 32) == info && peek<P>(ped + 40) == handler &&
               peek<P>(handler + 0x150) == look && peek<P>(look + 32) == items &&
               peek<P>(look + 48) == fits && peek<U>(look + 28) == w.count;
    }
    bool stable(bool checkingOwner = false) const noexcept {
        Choice fresh{};
        return fresh.resolve(actor, lower(), checkingOwner) && fresh == *this;
    }
};
inline bool pick(const geo::Roster& r, Choice& out, bool bottom = false) noexcept {
    // Follow the visible view. The actor list alone cannot distinguish
    // an active preview from the one left behind after menu exit.
    const auto view = geo::presentation.view;
    if (view == geo::View::unknown || !r.stable()) return false;
    if (view == geo::View::world) return out.resolve(r.player, bottom) && r.stable();
    __try {
        const auto mark = reinterpret_cast<const volatile U*>(r.marks);
        geo::Mirror live{};
        for (U j = 0; j < r.count; j++) {
            const U before = mark[j];
            if (j == r.index || (before & r.mask) != r.mask) continue;
            const P peer = r.slots + P(j) * r.size;
            if (*reinterpret_cast<const volatile P*>(peer + 32) != r.info ||
                *reinterpret_cast<const volatile B*>(peer + 48) != 3 || !Costume::nearOwner(r.player, peer))
                continue;
            const auto one = r.mirror(peer, before);
            if (!one.valid() || live.valid()) {
                geo::presentation.observe({});
                return false;
            }
            live = one;
        }
        if (!r.stable()) return false;
        geo::presentation.observe(live);
        if (live.valid())
            return out.resolve(live.actor, bottom) && r.mirror(live.actor, live.mark) == live && r.stable();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return out.resolve(r.player, bottom) && r.stable();
}
// Check all live users of this cut before borrowing its renderer upload.
// In addition to the model, compare the actual position and index buffers.
enum class Shared : U {
    none,
    header,
    badModel,
    mesh,
    level,
    model,
    geometry,
    descriptor,
    position,
    video,
    index,
    changed,
    unavailable
};
inline Shared sharing(P look, const Parts& resource, U skip = UINT32_MAX) noexcept {
    if (resource.lodLevel >= std::size(cuts)) return Shared::header;
    __try {
        const U n = *reinterpret_cast<const volatile U*>(look + 28);
        const U length = *reinterpret_cast<const volatile U*>(look + 44);
        const P fits = *reinterpret_cast<const volatile P*>(look + 48);
        if (!n || !length || !fits) return Shared::none;
        if (n > 64 || length < n || length > 64 || !draw::address(fits)) return Shared::header;
        for (U j = 0; j < n; j++) {
            if (j == skip) continue;
            const P m = *reinterpret_cast<const volatile P*>(
                fits + j * sizeof(draw::Fit) + cuts[resource.lodLevel].lod * sizeof(draw::Shape));
            if (!m) continue;
            if (m == resource.mesh) return Shared::mesh;
            if (!draw::address(m)) return Shared::badModel;
            const P level =
                *reinterpret_cast<const volatile P*>(m + 0x50 + 8 * cuts[resource.lodLevel].level);
            if (level == resource.level) return Shared::level;
            if (!draw::address(level) || *reinterpret_cast<const volatile W*>(level + 8) != 1) continue;
            const P models = *reinterpret_cast<const volatile P*>(level);
            if (!draw::address(models)) continue;
            const P model = *reinterpret_cast<const volatile P*>(models);
            if (model == resource.model) return Shared::model;
            if (!draw::address(model)) continue;
            const W sections = *reinterpret_cast<const volatile W*>(model + 16);
            const P geos = *reinterpret_cast<const volatile P*>(model + 8);
            if (!draw::address(geos) || sections > maxSections) continue;
            for (U k = 0; k < sections; k++) {
                const P g = *reinterpret_cast<const volatile P*>(geos + 8 * k);
                if (g == resource.geometry) return Shared::geometry;
                if (!draw::address(g)) continue;
                const P d = *reinterpret_cast<const volatile P*>(g + 8);
                if (d == resource.desc) return Shared::descriptor;
                const P h = *reinterpret_cast<const volatile P*>(g + 64);
                if (h == resource.holder) return Shared::index;
                if (draw::address(h)) {
                    const P idx = *reinterpret_cast<const volatile P*>(h);
                    if (idx == resource.indices ||
                        (draw::address(idx) &&
                         *reinterpret_cast<const volatile P*>(idx + 24) == resource.indexData))
                        return Shared::index;
                }
                if (!draw::address(d)) continue;
                if (*reinterpret_cast<const volatile P*>(d + 24) == resource.data) return Shared::position;
                if (resource.video && *reinterpret_cast<const volatile P*>(d + 56) == resource.video)
                    return Shared::video;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return Shared::unavailable;
    }
    return Shared::none;
}
inline bool aliases(P look, const Parts& resource) noexcept {
    return sharing(look, resource) != Shared::none;
}
inline bool exclusive(const geo::Roster& r, const Choice& c, const Parts& resource,
                      Shared* diagnostic = nullptr) noexcept {
    if (diagnostic) *diagnostic = Shared::changed;
    if (!r.stable() || !resource.same() || geo::presentation.view == geo::View::unknown) return false;
    const auto& mirror = geo::presentation.last;
    if (c.actor != r.player && (geo::presentation.view != geo::View::fitting || !mirror.valid() ||
                                c.actor != mirror.actor || r.mirror(mirror.actor, mirror.mark) != mirror))
        return false;
    // The target may be used twice by the very same actor. Only the single
    // selected clothing row owns the upload. A body draw is never an owner.
    const auto lod = cuts[resource.lodLevel].lod;
    const U slot = resource.mesh == c.outside[lod]  ? c.topSlot
                   : resource.mesh == c.inside[lod] ? c.innerSlot
                                                    : UINT32_MAX;
    if (slot == UINT32_MAX || sharing(c.look, resource, slot) != Shared::none) return false;
    __try {
        const auto mark = reinterpret_cast<const volatile U*>(r.marks);
        for (U j = 0; j < r.count; j++) {
            const U before = mark[j];
            if ((before & r.mask) != r.mask) continue;
            const P peer = r.slots + P(j) * r.size;
            if (peer == c.actor) continue;
            const P h = *reinterpret_cast<const volatile P*>(peer + 40);
            if (!draw::address(h)) continue;
            const P look = *reinterpret_cast<const volatile P*>(h + 0x150);
            if (!draw::address(look)) continue;
            if (look == c.look) return false;
            const auto reason = sharing(look, resource);
            if (reason != Shared::none) {
                Choice also{};
                const bool local =
                    peer == r.player || (*reinterpret_cast<const volatile P*>(peer + 32) == r.info &&
                                         *reinterpret_cast<const volatile B*>(peer + 48) == 3 &&
                                         Costume::nearOwner(r.player, peer));
                const bool mirroring = peer == r.player && c.actor != r.player &&
                                       peek<P>(c.actor + 32) == r.info && peek<B>(c.actor + 48) == 3 &&
                                       Costume::nearOwner(r.player, c.actor);
                const auto proof = c.actor == r.player && local && geo::presentation.view == geo::View::world
                                       ? r.mirror(peer, before)
                                       : geo::Mirror{};
                const bool tracked = geo::presentation.retained(proof);
                const bool inspectPeer = mirroring || tracked;
                if (!local || reason != Shared::mesh || !also.resolve(peer, c.lower(), inspectPeer) ||
                    !(also.sameTrim(c, resource) || also.sameOutfit(c) ||
                      (tracked && c.drivesRetained(also, resource, proof)) ||
                      (mirroring && (c.previewOf(also, resource, r.player) ||
                                     c.previewLining(also, resource, r.player)))) ||
                    !also.stable(inspectPeer)) {
                    if (diagnostic) *diagnostic = reason;
                    return false;
                }
            }
            if (mark[j] != before) return false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return r.stable() && c.stable() && resource.same();
}

} // namespace vf::win::fitting
