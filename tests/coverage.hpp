// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "retail_fixture.hpp"

namespace coverage {
using namespace mock;
using T = TorsoCoverage;
// Synthetic maps. No retail geometry, mask data or child records are needed.
struct FamilyFixture {
    static constexpr U foundation = 0x55555555;
    T::Zone zones[2][3]{};
    T::Alternate extra[2][3]{};
    U nested[2][3][2]{};
    std::function<void(U)> corrupt;
    explicit FamilyFixture(Sim& s, bool multi) {
        const auto layer = multi ? 0xe067789fu : 0x1b3e549cu;
        for (U j = 0; j < 3; ++j)
            s.entries[j].layer = layer;
        s.add(foundation, 0, 0, 91);
        s.entries[2].parent = foundation;
        auto& root = s.entries[4];
        root.layer = multi ? layer : 0xa997270cu;
        root.palette = 0;
        std::fill_n(root.tint, 3, B(255));
        for (U j = 0; j < 2; ++j) {
            for (auto k : {2, 4})
                put(&s.states[k][j], 0x58, B(1));
            auto& p = s.states[4][j];
            auto& z = zones[j];
            z[0] = {multi ? T::other : T::torso, {1, 2}};
            z[1] = {T::lower, {3, 4}};
            z[2] = {T::torso, {5, 6}};
            z[multi ? 2 : 0].bits[31] = B(66 + j);
            put(&p, T::primary, list(z, multi ? 3 : 1));
            if (multi) {
                for (U i = 0; i < 3; ++i) {
                    constexpr U keys[]{T::other, T::torso, 0xe0622b84};
                    nested[j][i][0] = 100 * j + i;
                    extra[j][i] = {keys[i], 0, 1, {}, list(nested[j][i], i == 2 ? 1 : 2)};
                }
                put(&p, T::secondary, list(extra[j], 3));
            }
        }
        auto& part = s.states[4][0];
        part.assetCount = part.assetMax = 1;
        s.maps[4][0] = {0x66, P(&s.objects[4][0])};
        part.assets = P(&s.maps[4][0]);
        // Simulate the game's deep copies. Only this fixture defines an
        // opaque child value as a U. The actual host must never infer that.
        s.afterCopy = [&](U index) {
            auto duplicate = [&](Span input, size_t width) {
                auto* out = s.allocate(input.count * width);
                CHECK(out && bytes(input.list, out, input.count * width));
                input.list = P(out);
                input.capacity = 16;
                return input;
            };
            for (U j = 0; j < s.entries[index].n; ++j) {
                auto& p = s.states[index][j];
                const auto mask = field<Span>(&p, T::primary);
                if (mask.count) put(&p, T::primary, duplicate(mask, sizeof(T::Zone)));
                const auto alt = field<Span>(&p, T::secondary);
                if (!alt.count) continue;
                auto dest = duplicate(alt, sizeof(T::Alternate));
                auto* rows = reinterpret_cast<T::Alternate*>(dest.list);
                for (W i = 0; i < dest.count; ++i) {
                    rows[i].children = duplicate(rows[i].children, sizeof(U));
                    // Copying a live fit writes only the first byte at +8.
                    // The padding can differ across rows and boots.
                    memset(rows[i].reserved, i == 0 ? 0xff : 0x36, sizeof rows[i].reserved);
                }
                put(&p, T::secondary, dest);
            }
            if (corrupt) corrupt(index);
        };
    }
};
inline std::string covered(const std::string& id, const std::string& source) {
    return replace(product(id, source), "\"name\"", "\"coverage\":\"preserve_torso\",\"name\"");
}
inline void exercise() {
    Workspace w;
    const auto dir = w.path / "sample.dunes";
    assets(dir);
    write(dir / "wardrobe.json", pack(covered("veil", mesh) + "," + covered("lace", material) + "," +
                                      covered("mist", tinted) + "," + product("regular", mesh)));
    const auto p = readPack(dir);
    for (bool multi : {false, true}) {
        for (int run = 0; run < 2; ++run) {
            Sim s(w.path / (multi ? "multi" : "simple") / "plugins");
            FamilyFixture f(s, multi);
            const auto leaf = s.entries[1], style = s.entries[2], root = s.entries[4];
            // All three products share the same template, even on a restart.
            Product a(s, p), b(s, p, 1), c(s, p, 2), d(s, p, 3);
            for (auto* product : {&a, &b, &c}) {
                product->listed();
                const auto ids = coverageIds(product->x);
                const auto* r = s.find(ids[0]);
                const auto* m = s.find(ids[1]);
                const auto* item = s.find(product->x.sku);
                CHECK(r && m && item && !r->parent && m->parent == r->id && item->parent == m->id);
                CHECK(r->layer == root.layer && m->layer == style.layer && item->layer == leaf.layer);
                for (U j = 0; j < 2; ++j) {
                    const auto rp = peek<Part>(r->parts + j * stride);
                    const auto mp = peek<Part>(m->parts + j * stride);
                    const auto sale = peek<Part>(item->parts + j * stride);
                    const auto shape = product == &b ? Q(91 + j) : s.models.ids().at("vf_sample_dunes_dune");
                    CHECK(rp.drawable == shape && mp.drawable == shape && sale.drawable == shape);
                    CHECK(sale.material == (product == &a ? 302u : 300u) && sale.normal == 202);
                    const auto map = field<Span>(&rp, T::primary);
                    const auto* z = reinterpret_cast<const T::Zone*>(map.list);
                    const auto idx = multi ? 2 : 0;
                    CHECK(map.count == idx + 1 && z[idx] == T::Zone{T::torso, {}});
                    CHECK(f.zones[j][idx].bits[31] == B(66 + j));
                    if (multi) {
                        CHECK(z[0] == f.zones[j][0] && z[1] == f.zones[j][1]);
                        const auto span = field<Span>(&rp, T::secondary);
                        auto row = reinterpret_cast<const T::Alternate*>(span.list);
                        CHECK(span.count == 3 && row != f.extra[j]);
                        for (U i = 0; i < 3; ++i) {
                            CHECK(row[i].enabled == 1 && row[i].reserved[0] != f.extra[j][i].reserved[0]);
                            CHECK(row[i].children.list != P(f.nested[j][i]));
                            CHECK(peek<U>(row[i].children.list) == 100 * j + i);
                        }
                    }
                }
                for (Id id : ids) {
                    s.absent(id);
                    CHECK(!cash(s.base, id) && !Preload::read(s.recordPath()).mapped.count(id));
                }
            }
            d.listed();
            CHECK(s.find(d.x.sku)->parent == leaf.parent);
            CHECK(s.inserts() == 10 && s.registers() == 4 && s.preloads() == (run ? 0u : 4u));
            CHECK(!memcmp(&s.entries[1], &leaf, sizeof leaf) &&
                  !memcmp(&s.entries[2], &style, sizeof style) && !memcmp(&s.entries[4], &root, sizeof root));
            for (auto* product : {&a, &b, &c, &d})
                s.verify(product->x);
            auto* privateRoot = s.find(coverageIds(c.x)[0]);
            auto span = field<Span>(reinterpret_cast<Part*>(privateRoot->parts), T::primary);
            reinterpret_cast<T::Zone*>(span.list)[0].bits[31] ^= 1;
            c.tick();
            CHECK(c.phase() == Phase::failed);
            s.absent(c.x.sku);
            s.verify(a.x);
            s.verify(b.x);
            s.verify(d.x);
            d.stop();
            c.stop();
            b.stop();
            a.stop();
            s.verifyOriginals();
        }
    }
    // Match the single-state inventories of a shrug and a dress. The dress
    // has no root links and one style link. The shrug has two style links.
    for (bool multi : {false, true}) {
        Sim s(w.path / (multi ? "dress" : "shrug") / "plugins");
        FamilyFixture f(s, multi);
        for (auto k : {2, 4})
            s.entries[k].n = s.entries[k].limit = 1;
        s.states[4][0].palette = 123;
        auto& style = s.states[2][0];
        style.assetCount = style.assetMax = multi ? 1 : 2;
        style.assets = P(&s.maps[2][0]);
        s.maps[2][0] = {0x88, P(&s.objects[2][0])};
        if (multi) {
            s.states[4][0].assets = 0;
            s.states[4][0].assetCount = s.states[4][0].assetMax = 0;
        } else {
            // Complete the second attachment in the synthetic engine.
            f.corrupt = [&](U index) {
                if (index >= 6) s.maps[index][1] = {s.maps[2][1].key, P(&s.objects[index][1])};
            };
        }
        Product a(s, p, 1);
        a.listed();
        s.verify(a.x);
        CHECK(s.inserts() == 3 && s.preloads() == 1 && s.registers() == 1);
        CHECK(s.states[5][0].palette == 123 && s.states[7][0].assetCount == style.assetCount);
        if (!multi) {
            s.maps[7][1].object = s.maps[6][0].object;
            a.tick();
            CHECK(a.phase() == Phase::failed);
            s.absent(a.x.sku);
        }
        a.stop();
        s.verifyOriginals();
    }
    for (U fault = 0; fault <= 31; ++fault) {
        Sim s(w.path / std::to_string(fault) / "plugins");
        FamilyFixture f(s, true);
        Product a(s, p);
        const auto ids = coverageIds(a.x);
        switch (fault) {
        case 0:
            f.zones[1][2].layer = 0x77777777;
            break;
        case 1:
            f.zones[0][0].layer = T::torso;
            break;
        case 2:
            put(&s.states[4][1], T::primary, Span{});
            break;
        case 3:
            f.extra[1][2].enabled = 0;
            break;
        case 4:
            f.extra[1][0].children.count = 1;
            break;
        case 5:
            put(&s.states[2][1], T::primary, list(f.zones[1], 3));
            break;
        case 6:
            s.add(ids[0], 0, 0, 0);
            break;
        case 7:
            write(s.recordPath(), "KIT " + code(ids[1]) + "\n");
            break;
        case 8:
            for (auto k : {0, 1, 2, 4})
                s.entries[k].layer = 0x917311a8;
            break;
        case 9:
            ++s.states[4][1].state;
            break;
        case 10:
            s.entries[2].parent = 0;
            break;
        case 11:
            s.fault = Fault::aliasMap;
            break;
        case 12:
            s.fault = Fault::aliasObject;
            break;
        case 13:
            s.fault = Fault::alias;
            break;
        case 22:
            f.extra[1][1].children.list = s.base;
            break; // Reserved and unreadable.
        case 23:
            s.maps[4][0].object = s.base;
            break;
        case 24:
            s.entries[2].limit = 1;
            break;
        case 29:
            reinterpret_cast<Menu*>(s.retail.list.list)[0].key = ids[0];
            break;
        case 30:
            reinterpret_cast<Menu*>(s.home.list.list)[0].key = ids[1];
            break;
        case 31:
            reinterpret_cast<Pair*>(s.rules[1].yes.list)[0].key = ids[0];
            break;
        case 25:
            while (s.count < 13)
                s.add(0x70000000 + s.count, 0, 0, 0);
            break;
        default:
            f.corrupt = [&](U index) {
                if (index == 5) {
                    auto& part = s.states[index][1];
                    auto zones = reinterpret_cast<T::Zone*>(field<Span>(&part, T::primary).list);
                    auto alt = reinterpret_cast<T::Alternate*>(field<Span>(&part, T::secondary).list);
                    switch (fault) {
                    case 14:
                        T::bind(part, T::primary, P(f.zones[1]));
                        break;
                    case 15:
                        ++zones[1].bits[0];
                        break;
                    case 16:
                        ++alt[0].enabled;
                        break;
                    case 17:
                        alt[2].children = f.extra[1][2].children;
                        break;
                    case 18:
                        alt[1].children = alt[0].children;
                        break;
                    case 19:
                        --alt[1].children.count;
                        break;
                    case 26:
                        alt[2].children.list = s.base;
                        break;
                    case 27:
                        s.maps[index][0].object = s.base;
                        break;
                    case 28:
                        ++f.zones[1][2].bits[3];
                        break;
                    }
                }
                if (index == 6 && fault == 20) s.states[index][1].assets = s.states[2][1].assets;
                if (index == 7 && fault == 21) s.states[index][1].assets = s.states[6][1].assets;
            };
        }
        a.run();
        CHECK(a.phase() == Phase::failed && !s.preloads() && !s.registers());
        if (fault <= 10 || (fault >= 22 && fault <= 25) || fault >= 29)
            CHECK(!s.inserts() && !s.stream.binds);
        s.absent(a.x.sku);
        a.stop();
        s.verifyOriginals();
    }
}
} // namespace coverage
