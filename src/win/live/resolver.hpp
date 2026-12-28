// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "transaction.hpp"
#include <memory>
#include <mutex>
#include <span>

namespace vf::win::live {

// A native exclusion walker borrows one list at a time. VF owns all
// replacement lists. No change is made to a catalogue or worker buffer.
struct List {
    Key capacity{}, count{};
    std::uintptr_t data{};
    bool operator==(const List&) const = default;
};
struct Rules {
    std::uintptr_t source{};
    std::vector<Key> values;
    bool valid(Key group) const noexcept {
        return group && source && values.size() >= 2 && values.size() <= 256 && !has(values, 0u) &&
               std::count(values.begin(), values.end(), group) == 1;
    }
};
struct WorkRow {
    Key item{}, fit{}, resolved{}, slot{};
    Key trailing[2]{};
};
static_assert(sizeof(WorkRow) == 24);
struct Binding {
    Row piece{};
    Rules rules;
    std::vector<Key> omitted;
    List view{};
    bool prepare() {
        auto& v = rules.values;
        for (auto partner : omitted) {
            const auto group = piece.group;
            const auto n = std::count(v.begin(), v.end(), partner);
            const bool knownDuplicate = group == 0xf46d9df1 ||
                                        (group == 0xf58f485d && partner == 0xe9d037bd) ||
                                        (group == 0x3239d3f1 && partner == 0xa997270c) ||
                                        (group == 0x60fd89dc && partner == 0x4aac0254);
            if (!partner || partner == group || (n != 1 && !(n == 2 && knownDuplicate))) return false;
            std::erase(v, partner);
        }
        if (!omitted.empty()) view = {Key(v.size()), Key(v.size()), std::uintptr_t(v.data())};
        return true;
    }
};

inline bool inner(const Row& r) {
    return r.layer == VF_LAYER_INNER_TOP || r.layer == VF_LAYER_INNER_BOTTOM;
}
inline bool partner(const Row& coat, const Row& other) {
    return coat.slot == 0xb82d0dba && coat.layer == VF_LAYER_OUTERWEAR &&
           (other.layer == VF_LAYER_TOP || other.layer == VF_LAYER_ONE_PIECE);
}
inline bool compatibleGroups(const Row& outer, const Row& under) {
    if (!outer.group || !under.group || outer.group == under.group || outer.slot == under.slot ||
        outer.item == under.item)
        return false;
    if (partner(outer, under)) return true;
    if (!inner(under) || !(sides(outer) & sides(under)) || inner(outer)) return false;
    switch (outer.item) {
    case 0xe7ff110d:
        if (outer.group != 0xdf793a5f) return false;
        break;
    case 0xe0e0ab92:
        if (outer.group != 0x3f50f104) return false;
        break;
    case 0x3d676b95:
        if (outer.group != 0x85a25aad) return false;
        break;
    case 0x7010264d:
        if (outer.group != 0x26e11881) return false;
        break;
    default:
        if (matchingBand(outer.item) && outer.group != 0x3cb9694f) return false;
        break;
    }
    const auto g = under.group;
    switch (under.slot) {
    case 0xa997270c:
        return g == under.slot || g == 0xdda4ffa0 || g == 0x4aac0254 || g == 0x072c7253 || g == 0xe9d037bd ||
               g == 0xf46d9df1;
    case 0x34596ce1:
        return g == 0x6b9c1072 || g == 0x4aac0254;
    case 0x768bc00a:
        return g == under.slot || g == 0x7503cac1;
    case 0x4e347dc1:
        return g == 0xcc84dce7 || g == 0x6d8881f0 || g == 0x9356af00;
    default:
        return false;
    }
}

// Bind each product at most once. A one-piece can need two independent
// partners, and an inner can sit below both a shirt and a coat.
class Permit {
    std::vector<Binding> bindings;
    bool changed{};
    template <class Query> int bind(Row piece, Query& query) {
        piece.group = query.group(piece);
        if (!piece.group) return -1;
        for (size_t i = 0; i < bindings.size(); ++i) {
            auto& prev = bindings[i].piece;
            if (prev.group == piece.group || prev.slot == piece.slot || prev.item == piece.item)
                return prev.group == piece.group && prev.slot == piece.slot && prev.item == piece.item &&
                               prev.fit == piece.fit
                           ? int(i)
                           : -1;
        }
        if (bindings.size() >= 12) return -1;
        auto raw = query.rules(piece.group);
        if (!raw.valid(piece.group) || any(bindings, [&](auto& b) { return b.rules.source == raw.source; }))
            return -1;
        bindings.push_back({piece, std::move(raw), {}, {}});
        return int(bindings.size() - 1);
    }

