// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "surface.hpp"

namespace vf::win::fitting {
constexpr U shrugId = 0x2ee664f4, shirtSlot = 0x1b3e549c, innerTopSlot = 0xa997270c, skirts = 0xa0e3ab7f;
constexpr U tankId = 0xe0e0ab92, cropId = 0x3d676b95, shortsId = 0x7010264d;
constexpr U tankLayer = 0x3f50f104, cropLayer = 0xb7174333, shortsLayer = 0x917311a8;
constexpr U meshLayer = 0x34596ce1, lowerLayer = 0x768bc00a, stockLower = 0x41102f7b;
// Multiple shop finishes can use a single draw resource. Its layout and
// component counts are still checked separately for every distance.
constexpr U family(U key) noexcept {
    switch (key) {
    case shrugId:
    case 0xcbc49eb2:
    case 0xdb0a3d3d:
    case 0xe6205369:
        return shrugId;
    case 0x27b83944:
    case 0x369e5710:
    case 0x42606fb8:
    case 0x4365f09f:
    case 0x52b09050:
    case 0x6627373d:
    case 0x8bce0286:
    case 0x9e8a50fc:
    case 0x9f20292a:
    case 0xa76cb8ab:
    case 0xadc24cf8:
    case 0xb5efd5b1:
    case 0xb718d91b:
    case 0xc4d5737c:
    case 0xc9667db6:
    case 0xd2240e19:
    case 0xebbac146:
    case 0xfc7c62c9:
        return tankId;
    case 0xc0af643d:
    case 0xd39a8edc:
        return cropId;
    case 0x1b72fd10:
    case 0xee2ca284:
        return shortsId;
    default:
        return key;
    }
}
constexpr bool tailoredCut(U key) noexcept {
    const U f = family(key);
    return f == tankId || f == cropId || f == shortsId;
}
constexpr bool net(U key) noexcept {
    return key == 0x0fc8e536 || key == 0x32682a74 || key == 0x821f49e1 || key == 0x93dded5e;
}
constexpr U outerLayer(U key) noexcept {
    key = family(key);
    return key == shrugId    ? shirtSlot
           : key == tankId   ? tankLayer
           : key == cropId   ? cropLayer
           : key == shortsId ? shortsLayer
           : net(key)        ? meshLayer
                             : 0;
}
// Nine triangle finishes share the same high-motion cut.
constexpr bool ribbonTie(U inner) noexcept {
    switch (inner) {
    case 0x4e62e0fc:
    case 0x84054c40:
    case 0x76d331dc:
    case 0x9319ea69:
    case 0x31d5a7e2:
    case 0xc8e155f7:
    case 0x2f87aada:
    case 0xae6120f7:
    case 0x65540ede:
        return true;
    default:
        return false;
    }
}
constexpr bool clasped(U inner) noexcept {
    switch (inner) {
    case 0x4dceeff5:
    case 0x28cd25e2:
    case 0xe784a35e:
    case 0xb5623f1a:
    case 0x209e9595:
    case 0x36f8c249:
        return true;
    default:
        return false;
    }
}
constexpr drape::Settings clearance(bool lower, U inner) noexcept {
    drape::Settings cfg{};
    if (lower)
        cfg.zone = drape::Zone::lower;
    else if (ribbonTie(inner)) {
        cfg.limit = 11.5;
        cfg.spread = 35.;
    }
    return cfg;
}
constexpr bool fixedDrape(U outer, U inner) noexcept {
    // Do not inflate shorts around hanging ties or move the front knot
    // of a cropped tank that was already verified with a fitted bra.
    return family(outer) == shortsId || (family(outer) == tankId && (!inner || clasped(inner)));
}
constexpr drape::Settings pairSettings(U outer, U inner) noexcept {
    drape::Settings cfg{};
    const bool ribbon = ribbonTie(inner);
    const bool open = family(outer) == shrugId || net(outer);
    cfg.frontOnly = !open;
    cfg.margin = open ? 3.1 : 2.2;
    cfg.motion = ribbon ? 3.8 : 2.8;
    cfg.limit = open ? 11.5 : 7.;
    cfg.spread = open ? 35. : 42.;
    cfg.soften = open ? 14. : 20.;
    return cfg;
}
constexpr bool band(U key) noexcept {
    return key == 0x28d00594 || key == 0x244dfc90 || key == 0x0c774cdf || key == 0x1e997123 ||
           key == 0x9f9df32e || key == 0x83113a15 || key == 0x3b0d2a0e || key == 0x555f5eb2;
}
// Each row describes a verified draw section at a single distance.
// Only fingerprints and trim counts are stored here. A missing triangle
// count for the crop means the topology and vertex count identify it.
struct Panel {
    Signature sig;
    U section, groups, points, triangles;
};
inline constexpr Panel tankPanels[] = {
    {{3633, 4242, 0xa6ad7a06b065fe9dull, 0x368937622bdb3092ull}, 0, 4, 848, 720},
    {{2514, 2746, 0xc38ba17e29d90a93ull, 0x300a69bad0a5b11cull}, 0, 2, 368, 254},
    {{1261, 1294, 0xcd515ed9624b33e7ull, 0x8ea652457f8dcd58ull}, 0, 2, 233, 144},
    {{632, 647, 0x15fb07397c4e7bbeull, 0xe2f2fc56ad48d590ull}, 0, 2, 117, 60},
};
inline constexpr Panel cropPanels[] = {
    {{4932, 6756, 0xc3304b92a404fb57ull, 0x892b1d56b0c99b72ull}, 0, 2, 192, 0},
    {{3486, 4394, 0x9e7f6e3765edeaadull, 0xad2bc9e4fd9ef58full}, 0, 2, 128, 0},
    {{1591, 2064, 0x9879639b155ff80bull, 0x686456ec23108c80ull}, 0, 2, 101, 0},
    {{807, 1033, 0xc044ed86793c4bddull, 0x95c4cc9e73a937ccull}, 0, 2, 91, 0},
};
inline constexpr Panel openPanels[] = {
    {{4196, 3845, 0x94bb042d8b72cbd5ull, 0xe1a59382628b3b20ull}, 1, 7, 516, 554},
    {{3436, 2913, 0x57b9303e88fe97a7ull, 0xe2e4e438d271e7d6ull}, 1, 7, 933, 735},
    {{1714, 1240, 0xa90118e163b8aab3ull, 0x9324cb148d7cdbfdull}, 1, 7, 747, 559},
    {{1177, 745, 0xe72abb05c4e24370ull, 0xf9ee199e9cd9a847ull}, 0, 7, 603, 385},
};
inline constexpr Panel hardwarePanels[] = {
    {{988, 1322, 0x4fb29eded75b6030ull, 0x9e1713abf23c853cull}, 2, 6, 701, 1016},
};
inline constexpr Panel meshEdgesPanels[] = {
    {{1270, 1528, 0x7e81cb22dc97bd98ull, 0xa0eda219af40e511ull}, 0, 0, 0, 0},
    {{850, 930, 0x046defe17918d004ull, 0xc26bb9f750747a3cull}, 0, 0, 0, 0},
    {{418, 391, 0xc8cbba6fcab00fd4ull, 0xa386d3992dd05dd9ull}, 0, 0, 0, 0},
    {{306, 244, 0xbd7ae8521bb488edull, 0x831653353de23eebull}, 0, 0, 0, 0},
};
inline constexpr Panel meshFabricPanels[] = {
    {{5072, 7504, 0x5188926570325453ull, 0x2e4077cccdc95916ull}, 1, 0, 0, 0},
    {{3980, 5228, 0x04863b8da54d5f01ull, 0x81919e566b5dd67dull}, 1, 0, 0, 0},
    {{2139, 2482, 0x856c036653a1b077ull, 0xbd73581d308578e1ull}, 1, 0, 0, 0},
    {{942, 922, 0x4f2a9675ceca7059ull, 0xda8e6b6418aada98ull}, 1, 0, 0, 0},
};
struct Layout {
    Panel panels[2]{};
    U count{};
    bool select(U key, U cut) noexcept {
        *this = {};
        key = family(key);
        if (cut >= std::size(cuts)) return false;
        if (key == shrugId)
            panels[count++] = {shrug[cut], 0, 0, 0, 0};
        else if (key == tankId)
            panels[count++] = tankPanels[cut];
        else if (key == cropId)
            panels[count++] = cropPanels[cut];
        else if (key == shortsId) {
            panels[count++] = openPanels[cut];
            if (!cut) panels[count++] = hardwarePanels[0];
        } else if (net(key)) {
            panels[count++] = meshEdgesPanels[cut];
            panels[count++] = meshFabricPanels[cut];
        }
        return count != 0;
    }
};
// Connect faces across duplicated UV seams in bind space. Keeping the
// tested components whole avoids pulling a thin strap or buckle into a
// long triangle when bones move. No change to how the remaining parts skin.
struct Islands {
    std::vector<U> parent;
    std::vector<drape::Box> boxes;
    U root(U i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    }
    void join(U a, U b) {
        a = root(a);
        b = root(b);
        parent[std::max(a, b)] = std::min(a, b);
    }
    bool scan(const Surface& mesh) {
        if (!mesh.valid()) return false;
        const U n = U(mesh.points.size());
        parent.resize(n);
        boxes.assign(n, {});
        for (U i = 0; i < n; ++i)
            parent[i] = i;
        std::vector<B> used(n);
        for (auto f : mesh.faces) {
            join(f[0], f[1]);
            join(f[0], f[2]);
            for (auto i : f)
                used[i] = 1;
        }
        using Key = std::array<int, 3>;
        std::vector<std::pair<Key, U>> seams;
        seams.reserve(n);
        for (U i = 0; i < n; ++i)
            if (used[i]) {
                const auto v = mesh.points[i];
                seams.push_back({{int(std::nearbyint(v.x * 100)), int(std::nearbyint(v.y * 100)),
                                  int(std::nearbyint(v.z * 100))},
                                 i});
            }
        std::sort(seams.begin(), seams.end());
        for (size_t i = 1; i < seams.size(); ++i)
            if (seams[i].first == seams[i - 1].first) join(seams[i].second, seams[i - 1].second);
        for (U i = 0; i < n; ++i)
            if (used[i]) boxes[root(i)].add(mesh.points[i]);
        return true;
    }
    static bool trim(U id, const drape::Box& box) noexcept {
        id = family(id);
        const auto a = box.lo, b = box.hi;
        if (a.x > b.x) return false;
        const bool side = a.x > 82 || b.x < -82;
        if (id == tankId) return side && a.z > 226 && b.z < 460;
        if (id == cropId) return side && a.z > 350 && b.z < 460;
        if (id != shortsId) return false;
        const bool ties = side && a.y > -105 && b.y < -10 && a.z > -78 && b.z < 82;
        const bool insert = a.x < -110 && b.x > 110 && a.y > -135 && b.y < 30 && a.z > -85 && b.z < 90;
        return ties || insert;
    }
    bool select(const Surface& mesh, U id, const Panel& expected, std::vector<B>& omit) {
        if (!expected.groups || !scan(mesh)) return false;
        std::vector<B> hidden(parent.size());
        U groups = 0, n = 0, triangles = 0;
        for (U i = 0; i < parent.size(); ++i)
            if (i == root(i) && trim(id, boxes[i])) {
                hidden[i] = 1;
                ++groups;
            }
        if (groups != expected.groups) return false;
        for (U i = 0; i < parent.size(); ++i)
            n += hidden[root(i)];
        if (n != expected.points) return false;
        omit.clear();
        omit.reserve(mesh.faces.size());
        for (auto f : mesh.faces) {
            const B skip = hidden[root(f[0])];
            omit.push_back(skip);
            triangles += skip;
        }
        return triangles && triangles < mesh.faces.size() &&
               (!expected.triangles || triangles == expected.triangles);
    }
};
// A known, detached bow may fold further than an arbitrary island. These
// fingerprints never supply positions. Actual coverage, displacement and
// motion margins are recomputed from the two selected surfaces.
inline constexpr Signature neckTies[] = {
    {2908, 3186, 0x1f66adda33a5b5bbull, 0x628e285cfba6d73full},
    {2719, 2908, 0x549f3999c71f85baull, 0xd29cf9e1bf32a1d6ull},
    {1633, 1490, 0x4217a9492a232f9aull, 0x8a771f184de1beedull},
    {1363, 1232, 0xa78bdc6350af66aeull, 0x8f1ce2d5e2463c6dull},
};
inline constexpr Signature hipTies[] = {
    {3287, 3888, 0x236f92876d2d9a1full, 0x38b2431cc726c951ull},
    {1794, 2022, 0xdb0e5c6d1f9e15a2ull, 0x9520ef16d1efb6f3ull},
    {844, 681, 0xb9c9ed041b7b3529ull, 0xdd201971b40554feull},
    {400, 259, 0x0e4414b3cbc461b4ull, 0x5e23db1320e070ebull},
};
static_assert(std::size(neckTies) == std::size(cuts) && std::size(hipTies) == std::size(cuts));
enum class Region { cloth, bridge, rear, neck, hip };
inline Region detail(const drape::Box& b, bool bottom) noexcept {
    const V a = b.lo, d = b.hi;
    if (a.x > d.x) return Region::cloth;
    // Whole islands only. Never detach or suppress a tie on a selected item.
    if (bottom) {
        if ((a.x > 111. || d.x < -111.) && d.x - a.x < 82. && a.y > -108. && d.y < 79. && a.z > -155. &&
            d.z < 111.)
            return Region::hip;
    } else {
        if (a.x > -78. && d.x < 78. && a.y > 23. && d.y < 125.) {
            if (a.z > 71. && d.z < 253.) return Region::rear;
            if (a.z > 355. && d.z < 548.) return Region::neck;
        }
        if (a.x > -82. && d.x < 82. && a.x < -36. && d.x > 36. && d.y < -100. && a.z > 201. && d.z < 280. &&
            d.z - a.z < 23.)
            return Region::bridge;
    }
    return Region::cloth;
}
inline drape::Compliance pressure(V p, Region region, bool lower, bool known, bool light) noexcept {
    if (lower) {
        if (region != Region::hip) return {};
        // Project laterally. The waistband and stock shape of the shorts
        // stay fixed even when a ribbon hangs well away from the hips.
        return {{p.x < 0. ? -1. : 1., 0., 0.}, known ? 39. : 17., 5.2};
    }
    if (region == Region::rear || region == Region::neck) return {{0., 1., 0.}, known ? 34. : 16., 5.2};
    if (region == Region::bridge) return {{0., -1., 0.}, known ? 18. : 8., light ? 2.4 : 5.2};
    const double w = drape::upperFront(p);
    if (w < .001) return {};
    // The thin front panel can have almost no quantised headroom.
    // Share pressure with the lining, not the sleeves or neckline.
    return {drape::out(p, drape::Zone::upper), w * (light ? 1.6 : 5.4), w * (light ? .7 : 2.2)};
}
inline bool compliance(const Snapshot& part, bool bottom, bool light, std::vector<drape::Compliance>& pins) {
    const U cut = part.parts.lodLevel;
    if (cut >= std::size(cuts)) return false;
    const bool known = recognised(part, bottom ? hipTies[cut] : neckTies[cut]);
    Islands islands;
    if (!islands.scan(part.mesh)) return false;
    for (U i = 0; i < part.parts.count; ++i) {
        const auto region = detail(islands.boxes[islands.root(i)], bottom);
        pins.push_back(pressure(part.mesh.points[i], region, bottom, known, light));
    }
    return true;
}
// Change only the three local vertex references of a hidden triangle.
// Retain cluster ID, vertex map, all offsets and the original draw size.
inline bool maskedWords(const std::vector<B>& ib, const std::vector<B>& omit,
                        std::vector<geo::Delta>& changes) {
    changes.clear();
    if (ib.size() < 32 || ib.size() % 8 || ib.size() > maxPoints * 8 || omit.empty() ||
        omit.size() > maxFaces || field<U>(ib.data(), 4) != omit.size())
        return false;
    const U count = field<W>(ib.data()), first = 12 + count * 16;
    if (!count || count > 2048 || first + omit.size() * 4 > ib.size()) return false;
    for (U i = 0; i < omit.size(); ++i)
        if (omit[i]) {
            const U offset = first + 4 * i, idx = offset / 8, shift = (offset & 4) * 8;
            const Q original = field<Q>(ib.data(), idx * 8);
            const U face = U(original >> shift);
            if ((face >> 21) >= count) return false;
            const U repeat = (face & 127u) * 0x4081u;
            if ((face & 0x1fffffu) == repeat) continue;
            if (changes.empty() || changes.back().index != idx) changes.push_back({idx, original, original});
            Q& after = changes.back().after;
            after = (after & ~(Q(0x1fffffu) << shift)) | (Q(repeat) << shift);
        }
    return !changes.empty();
}
struct Section {
    Snapshot original;
    Proof proof;
    std::vector<geo::Delta> trim, positions;
    U hidden{};
    // Generic garments opt into contact fitting only. No topology changes,
    // component guesses, or trim recipes for an unrecognised mesh.
    bool cloth() {
        if (!original.mesh.valid() || original.parts.count != original.mesh.points.size() ||
            original.words.size() != original.parts.count)
            return false;
        for (auto p : original.mesh.points)
            if (std::abs(p.x) > 1100. || std::abs(p.y) > 700. || p.z < -1650. || p.z > 1050.) return false;
        proof.bind(original);
        return true;
    }
    bool prepare(U key, U cut, const Panel& spec) {
        if (!recognised(original, spec.sig) || (family(key) == shrugId && cut == 0 && !original.verifyNear()))
            return false;
        proof.bind(original);
        if (!spec.groups) return true;
        if ((original.parts.indexData & 7) || original.parts.triWords % 2) return false;
        auto& surface = original.mesh;
        std::vector<B> omit;
        if (!Islands{}.select(surface, key, spec, omit) || !maskedWords(original.ib, omit, trim))
            return false;
        U kept = 0;
        for (U j = 0; j < omit.size(); ++j)
            if (!omit[j]) surface.faces[kept++] = surface.faces[j];
        surface.faces.resize(kept);
        hidden = U(omit.size()) - kept;
        return surface.valid();
    }
};
inline bool append(Surface& to, const Surface& part) {
    if (!part.valid() || to.points.size() + part.points.size() > maxPoints ||
        to.faces.size() + part.faces.size() > maxFaces)
        return false;
    const U start = U(to.points.size());
    to.points.insert(to.points.end(), part.points.begin(), part.points.end());
    for (auto face : part.faces) {
        for (auto& i : face)
            i += start;
        to.faces.push_back(face);
    }
    return true;
}
// A far draw can be omitted entirely, or its descriptors can arrive after
// the garment. Test these before loading the outer mesh or scanning owners.
struct LiningParts {
    Parts parts[8]{};
    U count{};
    bool read(P mesh, U cut) noexcept {
        count = 0;
        U size = 1;
        for (U j = 0; j < size; ++j) {
            if (!parts[j].find(mesh, cut, j)) return false;
            const U n = peek<W>(parts[j].model + 16);
            if (!n || n > std::size(parts) || (j && (n != size || parts[j].model != parts[0].model)))
                return false;
            size = n;
        }
        count = size;
        return true;
    }
};
struct Combination {
    Section outer[maxSections]{};
    Section lining[8]{};
    drape::Compression compression{};
    Surface inside;
    U sections{}, layers{}, removed{}, modified{};
    drape::Result metrics{};
    bool collect(const LiningParts& src) {
        if (layers || !sections || sections > std::size(outer) || !src.count ||
            src.count > std::size(lining) || peek<W>(src.parts[0].model + 16) != src.count)
            return false;
        for (U j = 0; j < src.count; ++j) {
            const Parts& p = src.parts[j];
            Snapshot next;
            for (U k = 0; k < sections; ++k)
                if (p.shares(outer[k].original.parts)) return false;
            for (U k = 0; k < layers; ++k)
                if (p.overlap(lining[k].original.parts)) return false;
            if (!next.fetch(p) || !append(inside, next.mesh)) return false;
            auto& stage = lining[layers++];
            stage.original = std::move(next);
            if (!stage.cloth()) return false;
        }
        return true;
    }
    bool fixedShape{};
    // Keep detached trim even if an underlayer is still streaming or the
    // contact solve rejects a cut. Only verified trim can survive a fallback.
    bool trimOnly(U key) {
        if (!tailoredCut(key) || !sections || sections > std::size(outer)) return false;
        layers = removed = modified = 0;
        metrics = {};
        compression = {};
        inside = {};
        for (auto& stage : lining)
            stage.positions.clear();
        for (U j = 0; j < sections; ++j)
            outer[j].positions.clear();
        return detach(key);
    }
    bool detach(U key) {
        if (!tailoredCut(key) || !sections || sections > std::size(outer) || layers || fixedShape || modified)
            return false;
        U total = 0;
        for (U j = 0; j < sections; ++j) {
            const auto& s = outer[j];
            if (!s.hidden || s.trim.empty() || !s.positions.empty() || !s.proof.intact()) return false;
            total += s.hidden;
        }
        removed = total;
        fixedShape = true;
        return true;
    }
    bool intact() const {
        if ((!layers) != fixedShape || !sections || layers > std::size(lining) || sections > std::size(outer))
            return false;
        if (fixedShape)
            for (U i = 0; i < sections; ++i)
                if (!outer[i].positions.empty() || outer[i].trim.empty()) return false;
        for (U i = 0; i < layers; ++i)
            if (!lining[i].proof.intact() || !lining[i].trim.empty()) return false;
        for (U i = 0; i < sections; ++i)
            if (!outer[i].proof.intact()) return false;
        return true;
    }
    // Plan both streams together. CPU source data and the cached bind
    // surface remain immutable, including on an aborted solve.
    bool conform(const Surface& outside, bool lower, U garment, Surface& pressed) {
        const bool light = family(garment) == shrugId || net(garment);
        if (!layers || layers > std::size(lining)) return false;
        std::vector<std::pair<U, U>> index;
        std::vector<drape::Compliance> pins;
        for (U j = 0; j < layers; ++j) {
            const auto& part = lining[j].original;
            if (!compliance(part, lower, light, pins)) return false;
            for (U i = 0; i < part.words.size(); ++i)
                index.emplace_back(j, i);
        }
        if (index.size() != inside.points.size() || pins.size() != index.size()) return false;
        if (std::none_of(pins.begin(), pins.end(), [](auto p) { return p.travel > 0.; })) {
            pressed = inside;
            return true;
        }
        if (!drape::Conform{}.solve(outside, inside, pins, pressed, compression, [&](size_t i, V& p) {
                const auto [s, k] = index[i];
                return lining[s].original.represent(k, p);
            }))
            return false;
        for (size_t i = 0; i < index.size(); ++i) {
            if (drape::norm2(pressed.points[i] - inside.points[i]) < .000004) continue;
            const auto [s, k] = index[i];
            auto& stage = lining[s];
            const Q old = stage.original.words[k];
            Q word{};
            if (!stage.original.packed(pressed.points[i], word)) return false;
            if (word != old) stage.positions.push_back({k, old, word});
        }
        return true;
    }
    // Work on every material of an outer in the same solve so a bound
    // edge and the fabric it touches receive the same displacement.
    bool fitLayers(bool lower, U inner = 0, U garment = 0, bool flexible = false) {
        if (fixedShape || !sections || sections > std::size(outer) || !inside.valid()) return false;
        const auto cfg = garment && !lower ? pairSettings(garment, inner) : clearance(lower, inner);
        if (!flexible && !lower && sections == 1 && !outer[0].hidden) {
            Edits edit{};
            if (!edit.make(outer[0].original, inside, cfg)) return false;
            modified = U(edit.diff.size());
            outer[0].positions = std::move(edit.diff);
            metrics = edit.metrics;
            return true;
        }
        Surface outside, fitted;
        std::vector<std::pair<U, U>> index;
        for (U i = 0; i < sections; ++i) {
            const auto& piece = outer[i].original;
            if (!append(outside, piece.mesh)) return false;
            removed += outer[i].hidden;
            for (U j = 0; j < piece.words.size(); ++j)
                index.emplace_back(i, j);
        }
        if (index.size() != outside.points.size()) return false;
        Surface pressed;
        if (flexible && !conform(outside, lower, garment, pressed)) return false;
        // Tuck bows under a waistband. Never expand the lower garment.
        if (lower) return true;
        drape::Fit solver{cfg};
        if (!solver.solve(outside, flexible ? pressed : inside, fitted, metrics, [&](size_t i, V& p) {
                auto [s, k] = index[i];
                return outer[s].original.represent(k, p);
            }))
            return false;
        std::vector<B> used(index.size());
        for (auto f : outside.faces)
            for (auto i : f)
                used[i] = 1;
        for (size_t i = 0; i < index.size(); ++i) {
            const V p = fitted.points[i];
            if (!used[i] || drape::norm2(p - outside.points[i]) < .000004) continue;
            const auto [s, j] = index[i];
            auto& panel = outer[s];
            const auto before = panel.original.words[j];
            Q value{};
            if (!panel.original.packed(p, value)) return false;
            if (value != before) {
                panel.positions.push_back({j, before, value});
                ++modified;
            }
        }
        return true;
    }
};
} // namespace vf::win::fitting
