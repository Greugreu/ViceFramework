// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "store.hpp"
#include <memory>

namespace vf::win {
// The kit's root supplies the visibility map. Changing only the purchased
// finish leaves the inherited map in force. Stage the root and style under
// private IDs and let the existing kit service copy each row before use.
struct TorsoCoverage {
    struct Zone {
        U layer;
        B bits[32];
        bool operator==(const Zone&) const = default;
    };
    struct Alternate {
        U layer, pad;
        // The game assigns one byte when it copies the enabled flag.
        // The remaining bytes before the child list vary by allocation.
        B enabled, reserved[7];
        Span children;
    };
    struct Link {
        Q tag;
        P object;
    };
    static_assert(sizeof(Zone) == 36 && sizeof(Alternate) == 32 && sizeof(Link) == 16);
    static_assert(offsetof(Alternate, enabled) == 8 && offsetof(Alternate, children) == 16);
    static_assert(offsetof(Part, tail) == 0x44 && sizeof(Part) == 0xb8);
    static constexpr size_t primary = 0x60, secondary = 0x78, maxLinks = 4;
    static constexpr U torso = 0xb4d9d470, lower = 0x9583343f, other = 0x397a7c2f;
    static bool empty(Span s) noexcept { return !s.count && !s.capacity && !s.list; }
    static bool valid(Span s, size_t width, W count) noexcept {
        return s.count == count && s.capacity >= count && s.capacity <= 64 && !(s.list & 3) &&
               sensible(s.list, width * count);
    }
    static bool children(Span s, W count) noexcept {
        // There is no verified element layout. Probe only the minimum
        // readable size without interpreting or editing a child value.
        B probe[2]{};
        return count <= sizeof probe && valid(s, 1, count) && bytes(s.list, probe, count);
    }
    static void bind(Part& p, size_t offset, P data) noexcept {
        // Keep counts, flags and unrelated fit properties unchanged.
        memcpy(reinterpret_cast<B*>(&p) + offset, &data, sizeof data);
    }
    struct Maps {
        std::array<Zone, 3> saved{}, visible{};
        std::array<Alternate, 3> alternate{};
        bool prepare(const Part& input, Part& output) noexcept {
            const Span masks = field<Span>(&input, primary), extra = field<Span>(&input, secondary);
            if (!masks.count || masks.count > saved.size() || masks.capacity != masks.count ||
                !valid(masks, sizeof(Zone), masks.count) ||
                !bytes(masks.list, saved.data(), masks.count * sizeof(Zone)))
                return false;
            visible = saved;
            bool found = false;
            for (W i = 0; i < masks.count; ++i) {
                for (W j = 0; j < i; ++j)
                    if (saved[j].layer == saved[i].layer) return false;
                if (saved[i].layer == torso) {
                    visible[i] = {torso, {}};
                    found = true;
                } else if (saved[i].layer != lower && saved[i].layer != other)
                    return false;
            }
            if (!found) return false;
            bind(output, primary, P(visible.data()));
            if (empty(extra)) return true;

            // Preserve the measured three-row alternate map. Its child
            // values are opaque to us. Only the engine copies those lists.
            if (masks.count != 3 || extra.capacity != 3 || !valid(extra, sizeof(Alternate), 3) ||
                !bytes(extra.list, alternate.data(), sizeof alternate))
                return false;
            constexpr U layers[]{other, torso, 0xe0622b84};
            constexpr W counts[]{2, 2, 1};
            for (W j = 0; j < 3; ++j) {
                const auto& row = alternate[j];
                if (row.layer != layers[j] || row.enabled != 1 || row.children.capacity != counts[j] ||
                    !children(row.children, counts[j]))
                    return false;
            }
            bind(output, secondary, P(alternate.data()));
            return true;
        }
        bool unchanged(const Part& part) const noexcept {
            const Span masks = field<Span>(&part, primary), extra = field<Span>(&part, secondary);
            std::array<Zone, 3> z{};
            std::array<Alternate, 3> a{};
            return masks.count <= z.size() && bytes(masks.list, z.data(), masks.count * sizeof(Zone)) &&
                   z == saved &&
                   (empty(extra) ||
                    (bytes(extra.list, a.data(), sizeof a) && !memcmp(a.data(), alternate.data(), sizeof a)));
        }
    };
    struct Support {
        Kit stock{}, staged{};
        std::array<std::array<Link, maxLinks>, maxParts> links{};
        bool prepare(U id, U parent) noexcept {
            if (stock.rec.limit < stock.rec.n) return false;
            staged = stock;
            auto& rec = staged.rec;
            rec.id = id;
            rec.parent = parent;
            rec.parts = P(staged.parts.data());
            rec.limit = rec.n;
            for (U j = 0; j < rec.n; ++j) {
                auto& p = staged.parts[j];
                if (field<B>(&p, 0x58) != 1 || p.assetCount > p.assetMax || p.assetCount > maxLinks)
                    return false;
                if (p.assetCount && !bytes(p.assets, links[j].data(), p.assetCount * sizeof(Link)))
                    return false;
                Q probe{};
                for (W k = 0; k < p.assetCount; ++k)
                    if (!load(links[j][k].object, probe)) return false;
                p.assets = p.assetCount ? P(links[j].data()) : 0;
                p.assetMax = p.assetCount;
            }
            return true;
        }
        bool unchanged(const Book& b) const noexcept {
            Kit live{};
            if (!b.read(stock.rec.id, live) || memcmp(&live.rec, &stock.rec, sizeof(Record)) ||
                memcmp(live.parts.data(), stock.parts.data(), stock.rec.n * stride))
                return false;
            for (U j = 0; j < live.rec.n; ++j) {
                const auto& p = live.parts[j];
                const size_t n = p.assetCount * sizeof(Link);
                Link check[maxLinks]{};
                if (n && (!bytes(p.assets, check, n) || memcmp(check, links[j].data(), n))) return false;
            }
            return true;
        }
    };
    Support root{}, style{};
    std::array<Maps, maxParts> maps{};