  public:
    Permit() = default;
    Permit(const Permit&) = delete;
    Permit& operator=(const Permit&) = delete;
    bool needed() const noexcept { return changed; }
    template <class Query> bool build(const Rows& rows, Query& query) {
        if (rows.size() > VF_LAYER_ROWS || !bindings.empty()) return false;
        vf_wardrobe_request_v1 q{};
        q.abi = VF_LAYER_ABI;
        q.before_count = q.incoming_count = Key(rows.size());
        std::copy(rows.begin(), rows.end(), q.before);
        std::copy(rows.begin(), rows.end(), q.incoming);
        vf_wardrobe_plan_v1 result{};
        if (planLayers(q, result) == VF_LAYER_REJECT) return false;
        size_t pairs = 0;
        for (auto& over : rows)
            if (!inner(over) && sides(over)) {
                for (auto& under : rows) {
                    if (under.item == bottomDefault) continue;
                    if (!partner(over, under) && !(inner(under) && (sides(over) & sides(under)))) continue;
                    if (++pairs > VF_LAYER_EDITS) return false;
                    const int i = bind(over, query), j = bind(under, query);
                    if (i < 0 || j < 0) return false;
                    auto& a = bindings[size_t(i)];
                    auto& b = bindings[size_t(j)];
                    if (!compatibleGroups(a.piece, b.piece)) return false;
                    const bool blocked = has(a.rules.values, b.piece.group);
                    if (blocked != has(b.rules.values, a.piece.group)) return false;
                    if (blocked) {
                        a.omitted.push_back(b.piece.group);
                        b.omitted.push_back(a.piece.group);
                    }
                }
            }
        for (auto& b : bindings)
            if (!b.prepare()) return false;
        changed = any(bindings, [](auto& b) { return b.view.count != 0; });
        return true;
    }
    bool matches(std::span<const WorkRow> work) const noexcept {
        if (!changed || work.size() < 12 || work.size() > 255) return false;
        for (auto& b : bindings) {
            auto& r = b.piece;
            bool seen = false;
            for (auto& w : work)
                if (w.item == r.item || w.slot == r.slot) {
                    if (seen || w.item != r.item || w.fit != r.fit || w.resolved != r.fit || w.slot != r.slot)
                        return false;
                    seen = true;
                }
            if (!seen) return false;
        }
        return true;
    }
    std::uintptr_t filter(Key group, std::uintptr_t source) const noexcept {
        for (auto& b : bindings)
            if (b.view.count && b.piece.group == group && b.rules.source == source)
                return std::uintptr_t(&b.view);
        return source;
    }
};
using Granted = std::shared_ptr<const Permit>;

// A free-roam accessory can be streaming while the local player still
// wears the previous set. Remember just the one proven slot change. Never
// infer it from a worker's copy or use it to insert an item into a request.
struct AccessoryChange {
    Actor player{};
    std::uint64_t visit{};
    Key slot{};
    ItemFit removed{}, added{};

