// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "viceframework_fit.hpp"
#include "view.hpp"
#include "display.hpp"
// Decode only positions and index connectivity. Work from two fresh local
// copies for each fit. No textures, shapes or inventory data go to disk.
namespace vf::win::fitting {
using drape::Surface;
using drape::V;
struct Cut {
    U lod, level;
};
constexpr Cut cuts[] = {{2, 0}, {1, 0}, {1, 1}, {0, 0}};
constexpr U maxPoints = 12288, maxFaces = 24576, maxSections = 24;
struct Parts {
    P mesh{}, level{}, model{}, geometry{}, desc{}, data{}, video{}, holder{}, indices{}, indexData{};
    U count{}, words{}, triWords{}, lodLevel{}, part{};
    bool operator==(const Parts&) const = default;
    P positions() const noexcept { return data + geo::headerBytes; }
    bool find(P m, U lod, U piece = 0) noexcept {
        *this = {};
        if (!draw::address(m) || lod >= std::size(cuts) || piece >= maxSections) return false;
        mesh = m;
        lodLevel = lod;
        part = piece;
        level = peek<P>(mesh + 0x50 + 8 * cuts[lod].level);
        model = draw::single(level);
        if (!model) return false;
        const P list = peek<P>(model + 8);
        const W size = peek<W>(model + 16);
        if (!draw::address(list) || size <= piece || size > maxSections) return false;
        geometry = peek<P>(list + piece * 8);
        if (!draw::address(geometry)) return false;
        desc = peek<P>(geometry + 8);
        holder = peek<P>(geometry + 0x40);
        if (!draw::address(desc) || !draw::address(holder)) return false;
        indices = peek<P>(holder);
        B v[64]{}, i[32]{};
        if (!draw::address(indices) || !load(desc, v) || !load(indices, i) || field<W>(v, 12) != 4 ||
            field<W>(i, 12) != 4 || (field<W>(v, 14) != 8 && field<W>(v, 14) != 9))
            return false;
        data = field<P>(v, 24);
        video = field<P>(v, 56);
        indexData = field<P>(i, 24);
        words = field<U>(v, 8);
        triWords = field<U>(i, 8);
        if (words < 40 || words > 1024 * 1024 || triWords < 9 || triWords > 256 * 1024 ||
            !sensible(data, 4 * words) || (data & 7) || video == UINT64_MAX ||
            !sensible(indexData, triWords * 4) || (indexData & 3))
            return false;
        U header[3]{};
        if (!load(data, header) || header[0] != 0x4042) return false;
        const U offset = header[2] >> 8;
        if (offset < 76 || (offset & 3)) return false;
        count = (offset - 64) / 4;
        return count <= maxPoints && geo::headerBytes + 8 * count <= words * 4 &&
               (data + words * 4 <= indexData || indexData + triWords * 4 <= data);
    }
    bool same() const noexcept {
        Parts next{};
        return next.find(mesh, lodLevel, part) && next == *this;
    }
    bool shares(const Parts& r) const noexcept { return mesh == r.mesh || overlap(r); }
    bool overlap(const Parts& r) const noexcept {
        const auto intersects = [](P a, U x, P b, U y) { return a < b + 4 * y && b < a + 4 * x; };
        return desc == r.desc || (video && video == r.video) || indices == r.indices ||
               intersects(data, words, r.data, r.words) ||
               intersects(indexData, triWords, r.indexData, r.triWords) ||
               intersects(data, words, r.indexData, r.triWords) ||
               intersects(indexData, triWords, r.data, r.words);
    }
};
using Hash = std::array<B, 32>;
inline bool identify(const void* ptr, size_t n, Hash& out) noexcept {
    return n && n <= 0x200000 &&
           BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, static_cast<B*>(const_cast<void*>(ptr)), U(n),
                      out.data(), U(out.size())) >= 0;
}
inline Q prefix(const Hash& d) noexcept {
    Q a = 0;
    for (U i = 0; i < 8; i++)
        a = (a << 8) | d[i];
    return a;
}
inline bool decodeFaces(const std::vector<B>& data, U n, std::vector<drape::Face>& out) {
    if (n < 3 || n > maxPoints || data.size() < 32) return false;
    const auto* p = data.data();
    const U groups = field<W>(p), tris = field<U>(p, 4), mapped = field<U>(p, 8);
    if (!groups || groups > 2048 || !tris || tris > maxFaces || mapped < 3 || mapped > groups * 128)
        return false;
    const U start = 12 + groups * 16, offset = start + tris * 4;
    if (offset + mapped * 2 > data.size()) return false;
    std::vector<U> bases(groups);
    U prev = 0, wrap = 0;
    for (U j = 0; j < groups; j++) {
        const U x = field<W>(p, 16 + j * 16);
        if (x < prev) wrap += 65536;
        if (x + wrap >= mapped) return false;
        prev = x;
        bases[j] = x + wrap;
    }
    out.clear();
    out.reserve(tris);
    for (U j = 0; j < tris; j++) {
        const U tri = field<U>(p, start + 4 * j), group = tri >> 21;
        if (group >= groups) return false;
        drape::Face f{};
        for (U k = 0; k < 3; k++) {
            const U node = bases[group] + ((tri >> (7 * k)) & 127);
            if (node >= mapped) return false;
            f[k] = field<W>(p, offset + node * 2);
            if (f[k] >= n) return false;
        }
        out.push_back(f);
    }
    return true;
}
struct Snapshot {
    Parts parts{};
    Hash source{}, layout{}, topology{};
    geo::Quant quant{};
    std::vector<Q> words;
    std::vector<B> ib;
    Surface mesh;
    bool verifyNear() const noexcept {
        constexpr char hex[] = "0123456789abcdef";
        for (size_t i = 0; i < source.size(); i++)
            if (geo::original[2 * i] != hex[source[i] >> 4] ||
                geo::original[2 * i + 1] != hex[source[i] & 15])
                return false;
        return true;
    }
    bool fetch(const Parts& r) {
        parts = r;
        if (!r.same()) return false;
        std::vector<B> raw(geo::headerBytes + r.count * 8);
        ib.resize(r.triWords * 4);
        if (!bytes(r.data, raw.data(), raw.size()) || !bytes(r.indexData, ib.data(), ib.size()) ||
            !r.same() || !quant.init(raw.data()) || !identify(raw.data(), raw.size(), source) ||
            !identify(raw.data(), geo::headerBytes, layout) || !identify(ib.data(), ib.size(), topology) ||
            !decodeFaces(ib, r.count, mesh.faces))
            return false;
        words.resize(r.count);
        memcpy(words.data(), raw.data() + geo::headerBytes, r.count * 8);
        mesh.points.clear();
        mesh.points.reserve(r.count);
        for (Q w : words) {
            const auto v = quant.unpack(w);
            mesh.points.push_back({1000 * v.x, 1000 * v.y, 1000 * v.z});
        }
        return mesh.valid();
    }
    // Unpacking, multiplying by 1000 and converting back can put a boundary
    // value a few billionths of one step outside the legal range. Accept
    // that roundoff only. Reject any materially out-of-range final point.
    bool packed(V p, Q& word) const noexcept {
        const auto b = quant.base, d = quant.step;
        const auto component = [](double mm, double start, double step, U bound, U& n) {
            const double v = (mm * .001 - start) / step;
            if (!(v >= -1.e-5 && v <= double(bound) + 1.e-5)) return false;
            n = U(std::clamp(v, 0., double(bound)) + .5);
            return true;
        };
        geo::Packed v{};
        if (!component(p.x, b.x, d.x, 16777215, v.x) || !component(p.y, b.y, d.y, 65535, v.y) ||
            !component(p.z, b.z, d.z, 16777215, v.z))
            return false;
        word = geo::encode(v);
        return true;
    }
    // Never wrap a quantised coordinate or move a vertex past an endpoint.
    bool represent(size_t i, V& p) const {
        if (i >= words.size() || !(drape::norm2(p) < 2500. * 2500.)) return false;
        const auto b = quant.base, d = quant.step;
        const geo::Point v{std::clamp(p.x * .001, b.x, b.x + d.x * 16777215.),
                           std::clamp(p.y * .001, b.y, b.y + d.y * 65535.),
                           std::clamp(p.z * .001, b.z, b.z + d.z * 16777215.)};
        Q w{};
        if (!packed({v.x * 1000, v.y * 1000, v.z * 1000}, w)) return false;
        const auto q = quant.unpack(w);
        p = {q.x * 1000, q.y * 1000, q.z * 1000};
        return true;
    }
};
struct Proof {
    Parts part{};
    Hash source{}, indices{};
    void bind(const Snapshot& s) {
        part = s.parts;
        source = s.source;
        indices = s.topology;
    }
    bool intact() const {
        if (!part.same()) return false;
        const U n = geo::headerBytes + 8 * part.count, m = part.triWords * 4;
        std::vector<B> buf(std::max(n, m));
        Hash d{};
        return bytes(part.data, buf.data(), n) && identify(buf.data(), n, d) && d == source &&
               bytes(part.indexData, buf.data(), m) && identify(buf.data(), m, d) && d == indices &&
               part.same();
    }
};
// Calibrated resource identities are for the outer garment only. The inner
// layer is always measured from the current pairing, never inferred by ID.
struct Signature {
    U v, t;
    Q header, index;
};
constexpr Signature shrug[] = {{3612, 4910, 0x3fd7793e9c594466ull, 0x648c553c9de637ccull},
                               {2534, 3154, 0xe6419eb40ee7adb6ull, 0x76179144f3a47be0ull},
                               {1261, 1457, 0xad8a0e33b92b4313ull, 0x1e5a2787f05e6f55ull},
                               {687, 751, 0x72195174f0162341ull, 0xa0449600af93a030ull}};
