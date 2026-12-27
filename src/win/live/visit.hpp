// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "catalog.hpp"
#include "viceframework.hpp"
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace vf::win::live {
using Millis = std::uint64_t;
using Rows = std::vector<Row>;
using Edit = vf_clothing_edit_v1;
using Edits = std::vector<Edit>;
using Actor = std::uintptr_t;
enum class Route { preview, confirm, exit, hydrate };
constexpr bool recent(Millis now, Millis start, Millis ttl) noexcept {
    return now >= start && now - start <= ttl;
}
constexpr Key sides(const Row& r) noexcept {
    switch (r.layer) {
    case VF_LAYER_INNER_TOP:
    case VF_LAYER_TOP:
    case VF_LAYER_OUTERWEAR:
        return 1;
    case VF_LAYER_INNER_BOTTOM:
    case VF_LAYER_BOTTOM:
        return 2;
    case VF_LAYER_ONE_PIECE:
        return 3;
    default:
        return 0;
    }
}
template <class Range, class Fn> bool any(const Range& list, Fn pred) {
    return std::any_of(list.begin(), list.end(), pred);
}
template <class Range, class T> bool has(const Range& list, const T& v) {
    return std::find(list.begin(), list.end(), v) != list.end();
}

// A checked-row click can produce one preview followed by one confirmation.
// Rendering the list, a second preview or changing character consumes no action.
struct Click {
    Key item{};
    Actor player{};
    Millis at{};
    bool previewed{};
    Key take(Route route, Actor who, Millis now, const Rows& from) noexcept {
        const auto old = std::exchange(*this, Click{});
        if (!who || old.player != who || !old.item || !recent(now, old.at, 550) ||
            !any(from, [&](auto& r) { return r.item == old.item; }))
            return 0;
        if (route == Route::confirm) return old.item;
        if (route != Route::preview || old.previewed) return 0;
        *this = old;
        previewed = true;
        return item;
    }
};

struct Garment {
    Key item{}, slot{}, mask{}, family{};
    bool operator==(const Garment&) const = default;
    bool overlaps(const Garment& r) const noexcept {
        return (mask & r.mask) || (!mask && !r.mask && (slot == r.slot || (family && family == r.family)));
    }
};
using Outfit = std::vector<Garment>;
inline Garment identity(const Row& r) {
    return {r.item, r.slot, sides(r), r.family};
}
inline Outfit worn(const Rows& rows) {
    Outfit out;
    for (auto& r : rows)
        if (r.item != bottomDefault) out.push_back(identity(r));
    std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.item < b.item; });
    return out;
}
inline Edit omit(const Row& r) noexcept {
    return {sides(r), r.slot, r.item, r.fit, 0, 0};
}

struct Visit {
    Actor player{};
    Outfit current, rejected, removed;
    Millis refreshed{};
    using Hint = std::optional<std::pair<Millis, Garment>>;
    Hint hint;
    bool evidence() const noexcept { return !rejected.empty() || !removed.empty(); }
    void remember(const Outfit& prior, const Outfit& incoming, Outfit final, Key checked, Millis now) {
        current = std::move(final);
        auto occupied = [&](auto& r) { return any(current, [&](auto& g) { return g.overlaps(r); }); };
        std::erase_if(rejected, occupied);
        removed.clear();
        for (auto& old : prior)
            if (old.item == checked) {
                Outfit other;
                for (auto& r : incoming) {
                    if (!has(current, r)) removed.push_back(r);
                    if (!occupied(r)) other.push_back(r);
                }
                if (!has(current, old) && !has(removed, old)) removed.push_back(old);
                auto replaced = [&](auto& r) { return any(other, [&](auto& g) { return g.overlaps(r); }); };
                std::erase_if(rejected, replaced);
                if (!occupied(old) && (!old.mask || !replaced(old)) && !has(rejected, old))
                    rejected.push_back(old);
                for (auto& r : other)
                    if (!has(rejected, r)) rejected.push_back(r);
            }
        // Never accumulate an unbounded undo list in a long wardrobe visit.
        if (rejected.size() > 2 * VF_LAYER_ROWS) rejected.clear();
        refreshed = now;
        hint.reset();
    }

