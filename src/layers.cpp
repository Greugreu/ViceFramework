// SPDX-License-Identifier: MPL-2.0
#include "viceframework.hpp"
#include <span>

namespace vf {
namespace {
using Row = vf_clothing_row_v1;
using Set = std::span<const Row>;
constexpr Id upper = 1, lower = 2;
constexpr Id standardBottom = 0x41102f7bu;
constexpr Layer layer(const Row& r) {
    return static_cast<Layer>(r.layer);
}
constexpr Id under(const Row& r) {
    return layer(r) == Layer::underTop ? upper : layer(r) == Layer::underBottom ? lower : 0;
}
constexpr Id covers(const Row& r) {
    switch (layer(r)) {
    case Layer::top:
    case Layer::outerwear:
        return upper;
    case Layer::bottom:
        return lower;
    case Layer::onePiece:
        return upper | lower;
    default:
        return 0;
    }
}
constexpr Id sideOf(const Row& r) {
    return under(r) | covers(r);
}
constexpr bool same(const Row& a, const Row& b) {
    return a.item == b.item && a.fit == b.fit && a.slot == b.slot && a.layer == b.layer &&
           a.family == b.family && a.group == b.group && a.bundled == b.bundled;
}
constexpr bool conflict(const Row& a, const Row& b) {
    if (a.slot == b.slot || a.item == b.item) return true;
    if (under(a) && under(a) == under(b)) return true;
    if (covers(a) && covers(b) && ((a.family && a.family == b.family) || (covers(a) == 3 && covers(b) == 3)))
        return true;
    return a.group && a.group == b.group &&
           ((under(a) & covers(b)) || (covers(a) & under(b)) ||
            (layer(a) == Layer::outerwear && (covers(b) & upper)) ||
            (layer(b) == Layer::outerwear && (covers(a) & upper)));
}
bool valid(Set s) {
    for (size_t i = 0; i < s.size(); ++i) {
        const auto& r = s[i];
        if (!r.item || !r.fit || !r.slot || !r.layer || r.layer > VF_LAYER_ACCESSORY || r.eligible > 1 ||
            (r.bundled && (!covers(r) || r.bundled == r.item)))
            return false;
        for (const auto& other : s.first(i))
            if (conflict(other, r)) return false;
    }
    return true;
}
bool contains(Set s, const Row& r) {
    return std::any_of(s.begin(), s.end(), [&](const Row& x) { return same(x, r); });
}
// Changing footwear can legitimately switch a retained trouser cuff to
// another native fit. The host still validates that fit before applying.
bool retained(Set rows, const Row& r) {
    return std::any_of(rows.begin(), rows.end(), [&](const Row& x) {
        return x.item == r.item && x.slot == r.slot && x.layer == r.layer && x.family == r.family &&
               x.bundled == r.bundled && (x.fit != r.fit || x.group == r.group);
    });
}
const Row* inner(Set s, Id side) {
    for (const auto& r : s)
        if (under(r) == side) return &r;
    return nullptr;
}
bool automatic(Set incoming, const Row& piece, Id side) {
    if (piece.fit != normalFit) return false;
    for (const auto& r : incoming)
        if ((covers(r) & side) &&
            (piece.item == r.bundled || (side == lower && piece.item == standardBottom)))
            return true;
    return false;
}
struct Builder {
    vf_wardrobe_plan_v1 result{VF_LAYER_ABI, 0, {}};
    bool containsEdit(Id key) const {
        for (Id i = 0; i < result.count; ++i)
            if (key == result.edits[i].add_item || key == result.edits[i].remove_item) return true;
        return false;
    }
    bool edit(Id side, const Row* drop, const Row* add) {
        if ((!drop && !add) || result.count == VF_LAYER_EDITS || (drop && containsEdit(drop->item)) ||
            (add && (!add->eligible || containsEdit(add->item))))
            return false;
        result.edits[result.count++] = {side,
                                        add ? add->slot : drop->slot,
                                        drop ? drop->item : 0,
                                        drop ? drop->fit : 0,
                                        add ? add->item : 0,
                                        add ? add->fit : 0};
        return true;
    }
    // An explicitly checked item takes precedence over the game's history.
    // Replace only the affected side, and preserve the other half exactly.
    bool remove(Set from, Set incoming, Id selected) {
        const auto it = std::find_if(from.begin(), from.end(), [&](auto& r) { return r.item == selected; });
        if (it == from.end()) return false;
        const Id scope = sideOf(*it);
        const auto affected = [&](const Row& r) {
            return (sideOf(r) & scope) || r.slot == it->slot || (r.family && r.family == it->family);
        };
        // A shoe or other accessory may be replaced by an older one in
        // the same rack. Side zero is reserved for that rack. Require
        // evidence of the rack before discarding accompanying default
        // clothes, and never extend that permission to another accessory.
        const bool repeat = !scope && std::any_of(incoming.begin(), incoming.end(),
                                                  [&](const Row& r) { return !sideOf(r) && affected(r); });
        for (const auto& r : incoming) {
            if (r.item != selected && retained(from, r)) continue;
            const Id side = sideOf(r);
            if (r.item == selected && (r.slot != it->slot || r.family != it->family || r.layer != it->layer))
                return false;
            if (side ? (!scope && !repeat) : (scope || !affected(r))) return false;
            if (!edit(side, &r, nullptr)) return false;
        }
        for (const auto& r : from) {
            if (r.item == selected || retained(incoming, r)) continue;
            if (!scope || !sideOf(r) || !affected(r) || !edit(scope, nullptr, &r)) return false;
        }
        return true;
    }
    bool compose(Set from, Set incoming) {
        bool carriedOnePiece = false;
        for (Id side : {upper, lower}) {
            const auto* old = inner(from, side);
            const auto* next = inner(incoming, side);
            if (old && old->item == standardBottom) old = nullptr;
            const auto newOuter = std::any_of(incoming.begin(), incoming.end(), [&](const Row& r) {
                return (covers(r) & side) && !contains(from, r);
            });
            if (newOuter) {
                if (next && (!automatic(incoming, *next, side) || (old && same(*next, *old)))) continue;
                if (old && !old->eligible) continue;
                if ((old || next) && !edit(side, next, old)) return false;
            } else if (next && next->item != standardBottom && (!old || !same(*next, *old))) {
                for (const auto& r : from) {
                    if (!(covers(r) & side) || !r.eligible || containsEdit(r.item)) continue;
                    if (std::any_of(incoming.begin(), incoming.end(), [&](const Row& n) {
                            if (n.item == r.item || n.slot == r.slot) return true;
                            if (!covers(n)) return false;
                            if (r.family && r.family == n.family) return true;
                            // An existing coat can stay over a one-piece
                            // when either inner selection changes.
                            if (layer(r) == Layer::outerwear || layer(n) == Layer::outerwear)
                                return layer(r) == layer(n);
                            return covers(r) == 3 || covers(n) == 3;
                        }))
                        continue;
                    if (!edit(side, nullptr, &r)) return false;
                    carriedOnePiece |= covers(r) == 3;
                }
            }
        }
        // A coat and its shirt or one-piece can be selected in either
        // order. New separates always take precedence over a prior dress.
        const auto adds = [&](Layer l) {
            return std::any_of(incoming.begin(), incoming.end(),
                               [&](const Row& x) { return layer(x) == l && !contains(from, x); });
        };
        const bool coat = adds(Layer::outerwear);
        const bool shirt = adds(Layer::top) || adds(Layer::onePiece);
        if (coat != shirt) {
            const Layer keep = coat ? Layer::top : Layer::outerwear;
            for (const auto& r : from) {
                const bool dress = coat && layer(r) == Layer::onePiece;
                if ((!dress && layer(r) != keep) || !r.eligible || containsEdit(r.item)) continue;
                if (std::any_of(incoming.begin(), incoming.end(), [&](const Row& n) {
                        return layer(n) == keep || (keep == Layer::top && layer(n) == Layer::onePiece) ||
                               (dress && layer(n) == Layer::bottom) || n.item == r.item || n.slot == r.slot ||
                               (r.family && n.family == r.family);
                    }))
                    continue;
                if (!edit(upper, nullptr, &r)) return false;
                carriedOnePiece |= dress;
            }
        }
        if (carriedOnePiece) {
            for (Id side : {upper, lower}) {
                const auto* old = inner(from, side);
                const auto* next = inner(incoming, side);
                if (!old || !old->eligible || old->item == standardBottom ||
                    (next && next->item != standardBottom))
                    continue;
                bool handled = false;
                for (Id i = 0; i < result.count; ++i)
                    handled |= result.edits[i].side == side;
                if (!handled && !edit(side, next, old)) return false;
            }
        }
        return true;
    }
    bool verify(Set from, Set incoming) const {
        std::array<Row, VF_LAYER_ROWS> finalRows{};
        size_t n = 0;
        for (const auto& r : incoming) {
            bool removed = false;
            for (Id i = 0; i < result.count; ++i)
                removed |= result.edits[i].remove_item == r.item;
            if (!removed) finalRows[n++] = r;
        }
        for (const auto& r : from) {
            bool added = false;
            for (Id i = 0; i < result.count; ++i)
                added |= result.edits[i].add_item == r.item;
            if (!added) continue;
            if (n == finalRows.size()) return false;
            finalRows[n++] = r;
        }
        return valid(Set(finalRows.data(), n));
    }
};
} // namespace

Id planLayers(const vf_wardrobe_request_v1& request, vf_wardrobe_plan_v1& out) noexcept {
    out = {};
    if (request.abi != VF_LAYER_ABI || request.before_count > VF_LAYER_ROWS ||
        request.incoming_count > VF_LAYER_ROWS)
        return VF_LAYER_REJECT;
    Set from(request.before, request.before_count), incoming(request.incoming, request.incoming_count);
    if (!valid(from) || !valid(incoming)) return VF_LAYER_REJECT;
    Builder builder;
    if (request.action == VF_LAYER_REMOVE) {
        if (!request.selected || !builder.remove(from, incoming, request.selected)) return VF_LAYER_REJECT;
    } else if (request.action == VF_LAYER_COMPOSE && !request.selected) {
        if (!builder.compose(from, incoming)) return VF_LAYER_REJECT;
    } else
        return VF_LAYER_REJECT;
    if (!builder.verify(from, incoming)) return VF_LAYER_REJECT;
    out = builder.result;
    return out.count ? VF_LAYER_CHANGE : VF_LAYER_KEEP;
}
} // namespace vf