inline bool recognised(const Snapshot& s, const Signature& sig) {
    return s.parts.count == sig.v && s.mesh.faces.size() == sig.t && prefix(s.layout) == sig.header &&
           prefix(s.topology) == sig.index;
}
struct Edits {
    std::vector<geo::Delta> diff;
    drape::Result metrics{};
    bool make(const Snapshot& top, const Surface& inner, drape::Settings settings = {}) {
        diff.clear();
        drape::Fit engine{settings};
        Surface fitted;
        if (!engine.solve(top.mesh, inner, fitted, metrics,
                          [&](size_t i, V& p) { return top.represent(i, p); }))
            return false;
        for (U i = 0; i < top.words.size(); ++i) {
            const V p = fitted.points[i];
            if (drape::norm2(p - top.mesh.points[i]) < .000004) continue;
            Q word{};
            if (!top.packed(p, word)) return false;
            if (word != top.words[i]) diff.push_back({i, top.words[i], word});
        }
        return true;
    }
};
// Each element is restored immediately, even when the renderer declines
// the update. The world and the preview only ever share stock CPU bytes.
template <class Renderer>
inline geo::Result upload(P first, U n, const std::vector<geo::Delta>& diff,
                          const Renderer& renderer) noexcept {
    using geo::Result;
    if (!n || n > maxPoints || diff.empty() || diff.size() > n || (first & 7) || !writable(first, n * 8))
        return Result::invalid;
    U last = 0;
    for (const auto& d : diff) {
        if (d.index >= n || d.index < last || d.before == d.after) return Result::invalid;
        last = d.index + 1;
    }
    size_t i = 0;
    for (; i < diff.size(); ++i) {
        const auto& d = diff[i];
        if (!geo::exchange(first + 8 * d.index, d.before, d.after)) break;
    }
    const bool ready = i == diff.size();
    const bool ok = ready && renderer.sendRange(first, n * 8);
    bool clean = true;
    while (i) {
        const auto& d = diff[--i];
        if (!geo::exchange(first + 8 * d.index, d.after, d.before)) clean = false;
    }
    return !clean ? Result::conflict : !ready ? Result::changed : ok ? Result::sent : Result::refused;
}
} // namespace vf::win::fitting