    void prepare(const Book& b, const Item& x, const Kit& cut, const Record& ancestor, Record& leaf) {
        const auto ids = coverageIds(x);
        P occupied{};
        for (U id : ids)
            need(id && id != UINT32_MAX && id != 0xcd85e7ccu && ids[0] != ids[1] && id != leaf.id &&
                     id != x.sale.anchor && id != x.donor && b.locate(id, occupied) == Book::missing,
                 "private coverage kit ID unavailable");
        need(b.count + 3 < b.groups * 16, "no room for private coverage kits");
        style.stock = cut;
        need(b.read(ancestor.id, root.stock) && !memcmp(&root.stock.rec, &ancestor, sizeof ancestor) &&
                 root.prepare(ids[0], 0) && style.prepare(ids[1], ids[0]),
             "inaccessible coverage support record");
        for (U j = 0; j < cut.rec.n; ++j) {
            const auto& p = cut.parts[j];
            need(empty(field<Span>(&p, primary)) && empty(field<Span>(&p, secondary)) &&
                     maps[j].prepare(root.stock.parts[j], root.staged.parts[j]),
                 "unsupported template coverage map");
        }
        leaf.parent = ids[1];
    }
    bool unchanged(const Book& b) const noexcept {
        if (!root.unchanged(b) || !style.unchanged(b)) return false;
        for (U j = 0; j < root.stock.rec.n; ++j)
            if (!maps[j].unchanged(root.stock.parts[j])) return false;
        return true;
    }

