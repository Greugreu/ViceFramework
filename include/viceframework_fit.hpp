// SPDX-License-Identifier: MPL-2.0
#pragma once
// Pair fitting on the garment bind surfaces, in millimetres. This part is
// independent of the wardrobe, the host renderer, and the vertex encoding.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <cstdint>
#include <vector>

namespace vf::drape {
using Index = std::uint32_t;
struct V {
    double x{}, y{}, z{};
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(double s) const { return {x * s, y * s, z * s}; }
    double axis(int j) const { return j == 0 ? x : j == 1 ? y : z; }
};
inline double dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double norm2(V a) {
    return dot(a, a);
}
inline V unit(V a) {
    const double n = norm2(a);
    return n < 1.e-12 ? V{} : a * (1 / std::sqrt(n));
}
inline double ramp(double x) {
    x = std::clamp(x, 0., 1.);
    return x * x * (3 - 2 * x);
}
using Face = std::array<Index, 3>;
struct Surface {
    std::vector<V> points;
    std::vector<Face> faces;
    bool valid() const {
        if (points.size() < 3 || points.size() > 12288 || faces.empty() || faces.size() > 24576) return false;
        for (auto p : points)
            if (!(norm2(p) < 2500. * 2500.)) return false;
        for (auto t : faces)
            for (auto i : t)
                if (i >= points.size()) return false;
        return true;
    }
};
enum class Zone { upper, lower };
// A continuous out direction prevents a change in triangle winding, a UV
// split or the two sides of a hem from pulling its vertices in opposite
// directions. It is not a displacement map. Distances come from the pair.
inline V out(V p, Zone zone) {
    if (zone == Zone::lower) {
        const double leg = ramp((-p.z - 55) / 120.);
        return unit({(p.x - std::clamp(p.x, -95., 95.) * leg * .83) * .72, p.y + 5., -leg * 16.});
    }
    const double front = ramp((-p.y - 6.) / 74.);
    const double curve = front * ramp((p.z - 140.) / 69.) * ramp((374. - p.z) / 65.);
    const double shoulder = ramp((p.z - 367.) / 75.);
    const double x = p.x - curve * std::clamp(p.x, -70., 70.) * .96;
    return unit({x * (.60 + .49 * curve) * (1 - .83 * shoulder), (p.y + 5.) * (1 - .80 * shoulder),
                 curve * (p.z - 257.) * .96 + shoulder * 114.});
}
struct Box {
    V lo{3000, 3000, 3000}, hi{-3000, -3000, -3000};
    void add(V p) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    bool overlaps(const Box& b, double gap) const {
        return hi.x + gap >= b.lo.x && lo.x - gap <= b.hi.x && hi.y + gap >= b.lo.y && lo.y - gap <= b.hi.y &&
               hi.z + gap >= b.lo.z && lo.z - gap <= b.hi.z;
    }
    int longest() const {
        const V v = hi - lo;
        return v.x > v.y ? (v.x > v.z ? 0 : 2) : (v.y > v.z ? 1 : 2);
    }
};
struct Triangle {
    V a, b, c;
    Box box;
    Triangle(const Surface& s, Face f) : a(s.points[f[0]]), b(s.points[f[1]]), c(s.points[f[2]]) {
        box.add(a);
        box.add(b);
        box.add(c);
    }
};
struct Tree {
    struct Node {
        Box box;
        Index start{}, end{}, one{}, two{};
    };
    std::vector<Triangle> triangles;
    std::vector<Node> nodes;
    Index build(Index i, Index j) {
        Box bounds;
        for (Index k = i; k < j; k++) {
            bounds.add(triangles[k].box.lo);
            bounds.add(triangles[k].box.hi);
        }
        const Index slot = Index(nodes.size());
        nodes.push_back({bounds, i, j});
        if (j - i > 8) {
            const int axis = bounds.longest();
            const Index mid = (i + j) / 2;
            std::nth_element(triangles.begin() + i, triangles.begin() + mid, triangles.begin() + j,
                             [axis](const Triangle& a, const Triangle& b) {
                                 return (a.box.lo + a.box.hi).axis(axis) < (b.box.lo + b.box.hi).axis(axis);
                             });
            const Index left = build(i, mid), right = build(mid, j);
            nodes[slot].one = left;
            nodes[slot].two = right;
        }
        return slot;
    }
    explicit Tree(const Surface& s) {
        triangles.reserve(s.faces.size());
        nodes.reserve(s.faces.size() / 2 + 4);
        for (auto f : s.faces) {
            Triangle t(s, f);
            if (norm2(cross(t.b - t.a, t.c - t.a)) > 1.e-10) triangles.push_back(t);
        }
        if (!triangles.empty()) build(0, Index(triangles.size()));
    }
};

// Clip the inner triangle to the prism of one outer triangle, projected
// along the local outward direction. The separation is affine over the
// clipped polygon. Its extrema detect edge crossings even when no vertex
// on either triangle lies inside the other one.
struct Prism {
    V side[3], base[3], plane;
    bool init(const Triangle& t, V direction) {
        const V n = cross(t.b - t.a, t.c - t.a);
        double det = dot(n, direction);
        if (norm2(n) < 1.e-10 || norm2(direction) < .5) return false;
        // A grazing projection has unbounded depth and can lift a cuff.
        if (det * det < .04 * norm2(n)) return false;
        plane = n * (1. / det);
        base[0] = t.a;
        base[1] = t.b;
        base[2] = t.c;
        for (int j = 0; j < 3; j++)
            side[j] = cross(direction, base[(j + 1) % 3] - base[j]) * (det < 0 ? -1. : 1.);
        return true;
    }
    bool range(const Triangle& inner, double& mn, double& mx) const {
        // Sutherland-Hodgman. At most one new vertex per clipping plane.
        V buf[2][8];
        buf[0][0] = inner.a;
        buf[0][1] = inner.b;
        buf[0][2] = inner.c;
        int n = 3;
        for (int j = 0; j < 3; j++) {
            auto* in = buf[j % 2];
            auto* dst = buf[1 - j % 2];
            int count = 0;
            V prev = in[n - 1];
            double d0 = dot(side[j], prev - base[j]);
            for (int i = 0; i < n; ++i) {
                const V cur = in[i];
                const double d = dot(side[j], cur - base[j]);
                if ((d0 < 0) != (d < 0)) {
                    if (count >= 8) return false;
                    dst[count++] = prev + (cur - prev) * (d0 / (d0 - d));
                }
                if (d >= 0) {
                    if (count >= 8) return false;
                    dst[count++] = cur;
                }
                prev = cur;
                d0 = d;
            }
            if (!count) return false;
            n = count;
        }
        mn = mx = dot(plane, buf[1][0] - base[0]);
        for (int i = 1; i < n; i++) {
            const double d = dot(plane, buf[1][i] - base[0]);
            mn = std::min(mn, d);
            mx = std::max(mx, d);
        }
        return true;
    }
};
struct Stats {
    Index contacts{}, crossings{}, nearby{};
    double peak{};
};
struct Result {
    Stats before{}, after{};
    Index moved{}, passes{}, limited{};
    double maxMove{};
};
struct Settings {
    Zone zone{Zone::upper};
    double margin{3.8}, limit{14.}, spread{28.};
    Index maxChecks{1200000};
    // Optional additional separation for relative animation of the two
    // garments, in millimetres. Fade out at the collar, sides and hem.
    double motion{};
    bool frontOnly{};
    // Smooth displacement in model space, including across UV splits.
    // 0 selects the original contact envelope.
    double soften{};
};
inline double upperFront(V p) {
    return ramp((-p.y - 16.) / 49.) * ramp((p.z - 153.) / 54.) * ramp((391. - p.z) / 48.) *
           ramp((180. - std::abs(p.x)) / 36.);
}
inline double clearanceAt(const Settings& cfg, V center, const Prism& prism) {
    // Project the relative-motion radius onto the actual material plane.
    // Cap the response to a grazing fold. The absolute limit still applies.
    const double slope = std::min(1.55, std::sqrt(norm2(prism.plane)));
    return cfg.margin + cfg.motion * upperFront(center) * slope;
}
struct Need {
    V p{};
    double height{};
    double radius{};
};
struct Fit {
    const Settings cfg;
    Index budget{};
    bool search(const Tree& tree, Index i, const Box& region, const Prism& prism, double& depth, Stats& stats,
                double margin) {
        const auto& node = tree.nodes[i];
        if (!node.box.overlaps(region, 0)) return true;
        if (node.one)
            return search(tree, node.one, region, prism, depth, stats, margin) &&
                   search(tree, node.two, region, prism, depth, stats, margin);
        for (Index j = node.start; j < node.end; ++j) {
            if (!budget) return false;
            --budget;
            const auto& b = tree.triangles[j];
            if (!b.box.overlaps(region, 0)) continue;
            double low, high;
            if (!prism.range(b, low, high) || high <= -margin || low > cfg.limit) continue;
            if (low <= 0 && high >= 0) ++stats.crossings;
            depth = std::max(depth, high);
        }
        return true;
    }
    bool measure(const Tree& tree, const Surface& s, std::vector<double>& lift, Stats& stats) {
        lift.assign(s.points.size(), 0.);
        for (auto f : s.faces) {
            const Triangle t(s, f);
            if (!t.box.overlaps(tree.nodes.front().box, cfg.limit)) continue;
            Prism prism;
            const V center = (t.a + t.b + t.c) * (1. / 3);
            if (cfg.frontOnly && upperFront(center) == 0.) continue;
            const auto dir = out(center, cfg.zone);
            if (!prism.init(t, dir)) continue;
            const double margin = clearanceAt(cfg, center, prism);
            Box region;
            for (const V p : prism.base) {
                region.add(p - dir * margin);
                region.add(p + dir * cfg.limit);
            }
            double depth = -margin;
            if (!search(tree, 0, region, prism, depth, stats, margin)) return false;
            if (depth <= -margin) continue;
            ++stats.nearby;
            if (depth >= 0) ++stats.contacts;
            stats.peak = std::max(stats.peak, depth);
            for (auto i : f)
                lift[i] = std::max(lift[i], std::min(cfg.limit, depth + margin));
        }
        return true;
    }
    bool relax(const Surface& original, Surface& current, std::vector<double>& total,
               const std::vector<double>& lift) {
        std::vector<Need> seeds;
        const double span = cfg.spread + cfg.limit * 1.5;
        for (std::size_t i = 0; i < lift.size(); ++i)
            if (lift[i] > .02 && (!cfg.frontOnly || upperFront(original.points[i]) > 0.))
                seeds.push_back({original.points[i], std::min(total[i] + lift[i], cfg.limit),
                                 cfg.spread + lift[i] * 1.5});
        std::sort(seeds.begin(), seeds.end(), [](Need a, Need b) { return a.p.x < b.p.x; });
        // Compact continuous envelope in model space. Coincident vertices
        // on separate islands receive identical corrections. Preserve all
        // weights, normals, UVs and vertex order.
        std::size_t visits = 0;
        for (std::size_t i = 0; i < total.size(); i++) {
            const V p = original.points[i];
            double value = total[i];
            auto first = std::lower_bound(seeds.begin(), seeds.end(), p.x - span,
                                          [](Need a, double x) { return a.p.x < x; });
            for (auto it = first; it != seeds.end() && it->p.x <= p.x + span; ++it) {
                if (++visits > 12500000) return false;
                if (it->height <= value) continue;
                const double r = norm2(p - it->p) / (it->radius * it->radius);
                if (r < 1.) value = std::max(value, it->height * (1. - r) * (1. - r));
            }
            if (cfg.frontOnly) value = std::min(value, cfg.limit * upperFront(p));
            total[i] = value;
            current.points[i] = p + out(p, cfg.zone) * value;
        }
        return true;
    }
    bool smooth(const Surface& original, Surface& current, std::vector<double>& total) const {
        // Smooth a scalar lift, never the positions of the original garment.
        // A seam can have duplicated points with different connectivity.
        const double radius = cfg.soften;
        std::vector<Index> order;
        for (Index i = 0; i < total.size(); ++i)
            order.push_back(i);
        std::sort(order.begin(), order.end(),
                  [&](Index a, Index b) { return original.points[a].x < original.points[b].x; });
        auto old = total;
        std::size_t work = 0;
        for (Index i : order) {
            if (old[i] <= .01) continue;
            const auto v = original.points[i];
            auto first = std::lower_bound(order.begin(), order.end(), v.x - radius,
                                          [&](Index a, double x) { return original.points[a].x < x; });
            double sum = 0., weight = 0.;
            for (auto it = first; it != order.end(); ++it) {
                if (++work > 6500000) return false;
                const auto p = original.points[*it];
                if (p.x > v.x + radius) break;
                const double r = norm2(p - v) / (radius * radius);
                if (r >= 1.) continue;
                const double w = (1. - r) * (1. - r);
                sum += w * old[*it];
                weight += w;
            }
            // Never inflate a clear point to smooth an adjacent one.
            if (weight > 0.) total[i] = .18 * old[i] + .82 * std::min(old[i], sum / weight);
            current.points[i] = v + out(v, cfg.zone) * total[i];
        }
        return true;
    }
    // A caller can constrain each step to what its packed vertex stream
    // can represent. The final audit checks that quantised result.
    template <class Pack>
    bool solve(const Surface& outer, const Surface& inner, Surface& result, Result& report, Pack pack) {
        report = {};
        if (!outer.valid() || !inner.valid() ||
            !(cfg.limit <= 20 && cfg.limit > cfg.margin && cfg.soften >= 0 && cfg.soften <= 36 &&
              cfg.margin > 0 && cfg.motion >= 0 && cfg.motion <= 6 && cfg.spread >= 10 && cfg.spread <= 60 &&
              (cfg.zone == Zone::upper || (!cfg.frontOnly && cfg.motion == 0))))
            return false;
        Tree tree(inner);
        if (tree.nodes.empty()) return false;
        budget = cfg.maxChecks;
        Surface current = outer;
        std::vector<double> total(outer.points.size(), 0.), lift;
        Stats s{};
        if (!measure(tree, current, lift, s)) return false;
        report.before = s;
        for (int pass = 0; pass < 2 && s.nearby; ++pass) {
            if (!relax(outer, current, total, lift)) return false;
            if (cfg.soften > 0 && !smooth(outer, current, total)) return false;
            for (std::size_t i = 0; i < total.size(); ++i) {
                if (total[i] == 0) continue;
                if (!pack(i, current.points[i]) ||
                    !(norm2(current.points[i] - outer.points[i]) <= (cfg.limit + .02) * (cfg.limit + .02)))
                    return false;
            }
            ++report.passes;
            s = {};
            if (!measure(tree, current, lift, s)) return false;
            if (!s.contacts) break;
        }
        for (std::size_t i = 0; i < total.size(); ++i) {
            const double d2 = norm2(current.points[i] - outer.points[i]);
            if (d2 > .000004) ++report.moved;
            if (total[i] >= cfg.limit - .001) ++report.limited;
            report.maxMove = std::max(report.maxMove, std::sqrt(d2));
        }
        report.after = s;
        if (s.contacts > report.before.contacts && s.crossings > report.before.crossings) return false;
        result = std::move(current);
        return true;
    }
};

// Let a garment host describe compressible cloth. The default is pinned.
// All distances are in millimetres, in the same space as Fit.
struct Compliance {
    V outward{};
    double travel{}, gap{};
};
struct Compression {
    Index covered{}, moved{}, limited{}, checks{};
    double maximum{};
};
struct Conform {
    Index maxChecks{600000};
    // Return signed separation to the outermost local cloth panel.
    // Back faces are fine, grazing triangles and distant folds are not.
    static bool trace(const Tree& tree, Index nodeId, V p, V dir, const Box& region, double reach,
                      Index& budget, double& gap, double& slope) {
        const auto& node = tree.nodes[nodeId];
        if (!node.box.overlaps(region, .00001)) return true;
        if (node.one)
            return trace(tree, node.one, p, dir, region, reach, budget, gap, slope) &&
                   trace(tree, node.two, p, dir, region, reach, budget, gap, slope);
        for (auto j = node.start; j < node.end; ++j) {
            if (!budget) return false;
            --budget;
            const auto& t = tree.triangles[j];
            if (!t.box.overlaps(region, .00001)) continue;
            Prism prism;
            if (!prism.init(t, dir) || norm2(prism.plane) > 10.) continue;
            const auto d = dot(prism.plane, t.a - p);
            if (d <= gap || d > reach || d < -reach) continue;
            bool inside = true;
            for (int k = 0; k < 3; ++k)
                if (dot(prism.side[k], p - prism.base[k]) < -1.e-7) {
                    inside = false;
                    break;
                }
            if (inside) {
                gap = d;
                slope = std::min(1.45, std::sqrt(norm2(prism.plane)));
            }
        }
        return true;
    }
    template <class Pack>
    bool solve(const Surface& outer, const Surface& inner, const std::vector<Compliance>& constraints,
               Surface& result, Compression& report, Pack pack) const {
        report = {};
        if (!outer.valid() || !inner.valid() || constraints.size() != inner.points.size()) return false;
        const Tree tree(outer);
        if (tree.nodes.empty()) return false;
        auto budget = maxChecks;
        Surface adjusted = inner;
        std::vector<double> travel(inner.points.size());
        for (Index i = 0; i < inner.points.size(); ++i) {
            const auto& c = constraints[i];
            if (c.travel == 0) continue;
            if (!(c.travel > 0. && c.travel <= 48. && c.gap >= 0. && c.gap <= 12. &&
                  norm2(c.outward) > .0001 && norm2(c.outward) <= 1.e6))
                return false;
            const auto p = inner.points[i], dir = unit(c.outward);
            const double reach = std::max(16., c.travel + 5.);
            Box box;
            box.add(p - dir * reach);
            box.add(p + dir * reach);
            double distance = -reach - 1., slope = 1.;
            if (!trace(tree, 0, p, dir, box, reach, budget, distance, slope)) return false;
            // Do not pull exposed ties or straps across a neckline or an
            // open waistband. Only cloth intersected by this ray can press.
            if (distance < -reach) continue;
            ++report.covered;
            travel[i] = std::clamp(c.gap * slope - distance, 0., c.travel);
        }
        report.checks = maxChecks - budget;
        // Bound sudden pressure changes near a fold. A point exposed to
        // open air, or without any pressure, remains precisely where it was.
        // Work in position space so a UV seam cannot split the correction.
        std::vector<Index> order;
        for (Index i = 0; i < travel.size(); ++i)
            if (travel[i] > 0) order.push_back(i);
        std::sort(order.begin(), order.end(),
                  [&](Index a, Index b) { return inner.points[a].x < inner.points[b].x; });
        std::size_t visits = 0;
        for (auto i : order) {
            const auto p = inner.points[i];
            const auto& c = constraints[i];
            const auto dir = unit(c.outward);
            double move = travel[i];
            const double radius = std::min(10., c.travel + 2.);
            const auto begin = std::lower_bound(order.begin(), order.end(), p.x - radius,
                                                [&](Index a, double x) { return inner.points[a].x < x; });
            for (auto j = begin; j != order.end(); ++j) {
                if (++visits > 2200000) return false;
                const auto q = inner.points[*j];
                if (q.x > p.x + radius) break;
                if (travel[*j] <= move || norm2(p - q) > radius * radius) continue;
                if (dot(dir, unit(constraints[*j].outward)) < .87) continue;
                move = std::min(c.travel, std::max(move, travel[*j] - .65 * std::sqrt(norm2(p - q))));
            }
            if (move < .002) continue;
            if (move >= c.travel - .001) ++report.limited;
            auto next = p - dir * move;
            if (!pack(i, next)) return false;
            const double actual = std::sqrt(norm2(next - p));
            if (!(actual <= c.travel + .02 && dot(p - next, dir) >= -.02)) return false;
            if (actual < .002) continue;
            adjusted.points[i] = next;
            report.maximum = std::max(report.maximum, actual);
            ++report.moved;
        }
        if (!adjusted.valid()) return false;
        result = std::move(adjusted);
        return true;
    }
};
} // namespace vf::drape
