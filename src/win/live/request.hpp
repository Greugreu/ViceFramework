// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "../engine.hpp"
#include "../layer_registry.hpp"
#include "resolver.hpp"

namespace vf::win::live {
constexpr Q luciaModel = 0x6b13b6b43f959856ull, jasonModel = 0xfbf1dae41545b75dull;
inline P pointer(P at) noexcept {
    const auto value = peek<P>(at);
    return sensible(value, 1) ? value : 0;
}
inline U actorAt(P player) noexcept {
    const auto model = peek<Q>(pointer(player + 0x20) + 0x60);
    return model == luciaModel ? 1u : model == jasonModel ? 2u : 0u;
}

struct Local {
    P base{}, player{};
    U actor{};
    static Local get(P b) noexcept {
        const auto p = pointer(b + 0xab56e38);
        return {b, p, actorAt(p)};
    }
    bool current() const noexcept {
        return actor && player && player == pointer(base + 0xab56e38) && actorAt(player) == actor;
    }
    P component(U which) const noexcept {
        const U handle = peek<U>(player + 0x9c);
        if (!player || (handle & 0x3e0000) != 0x60000) return 0;
        const U width = peek<U>(base + 0xabbeecc);
        const auto slots = pointer(base + 0xabbeed8), pool = pointer(base + 0xabbeee8);
        if (!slots || !pool || width < 39 || width > 1024 || which >= width) return 0;
        W index = UINT16_MAX;
        if (!load(slots + 2 * ((handle & 0x1ffff) * width + which), index) || index == UINT16_MAX) return 0;
        P first = pointer(pool + 16 * which), size = peek<P>(pool + 16 * which + 8);
        if (!first || size < 32 || size > 0x10000) return 0;
        const auto entry = first + index * size;
        return sensible(entry, size) ? entry : 0;
    }
    P bag() const noexcept { return pointer(component(38) + 24); }
    Piece identify(U item, U fit, U slot) const {
        vf_layer_profile_v1 profile{};
        return classify(actor, item, fit, slot, layers.get(item, profile) ? &profile : nullptr);
    }
    // A pack SKU can share a slot used for multiple kinds of stock item.
    // Consult its template before filtering. The same classification must
    // be used for both the worn outfit and the incoming request.
    bool append(Rows& rows, U item, U fit, U slot) const {
        vf_layer_profile_v1 profile{};
        const bool custom = layers.get(item, profile);
        if (!custom && !physical(item, slot)) return true;
        const auto part = classify(actor, item, fit, slot, custom ? &profile : nullptr);
        if (!part.row.item || rows.size() >= VF_LAYER_ROWS) return false;
        rows.push_back(part.row);
        return true;
    }
    // Read every occupied component row, including non-clothing rows.
    // Unknown data must never become evidence of an empty wardrobe.
    bool capture(Snapshot& all, Rows* clothes) const {
        const P model = component(7);
        const U n = peek<U>(model + 0x160);
        if (!model || n < 12 || n > all.rows.size()) return false;
        if (clothes) clothes->clear();
        all.count = 0;
        for (U i = 0; i < n; ++i) {
            const P page = pointer(model + 0x168 + 8 * (i / 3));
            const P entry = pointer(page + 8 + 0x28 * (i % 3));
            U words[4]{};
            if (!page || !entry || !load(entry, words) || !words[0]) return false;
            all.rows[all.count++] = {words[0], words[1]};
            if (clothes && !append(*clothes, words[0], words[1], words[3])) return false;
        }
        return current() && model == component(7) && n == peek<U>(model + 0x160);
    }
    bool capture(Snapshot& all, Rows& clothes) const { return capture(all, &clothes); }
    // On a copy job, only read local component records. Do not query
    // inventory or invoke any catalogue or plugin code on this thread.
    enum class Worn { different, exact, switchingAccessory };
    Worn wearing(const Reissue& proof, std::span<const WorkRow> work, Q visit, Millis now) const {
        if (!actor || actor != proof.actor || (proof.owner && player != proof.owner)) return Worn::different;
        Snapshot first, again;
        if (!capture(first, nullptr)) return Worn::different;
        auto match = Worn::exact;
        if (!first.equivalent(proof.outfit)) {
            const auto& change = proof.accessory;
            if (!player || change.player != player || change.visit != visit || !recent(now, proof.at, 1500) ||
                !change.matches(work) || !change.previous(first, proof.outfit))
                return Worn::different;
            match = Worn::switchingAccessory;
        }
        return capture(again, nullptr) && first.identical(again) ? match : Worn::different;
    }
    static bool physical(U item, U slot) noexcept { return stockLayer(item, slot) != VF_LAYER_AUTO; }
    // An inventory entry can be marked unworn by the time the confirmation
    // arrives. Require a unique owned record, exact category, fit and slot.
    bool owns(const Row& r) const {
        const auto part = identify(r.item, r.fit, r.slot);
        if (!part.category || part.row.family != r.family) return false;
        const auto inventory = bag(), page = pointer(inventory + 0x90), start = pointer(page + 8);
        const W n = peek<W>(page + 16);
        if (!inventory || !page || !start || !n || n > 4096) return false;
        bool seen = false;
        for (W i = 0; i < n; ++i) {
            P at = start + 8 * i, rec{};
            if (!load(at, rec)) return false;
            if (!rec) continue;
            U family{};
            if (!sensible(rec, 0x58) || !load(rec + 0x40, family)) return false;
            if (r.family && family != r.family) continue;
            P data = pointer(rec + 0x38);
            U item{}, fit{};
            if (!data || !load(data + 8, item)) return false;
            if (item != r.item) continue;
            if (seen || peek<U>(data + 12) != part.category || peek<U>(data + 40) != item ||
                !load(rec + 0x54, fit) || (fit ? fit != r.fit : r.fit != standard) ||
                pointer(rec + 0x38) != data || pointer(at) != rec)
                return false;
            seen = true;
        }
        return seen && inventory == bag() && page == pointer(inventory + 0x90) &&
               start == pointer(page + 8) && n == peek<W>(page + 16);
    }
};

struct Query {
    P base{};
    using GetList = P (*)(U);
    GetList list{};
    U physicalSlot(U item) const noexcept {
        using Fn = P (*)(B, U);
        if (!item) return 0;
        const auto record = reinterpret_cast<Fn>(base + 0x65fb0)(0, item);
        return sensible(record, 28) && peek<U>(record) == item ? peek<U>(record + 0x18) : 0;
    }
    bool validFit(const Row& r) const noexcept {
        using Fn = B (*)(B, U, U);
        return r.item && r.fit && r.slot && physicalSlot(r.item) == r.slot &&
               reinterpret_cast<Fn>(base + 0x03e47940)(0, r.item, r.fit);
    }
    U group(const Row& r) const noexcept {
        if (r.fit != standard && !validFit(r)) return 0;
        U result = UINT32_MAX;
        using Fn = void (*)(U*, U, U, U);
        reinterpret_cast<Fn>(base + 0x03e49490)(&result, 0, r.item, r.fit);
        if (result == UINT32_MAX) return 0;
        return result ? result : r.slot;
    }
    Rules rules(U groupId) const {
        const P p = list(groupId);
        List header{}, end{};
        if (!p || (p & 7) || !load(p, header) || header.count < 2 || header.count > 256 ||
            header.count > header.capacity || header.capacity > 1024 || !header.data || (header.data & 3))
            return {};
        Rules result{p, std::vector<U>(header.count)};
        if (!bytes(header.data, result.values.data(), header.count * sizeof(U)) || !load(p, end) ||
            end != header)
            return {};
        return result;
    }
    bool parse(const Local& local, const Snapshot& snap, Rows& clothes) const {
        clothes.clear();
        for (auto& pair : snap) {
            const auto slot = physicalSlot(pair.item);
            if (!slot) return false;
            if (!local.append(clothes, pair.item, pair.fit, slot)) return false;
        }
        return true;
    }
};

class Lock {
    using Fn = void (*)(P);
    P base;

