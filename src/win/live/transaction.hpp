// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "visit.hpp"
#include <array>
namespace vf::win::live {
struct ItemFit {
    Key item{}, fit{};
    bool operator==(const ItemFit&) const = default;
};

// The native request includes non-clothing rows. Preserve and compare them
// too, including across failures and after the engine reorders the list.
struct Snapshot {
    std::array<ItemFit, 255> rows{};
    size_t count{};
    const ItemFit* begin() const noexcept { return rows.data(); }
    const ItemFit* end() const noexcept { return rows.data() + count; }
    bool erase(ItemFit row) noexcept {
        const auto* p = std::find(begin(), end(), row);
        if (p == end()) return false;
        rows[size_t(p - begin())] = rows[count - 1];
        --count;
        return true;
    }
    bool insert(ItemFit row) noexcept {
        if (count == rows.size() || !row.item || !row.fit ||
            any(*this, [&](auto& r) { return r.item == row.item; }))
            return false;
        rows[count++] = row;
        return true;
    }
    bool identical(const Snapshot& other) const noexcept {
        return count == other.count && std::equal(begin(), end(), other.begin());
    }
    bool equivalent(const Snapshot& other) const noexcept {
        return count == other.count && std::is_permutation(begin(), end(), other.begin(), other.end());
    }
};

enum class Change { accepted, declined, incomplete };
// No allocations, logging, lookup or callbacks into other mods between the
// first mutation and final verification. The caller holds the request lock.
template <class Request>
Change transact(Request& target, const Snapshot& before, const Edits& edits,
                Snapshot* committed = nullptr) noexcept {
    Snapshot expected = before, current;
    if (edits.size() > VF_LAYER_EDITS || before.count > before.rows.size() || !target.read(current) ||
        !current.identical(before))
        return Change::declined;
    for (auto& e : edits) {
        if ((!e.remove_item && !e.add_item) ||
            (e.remove_item && !expected.erase({e.remove_item, e.remove_fit})) ||
            (e.add_item && (!expected.insert({e.add_item, e.add_fit}) ||
                            any(before, [&](auto& r) { return r.item == e.add_item; }))))
            return Change::declined;
    }
    expected = before;
    size_t attempted = 0;
    auto verified = [&] { return target.read(current) && current.equivalent(expected); };
    for (auto& e : edits) {
        ++attempted;
        if (e.remove_item) {
            expected.erase({e.remove_item, e.remove_fit});
            if (!target.drop(e.remove_item) || !verified()) break;
        }
        if (e.add_item) {
            ItemFit add{e.add_item, e.add_fit};
            expected.insert(add);
            if (!target.add(add) || !verified()) break;
        }
        if (attempted == edits.size()) {
            if (committed) *committed = current;
            return Change::accepted;
        }
    }
    if (edits.empty()) {
        if (committed) *committed = current;
        return Change::accepted;
    }
    while (attempted) {
        auto& e = edits[--attempted];
        ItemFit add{e.add_item, e.add_fit}, drop{e.remove_item, e.remove_fit};
        if (e.add_item && target.read(current) && has(current, add)) target.drop(add.item);
        if (e.remove_item && target.read(current) &&
            !any(current, [&](auto& r) { return r.item == drop.item; }))
            target.add(drop);
    }
    return target.read(current) && current.equivalent(before) ? Change::declined : Change::incomplete;
}
} // namespace vf::win::live