    static AccessoryChange check(Actor owner, std::uint64_t epoch, const Snapshot& before,
                                 const Rows& worn, const Snapshot& after, const Rows& next) noexcept {
        AccessoryChange change{owner, epoch};
        auto difference = [&](const Rows& rows, const Snapshot& other, ItemFit& item) {
            for (const auto& r : rows) {
                if (has(other, ItemFit{r.item, r.fit})) continue;
                if (item.item || !r.item || !r.fit || r.layer != VF_LAYER_ACCESSORY || footwear(r) ||
                    !r.family || accessory(r.slot, r.item) != r.family ||
                    (change.slot && change.slot != r.slot))
                    return false;
                change.slot = r.slot;
                item = {r.item, r.fit};
            }
            return true;
        };
        if (!owner || !epoch || !difference(worn, after, change.removed) ||
            !difference(next, before, change.added) || !change.slot)
            return {};
        auto unique = [&](const Rows& rows, ItemFit expected) {
            return std::count_if(rows.begin(), rows.end(), [&](auto& r) { return r.slot == change.slot; }) ==
                   (expected.item ? 1 : 0);
        };
        if (!unique(worn, change.removed) || !unique(next, change.added) ||
            !change.previous(before, after))
            return {};
        return change;
    }
    bool previous(const Snapshot& worn, Snapshot target) const noexcept {
        return (!added.item || target.erase(added)) && (!removed.item || target.insert(removed)) &&
               worn.equivalent(target);
    }
    bool matches(std::span<const WorkRow> work) const noexcept {
        bool seen = false;
        for (auto& row : work) {
            if (row.slot != slot && row.item != added.item) continue;
            if (seen || !added.item || row.slot != slot || row.item != added.item ||
                row.fit != added.fit || row.resolved != added.fit)
                return false;
            seen = true;
        }
        return seen == bool(added.item);
    }
};

// An editor can reissue the exact wardrobe outfit in a fresh collection.
// The upper half of the title key is a candidate index only. Require every
// requested item/fit, including the non-clothing rows. Outside the visit,
// a copy also needs an independent read of the currently worn outfit.
struct Reissue {
    Key actor{};
    Actor owner{};
    std::uint64_t visit{};
    Millis at{};
    Snapshot outfit{};
    AccessoryChange accessory{};
    bool active(Key who, std::uint64_t current, Millis now) const noexcept {
        return (actor == 1 || actor == 2) && actor == who && visit && visit == current &&
               recent(now, at, 2500);
    }
    bool matches(std::span<const WorkRow> work) const noexcept {
        if (work.size() < 12 || work.size() > outfit.rows.size() || work.size() != outfit.count)
            return false;
        Snapshot copy;
        for (auto& w : work)
            if (!copy.insert({w.item, w.fit})) return false;
        return copy.equivalent(outfit);
    }
};
struct Candidate {
    Granted grant;
    std::shared_ptr<const Reissue> proof;
};
class Recent {
    struct Entry {
        std::uint64_t key{};
        Granted value;
        std::shared_ptr<const Reissue> proof;
    };
    std::array<Entry, 128> entries{};
    size_t cursor{};
    std::mutex guard;

  public:
    void put(std::uint64_t key, Granted permit, std::shared_ptr<const Reissue> proof = {}) {
        if (!key || !permit || !permit->needed()) return;
        std::lock_guard lock(guard);
        for (auto& e : entries)
            if (e.key == key) {
                e.value = std::move(permit);
                e.proof = std::move(proof);
                return;
            }
        entries[cursor] = {key, std::move(permit), std::move(proof)};
        cursor = (cursor + 1) % entries.size();
    }
    Candidate find(std::uint64_t key, Key actor, std::uint64_t visit, Millis now,
                   bool checkWorn = false) {
        if (!key) return {};
        std::lock_guard lock(guard);
        const Entry* best = nullptr;
        const auto high = key >> 32;
        for (auto& e : entries) {
            if (e.key == key) return {e.value, {}};
            if (!high || !Key(key) || high != (e.key >> 32) || !e.proof) continue;
            const bool mirror = checkWorn && !actor && e.proof->actor && e.proof->actor <= 2;
            if (!mirror && !e.proof->active(actor, visit, now)) continue;
            if (!best || e.proof->at > best->proof->at) best = &e;
        }
        return best ? Candidate{best->value, best->proof} : Candidate{};
    }
    Granted get(std::uint64_t key) { return find(key, 0, 0, 0).grant; }
    void clear() {
        std::lock_guard lock(guard);
        entries = {};
        cursor = 0;
    }
};
struct Walk {
    static inline thread_local const Permit* active = nullptr;
    const Permit* saved;
    explicit Walk(const Permit* permit) noexcept : saved(std::exchange(active, permit)) {}
    Walk(const Walk&) = delete;
    Walk& operator=(const Walk&) = delete;
    ~Walk() { active = saved; }
    static std::uintptr_t choose(Key group, std::uintptr_t source) noexcept {
        return active ? active->filter(group, source) : source;
    }
};
} // namespace vf::win::live