    // Only the active wardrobe visit may discard proven automatic replacements.
    // A real outfit selection or a deliberate re-selection always wins.
    Edits replays(Route route, const Rows& proposed, Millis now) {
        if (route == Route::exit || route == Route::hydrate || !evidence()) return {};
        const auto incoming = worn(proposed);
        const bool preview = route == Route::preview;
        const bool burst = preview && recent(now, refreshed, 650);
        auto replay = [&](auto& g) { return has(rejected, g) || (burst && has(removed, g)); };
        Outfit fresh, novel, missing;
        for (auto& g : incoming)
            if (!has(current, g)) {
                fresh.push_back(g);
                if (!replay(g)) novel.push_back(g);
            }
        if (fresh.empty() || fresh.size() > VF_LAYER_EDITS) return {};
        for (auto& g : current)
            if (!has(incoming, g)) missing.push_back(g);
        if (!novel.empty()) {
            const auto& pick = novel.front();
            // The one-piece rack may also replay a previously removed shoe.
            // Never strip a newly selected shoe, or edit a multi-rack outfit.
            const bool outfit =
                pick.mask == 3 ? novel.size() > 1 || any(fresh, [&](auto& x) { return x != pick && x.mask; })
                               : any(novel, [&](auto& x) { return x.mask == 3 || !pick.overlaps(x); });
            if (outfit) {
                hint.reset();
                return {};
            }
            if (any(missing, [&](auto& x) { return !x.overlaps(pick); })) return {};
            if (preview) hint.emplace(now, pick);
        } else {
            if (!preview) return {};
            if (!missing.empty()) {
                const auto& lost = missing.front();
                if (missing.size() != 1 || !lost.mask ||
                    !any(current, [&](auto& x) { return has(incoming, x) && x.overlaps(lost); }) ||
                    any(fresh, [&](auto& x) { return x.mask || !has(rejected, x); }))
                    return {};
            } else {
                const bool pair = any(fresh, [](auto& x) { return x.mask == 1; }) &&
                                  any(fresh, [](auto& x) { return x.mask == 2; });
                const bool prefetch = hint && recent(now, hint->first, 160) &&
                                      any(current, [&](auto& x) { return x.overlaps(hint->second); }) &&
                                      !any(fresh, [&](auto& x) { return x.overlaps(hint->second); });
                if (!burst && !pair && !prefetch) return {};
            }
        }
        Edits result;
        for (auto& r : proposed) {
            const auto g = identity(r);
            if (g.item != bottomDefault && replay(g) && (novel.empty() || !g.overlaps(novel.front())))
                result.push_back(omit(r));
        }
        return result;
    }
};

constexpr bool footwear(const Row& r) noexcept {
    return r.layer == VF_LAYER_ACCESSORY && r.family == 0xce9d7306u;
}
// A dress preview can rebuild the entire outfit from a previous snapshot,
// including different shoes from the pair just removed. Only suppress a
// footwear suggestion when the player cleared that rack, it remains empty,
// and the sole new garment is a one-piece. A footwear preview over an
// already worn dress and a deliberate multi-item outfit are independent.
inline std::optional<Edit> shoeSuggestion(const Rows& from, const Rows& to) {
    if (any(from, footwear)) return {};
    bool addedDress = false;
    std::optional<Edit> candidate;
    for (const auto& r : to) {
        if (r.item == bottomDefault || any(from, [&](auto& old) { return identity(r) == identity(old); }))
            continue;
        if (footwear(r) && !candidate)
            candidate = omit(r);
        else if (r.layer == VF_LAYER_ONE_PIECE && !addedDress)
            addedDress = true;
        else
            return {};
    }
    return addedDress ? candidate : std::nullopt;
}

struct Proposal {
    Edits edits;
    Rows rows;
    Visit next;
    Route route{};
    Actor shoesCleared{};
    bool publish{};
    std::uint64_t generation{};
};
struct History {
    Visit state;
    Actor shoesCleared{};
    std::uint64_t generation{};
    void forget() {
        state = {};
        shoesCleared = 0;
        ++generation;
    }
    void accept(Proposal&& p) {
        if (!p.publish || p.generation != generation) return;
        if (p.route == Route::preview) state.hint = p.next.hint;
        if (p.route == Route::confirm) {
            shoesCleared = p.shoesCleared;
            state = p.next.evidence() ? std::move(p.next) : Visit{};
            ++generation;
        }
    }
};