    // Check independent arrays across the whole chain, including different
    // fitting states. Distinct start pointers can still overlap.
    struct Ownership {
        struct Range {
            P first, end;
        };
        // Per state: two stock and three installed link lists with up to
        // four objects each, plus two sets of five visibility allocations.
        std::array<Range, 10 + 35 * maxParts> ranges{};
        size_t used = 0;
        bool remember(P data, size_t length, bool copy = false) noexcept {
            if (!sensible(data, length) || used == ranges.size()) return false;
            if (copy) {
                for (size_t j = 0; j < used; ++j)
                    if (data < ranges[j].end && data + length > ranges[j].first) return false;
            }
            ranges[used++] = {data, data + length};
            return true;
        }
        bool borrow(const Support& support) noexcept {
            const auto& original = support.stock;
            if (!remember(original.rec.parts, original.rec.n * stride)) return false;
            for (U j = 0; j < original.rec.n; ++j) {
                const auto& p = original.parts[j];
                if (!p.assetCount) continue;
                if (!remember(p.assets, p.assetCount * sizeof(Link))) return false;
                for (W k = 0; k < p.assetCount; ++k)
                    if (!remember(support.links[j][k].object, 8)) return false;
            }
            return true;
        }
    };
    bool verifyMaps(const Part& p, U j, Ownership& memory) const noexcept {
        const auto& source = root.stock.parts[j];
        const Span masks = field<Span>(&p, primary), extra = field<Span>(&p, secondary);
        const W count = field<Span>(&source, primary).count;
        std::array<Zone, 3> copied{};
        if (!valid(masks, sizeof(Zone), count) || !memory.remember(masks.list, count * sizeof(Zone), true) ||
            !bytes(masks.list, copied.data(), count * sizeof(Zone)) || copied != maps[j].visible)
            return false;
        if (empty(field<Span>(&source, secondary))) return empty(extra);
        std::array<Alternate, 3> rows{};
        if (!valid(extra, sizeof(Alternate), 3) || !memory.remember(extra.list, sizeof rows, true) ||
            !bytes(extra.list, rows.data(), sizeof rows))
            return false;
        for (size_t i = 0; i < rows.size(); ++i) {
            const auto& a = rows[i];
            const auto& expected = maps[j].alternate[i];
            if (a.layer != expected.layer || a.enabled != expected.enabled ||
                !children(a.children, expected.children.count) ||
                !memory.remember(a.children.list, a.children.count, true))
                return false;
        }
        return true;
    }
    bool copied(const Book& b, const Record& row, Ownership& memory, bool isRoot) const noexcept {
        Kit k{};
        if (!b.read(row.id, k)) return false;
        const auto& r = k.rec;
        if (r.parent != row.parent || r.layer != row.layer || r.flag != row.flag || r.preset != row.preset ||
            r.palette != row.palette || memcmp(r.tint, row.tint, sizeof r.tint) || r.n != row.n ||
            r.n > r.limit || !memory.remember(r.parts, r.n * stride, true))
            return false;
        const auto* staged = reinterpret_cast<const Part*>(row.parts);
        for (U j = 0; j < r.n; ++j) {
            const auto& p = k.parts[j];
            const auto& a = staged[j];
            if (a.state != p.state || a.flags != p.flags || a.drawable != p.drawable ||
                a.colour != p.colour || a.normal != p.normal || a.material != p.material ||
                a.palette != p.palette || B(p.aux) > 1 || field<B>(&p, 0x58) != 1 ||
                p.assetCount != a.assetCount || p.assetCount > p.assetMax || p.assetCount > maxLinks)
                return false;
            if (isRoot) {
                if (!verifyMaps(p, j, memory)) return false;
            } else if (!empty(field<Span>(&p, primary)) || !empty(field<Span>(&p, secondary)))
                return false;
            if (!p.assetCount) {
                if (p.assets || p.assetMax) return false;
                continue;
            }
            if (!memory.remember(p.assets, p.assetCount * sizeof(Link), true)) return false;
            for (W i = 0; i < p.assetCount; ++i) {
                Link ref{}, installed{};
                Q probe{};
                if (!load(a.assets + i * sizeof(Link), ref) ||
                    !load(p.assets + i * sizeof(Link), installed) || U(ref.tag) != U(installed.tag) ||
                    !memory.remember(installed.object, sizeof probe, true) || !load(installed.object, probe))
                    return false;
            }
        }
        return true;
    }
    bool verify(const Book& b, const Record& leaf, U inserted, P owner, size_t length) const noexcept {
        Ownership memory{};
        if (!unchanged(b) || !memory.remember(P(this), sizeof *this) || !memory.remember(owner, length) ||
            !memory.borrow(root) || !memory.borrow(style))
            return false;
        for (U j = 0; j < root.stock.rec.n; ++j) {
            const auto& p = root.stock.parts[j];
            const Span masks = field<Span>(&p, primary), extra = field<Span>(&p, secondary);
            if (!memory.remember(masks.list, masks.count * sizeof(Zone))) return false;
            if (empty(extra)) continue;
            if (!memory.remember(extra.list, extra.count * sizeof(Alternate))) return false;
            for (const auto& a : maps[j].alternate)
                if (!memory.remember(a.children.list, a.children.count)) return false;
        }
        return copied(b, root.staged.rec, memory, true) &&
               (inserted < 2 || copied(b, style.staged.rec, memory, false)) &&
               (inserted < 3 || copied(b, leaf, memory, false));
    }
};
} // namespace vf::win
