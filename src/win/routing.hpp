// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "store.hpp"
#include <limits>
#include <algorithm>
namespace vf::win {
constexpr U clothF = 0x9d28ea9c, closetF = 0xd1f7f979, clothM = 0x39c5d33f, closetM = 0x584369cb;
constexpr U labelA = 0x73186832u, labelB = 0x00dca6e6u;
struct Words {
    P labels = 0, a = 0, b = 0;
    U primary = 0, alt = 0;
    bool fetch(P manager, U key) noexcept {
        const P data = row(manager + 0x110, 48, key);
        Span fields{};
        if (!data || !span(data + 16, fields, 96) || !fields.count) return false;
        labels = fields.list;
        for (U j = 0; j < fields.count; j++) {
            const P rec = labels + 24 * j;
            const U what = peek<U>(rec);
            if (what != labelA && what != labelB) continue;
            Span words{};
            if (!span(rec + 8, words, 96) || !words.count) return false;
            P& cell = what == labelA ? a : b;
            if (cell) return false;
            cell = words.list;
        }
        return a && b && a != b && load(a, primary) && load(b, alt) && primary && alt && primary != alt;
    }
    bool distinct(const Words& x) const noexcept {
        return x.a != a && x.a != b && x.b != a && x.b != b && x.labels != labels;
    }
};
inline bool writable(P a, size_t n) noexcept {
    MEMORY_BASIC_INFORMATION m{};
    return sensible(a, n) && VirtualQuery(reinterpret_cast<const void*>(a), &m, sizeof m) == sizeof m &&
           m.State == MEM_COMMIT && !(m.Protect & PAGE_GUARD) && (m.Protect & 0xff) == PAGE_READWRITE &&
           reinterpret_cast<P>(m.BaseAddress) + m.RegionSize >= a + n;
}
// A private family must never double as an existing sale or menu item.
// Check these IDs during each existing scan, without adding a catalog walk.
struct PrivateRows {
    std::array<Id, 2> reserved{};
    explicit PrivateRows(const Item& x) {
        if (x.coverage == Coverage::preserveTorso) reserved = coverageIds(x);
    }
    bool contains(U id) const noexcept { return reserved[0] && (id == reserved[0] || id == reserved[1]); }
};
// Require one shop category and one matching home wardrobe membership.
struct Racks {
    U anchor, added, rack, retailType, closetType, baseId, donor;
    bool baseForActor = false, wrongActor = false, donorForActor = false;
    PrivateRows support;
    explicit Racks(const Item& x)
        : anchor(x.sale.anchor), added(x.sku), rack(x.sale.rack),
          retailType(x.actor == Actor::lucia ? clothF : clothM),
          closetType(x.actor == Actor::lucia ? closetF : closetM), baseId(x.base), donor(x.donor),
          support(x) {}
    unsigned visits = 0;
    P retail = 0, home = 0;
    U retailKey = 0, homeKey = 0;
    unsigned retailHits = 0, homeHits = 0, otherHits = 0;
    unsigned addedRetail = 0, addedHome = 0, addedOther = 0;
    bool entries(P address, U type, bool onRack, U section = 0) noexcept {
        Span s{};
        if (!span(address, s, 16384)) return false;
        if (!s.count) return true;
        constexpr U chunk = 128;
        std::array<B, 24 * chunk> tmp{};
        for (U pos = 0; pos < s.count; pos += chunk) {
            const U n = std::min(chunk, U(s.count) - pos);
            if (!bytes(s.list + pos * 24, tmp.data(), n * 24)) return false;
            for (U j = 0; j < n; j++) {
                const auto key = field<U>(tmp.data(), 24 * j);
                if (support.contains(key)) return false;
                if (key == baseId || (donor && key == donor)) {
                    if (type == closetType) {
                        baseForActor |= key == baseId;
                        donorForActor |= key == donor;
                    }
                    if (((type == clothF || type == clothM) && type != retailType) ||
                        ((type == closetF || type == closetM) && type != closetType))
                        wrongActor = true;
                }
                if (key != anchor && key != added) continue;
                const bool ref = key == anchor;
                if (type == retailType && onRack) {
                    if (retail && retail != address) return false;
                    retail = address;
                    retailKey = section;
                    ++(ref ? retailHits : addedRetail);
                } else if (type == closetType) {
                    if (home && home != address) return false;
                    home = address;
                    homeKey = section;
                    ++(ref ? homeHits : addedHome);
                } else
                    ++(ref ? otherHits : addedOther);
            }
        }
        return true;
    }
    bool children(P header, U type, bool onRack, unsigned depth) noexcept {
        Span data{};
        if (depth > 18 || !span(header, data, 4096)) return false;
        for (U i = 0; i < data.count; ++i) {
            P node = 0;
            if (!load(data.list + 8 * i, node)) return false;
            if (!node) continue;
            U key = 0;
            if (!sensible(node, 64) || (node & 7) || !load(node, key) || ++visits > 24576) return false;
            const bool path = onRack || key == rack;
            if (!entries(node + 40, type, path, key) || !children(node + 24, type, path, depth + 1))
                return false;
        }
        return true;
    }
    bool scan(P root) noexcept {
        Span db{};
        if (!root || !span(root + 0x10, db, 256) || db.count < 4) return false;
        for (U i = 0; i < db.count; i++) {
            const P a = db.list + i * 40;
            U t = 0;
            if (!load(a, t)) return false;
            // VISE's add-like native visits *all* sets. Check that same
            // domain before allowing it to add the new SKU beside a donor.
            if (!entries(a + 24, t, false) || !children(a + 8, t, false, 0)) return false;
        }
        return true;
    }
    bool menuReady() const noexcept {
        return baseForActor && !wrongActor && retail && home && retail != home && retailHits == 1 &&
               homeHits == 1 && !otherHits && !addedOther;
    }
    bool empty() const noexcept { return menuReady() && !addedHome && !addedRetail; }
    bool placed() const noexcept { return menuReady() && addedHome == 1 && addedRetail == 1; }
};
struct Pair {
    U key, tag;
};
static_assert(sizeof(Pair) == 8);
// Both ordinary stock lists and inclusion/exclusion rules are consulted by
// the game's store filters. An existing row anywhere is a collision.
struct Listings {
    U added, supplier;
    PrivateRows support;
    explicit Listings(const Item& x) : added(x.sku), supplier(x.sale.supplier), support(x) {}
    unsigned direct = 0, elsewhere = 0, denied = 0, here = 0, checked = 0;
    bool scan(P db) noexcept {
        if (!db) return false;
        size_t remain = 2000000;
        for (unsigned rules = 0; rules < 2; rules++) {
            const P root = db + (rules ? 0x30 : 0x20);
            Span all{};
            if (!span(root, all, 16384)) return false;
            for (unsigned i = 0; i < all.count; i++) {
                const P rec = all.list + i * (rules ? 40 : 24);
                U key = 0;
                if (!load(rec, key)) return false;
                ++checked;
                for (unsigned exclusion = 0; exclusion <= rules; exclusion++) {
                    Span list{};
                    if (!span(rec + (exclusion ? 24 : 8), list) || remain < list.count) return false;
                    remain -= list.count;
                    std::array<Pair, 256> block{};
                    for (U pos = 0; pos < list.count; pos += 256) {
                        const U n = std::min(256u, U(list.count) - pos);
                        if (!bytes(list.list + pos * sizeof(Pair), block.data(), n * sizeof(Pair)))
                            return false;
                        for (U k = 0; k < n; k++) {
                            if (support.contains(block[k].key)) return false;
                            if (block[k].key == added) {
                                if (exclusion)
                                    ++denied;
                                else if (!rules)
                                    ++direct;
                                else if (key == supplier)
                                    ++here;
                                else
                                    ++elsewhere;
                            }
                        }
                    }
                }
            }
            Span check{};
            if (!load(root, check) || memcmp(&check, &all, sizeof all)) return false;
        }
        return checked != 0;
    }
    bool exact(U n) const noexcept { return checked && here == n && !direct && !elsewhere && !denied; }
};
inline bool sameList(P where, const Span& original) noexcept {
    Span next{};
    return where && load(where, next) && !memcmp(&next, &original, sizeof next);
}
struct Supply {
    U anchor, added, supplier;
    explicit Supply(const Item& x) : anchor(x.sale.anchor), added(x.sku), supplier(x.sale.supplier) {}
    static constexpr U limit = 2048;
    P header = 0, owner = 0;
    Span src{}, rules{};
    std::array<Pair, limit> rows{};
    U extra = 0;
    bool check(P shopRoot) noexcept {
        if (!shopRoot || header || !span(shopRoot + 0x30, rules, 4096) || !rules.count) return false;
        owner = shopRoot + 0x30;
        for (U i = 0; i < rules.count; ++i) {
            const P rec = rules.list + 40 * i;
            U name = 0;
            if (!load(rec, name)) return false;
            if (name != supplier) continue;
            if (header || !span(rec + 8, src, limit) || !src.count ||
                !bytes(src.list, rows.data(), sizeof(Pair) * src.count))
                return false;
            header = rec + 8;
            for (U j = 0; j < src.count; ++j) {
                const U key = rows[j].key;
                if (key == added) return false;
                if (key == anchor) ++extra;
            }
            Span exclude{};
            if (!span(rec + 24, exclude, 4096)) return false;
            for (U j = 0; j < exclude.count; ++j) {
                U id = 0;
                if (!load(exclude.list + j * 8, id) || id == added || id == anchor) return false;
            }
        }
        return header && extra && extra <= 16 && U(src.count) + extra <= limit;
    }
    bool unchanged() const noexcept {
        if (!header || !sameList(owner, rules) || peek<U>(header - 8) != supplier || !sameList(header, src))
            return false;
        std::array<Pair, limit> test{};
        const size_t n = sizeof(Pair) * src.count;
        return bytes(src.list, test.data(), n) && !memcmp(rows.data(), test.data(), n);
    }
    bool prepare(Pair* dest, U n) const noexcept {
        if (!dest || !header || !extra || n != U(src.count) + extra || n > limit || P(dest) == src.list)
            return false;
        U w = 0;
        for (U j = 0; j < src.count; ++j) {
            if (w >= n) return false;
            dest[w++] = rows[j];
            if (rows[j].key == anchor) {
                if (w >= n) return false;
                dest[w++] = {added, rows[j].tag};
            }
        }
        return w == n;
    }
};
// Publish a verified copy, keeping the previous header for rollback.
struct Receipt {
    U supplier = 0;
    P header = 0, owner = 0;
    Span old{}, fresh{}, rules{};
    bool matches() const noexcept {
        return header && sameList(owner, rules) && peek<U>(header - 8) == supplier && sameList(header, fresh);
    }
    bool publish(const Supply& s, Pair* prepared) noexcept {
        const U count = U(s.src.count) + s.extra;
        if (header || !prepared || !s.header || (s.header & 7) || !s.unchanged() || !writable(s.header, 16) ||
            !writable(P(prepared), count * sizeof(Pair)) || !s.prepare(prepared, count))
            return false;
        supplier = s.supplier;
        owner = s.owner;
        rules = s.rules;
        header = s.header;
        old = s.src;
        fresh = old;
        fresh.list = P(prepared);
        fresh.count = W(count);
        if (fresh.capacity) fresh.capacity = fresh.count;
        if (!s.unchanged()) {
            header = 0;
            return false;
        }
        if (InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(header), LONG64(fresh.list),
                                         LONG64(old.list)) != LONG64(old.list)) {
            header = 0;
            return false;
        }
        auto* n = reinterpret_cast<volatile LONG*>(header + 8);
        const LONG expected = field<LONG>(&old, 8);
        if (InterlockedCompareExchange(n, field<LONG>(&fresh, 8), expected) != expected) {
            InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(header), LONG64(old.list),
                                         LONG64(fresh.list));
            header = 0;
            return false;
        }
        return matches();
    }
};
} // namespace vf::win