inline bool apply(Rows& rows, const Rows& from, const Edit& e) {
    if (e.remove_item) {
        auto it = std::find_if(rows.begin(), rows.end(),
                               [&](auto& r) { return r.item == e.remove_item && r.fit == e.remove_fit; });
        if (it == rows.end()) return false;
        rows.erase(it);
    }
    if (!e.add_item) return e.remove_item != 0;
    for (auto& r : from)
        if (r.item == e.add_item && r.fit == e.add_fit && r.slot == e.slot && r.eligible) {
            if (rows.size() >= VF_LAYER_ROWS ||
                any(rows, [&](auto& w) { return w.item == r.item || w.slot == r.slot; }))
                return false;
            rows.push_back(r);
            return true;
        }
    return false;
}

// Plan against complete snapshots before borrowing the mutable request.
// Eligibility is supplied only by the local inventory reader.
inline std::optional<Proposal> plan(const History& history, Actor player, Route route, const Rows& from,
                                    const Rows& input, Key selected, Millis now) {
    if (!player || from.size() > VF_LAYER_ROWS || input.size() > VF_LAYER_ROWS ||
        (selected && (route == Route::exit || route == Route::hydrate)))
        return {};
    Proposal out;
    out.route = route;
    out.rows = input;
    out.generation = history.generation;
    if (route == Route::hydrate) return out;
    const auto prior = worn(from);
    if (history.state.player == player && prior == history.state.current) out.next = history.state;
    out.next.player = player;
    if (selected && any(prior, [&](auto& g) { return g.item == selected; })) {
        for (auto& r : input)
            if (has(out.next.rejected, identity(r)) && !has(prior, identity(r))) {
                if (!apply(out.rows, from, omit(r))) return {};
                out.edits.push_back(omit(r));
            }
    }
    vf_wardrobe_request_v1 q{};
    q.abi = VF_LAYER_ABI;
    q.action = selected ? VF_LAYER_REMOVE : VF_LAYER_COMPOSE;
    q.selected = selected;
    q.before_count = Key(from.size());
    q.incoming_count = Key(out.rows.size());
    std::copy(from.begin(), from.end(), q.before);
    std::copy(out.rows.begin(), out.rows.end(), q.incoming);
    vf_wardrobe_plan_v1 result{};
    if (planLayers(q, result) == VF_LAYER_REJECT || result.count + out.edits.size() > VF_LAYER_EDITS)
        return {};
    for (Key i = 0; i < result.count; ++i) {
        auto& e = result.edits[i];
        if (!apply(out.rows, from, e)) return {};
        out.edits.push_back(e);
    }
    if (selected && any(out.rows, [&](auto& r) { return r.item == selected; })) return {};
    if (!selected && route == Route::preview && history.shoesCleared == player) {
        if (auto offered = shoeSuggestion(from, out.rows)) {
            if (out.edits.size() >= VF_LAYER_EDITS || !apply(out.rows, from, *offered)) return {};
            out.edits.push_back(*offered);
        }
    }
    if (!selected && out.next.evidence()) {
        auto drops = out.next.replays(route, out.rows, now);
        if (drops.size() + out.edits.size() <= VF_LAYER_EDITS &&
            !any(drops, [&](auto& d) { return any(out.edits, [&](auto& e) { return d.slot == e.slot; }); })) {
            for (auto& d : drops) {
                if (!apply(out.rows, from, d)) return {};
                out.edits.push_back(d);
            }
        }
    }
    if (route == Route::confirm) {
        const bool removeShoes =
            selected && any(from, [&](auto& old) { return old.item == selected && footwear(old); });
        if ((removeShoes || history.shoesCleared == player) && !any(out.rows, footwear))
            out.shoesCleared = player;
        out.next.remember(prior, worn(input), worn(out.rows), selected, now);
        out.publish = true;
    } else if (route == Route::preview && !selected && out.next.hint != history.state.hint)
        out.publish = true;
    return out;
}
} // namespace vf::win::live