  public:
    static constexpr U acquire = 0x4b40, release = 0x04d9dab0, object = 0x7895ab8;
    explicit Lock(P image) noexcept : base(image) { reinterpret_cast<Fn>(base + acquire)(base + object); }
    ~Lock() { reinterpret_cast<Fn>(base + release)(base + object); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
};
struct Request {
    P base{}, address{};
    U id{};
    bool temporary() const noexcept {
        using Find = B (*)(U, U*, U*);
        U who{}, index{};
        return (id & 0xffff) != 0xffff && sensible(address, 128) &&
               !reinterpret_cast<Find>(base + 0x02776b30)(id, &who, &index);
    }
    bool read(Snapshot& result) const noexcept {
        using Get = P (*)(U);
        if (reinterpret_cast<Get>(base + 0x02772490)(id) != address) return false;
        B flags[3]{};
        if (!load(address + 0x7a, flags) || flags[0] != 1 || flags[1] > 1 || flags[2]) return false;
        result.count = peek<U>(address + 0x4c);
        const auto ptr = pointer(address + 0x50);
        return result.count && result.count <= result.rows.size() &&
               bytes(ptr, result.rows.data(), sizeof(ItemFit) * result.count);
    }
    bool drop(U item) const noexcept {
        using Fn = B (*)(U, U);
        return reinterpret_cast<Fn>(base + 0x02777040)(item, id) != 0;
    }
    bool add(ItemFit item) const noexcept {
        using Fn = B (*)(const ItemFit*, U, U, U);
        return reinterpret_cast<Fn>(base + 0x01d8e120)(&item, id, 0, 0) != 0;
    }
    Q key() const noexcept {
        Q value{};
        U collection{};
        return load(address, value) && value && load(address + 0x10, collection) && collection == U(value)
                   ? value
                   : 0;
    }
};
} // namespace vf::win::live
