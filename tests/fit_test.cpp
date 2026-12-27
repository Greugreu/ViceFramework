// SPDX-License-Identifier: MPL-2.0
#include "viceframework_fit.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace vf::drape;
namespace {
void require(bool ok, int line) {
    if (!ok) {
        std::fprintf(stderr, "Fit test failed at line %d\n", line);
        std::exit(1);
    }
}
#define CHECK(x) require(bool(x), __LINE__)
constexpr auto pack = [](std::size_t, V&) { return true; };
Surface patch(Index steps, double y) {
    Surface s;
    for (Index j = 0; j <= steps; ++j)
        for (Index i = 0; i <= steps; ++i) {
            s.points.push_back({i * 120. / steps - 60., y, j * 96. / steps + 200.});
            const auto v = Index(s.points.size()) - 1;
            if (i && j) {
                s.faces.push_back({v - steps - 2, v - steps - 1, v});
                s.faces.push_back({v, v - 1, v - steps - 2});
            }
        }
    return s;
}
Surface rotate(Surface s, int axis) {
    for (auto& p : s.points) {
        if (axis == 0) p = {p.x, p.y, p.z};
        if (axis == 1) p = {p.y, p.x, p.z};
        if (axis == 2) p = {-p.y, p.x, p.z};
    }
    return s;
}
bool same(const Surface& a, const Surface& b) {
    if (a.faces != b.faces || a.points.size() != b.points.size()) return false;
    for (std::size_t i = 0; i < a.points.size(); ++i)
        if (norm2(a.points[i] - b.points[i]) > 1.e-10) return false;
    return true;
}
void covered() {
    // A strip crosses an open edge. The two vertices above the edge must
    // be left alone, including after a change of size or panel winding.
    const Surface strip = {{{-6., 92., 260.}, {6., 86., 260.}, {-6., 92., 312.}, {6., 91., 312.}},
                           {{0, 1, 2}, {1, 3, 2}}};
    for (int axis = 0; axis < 3; ++axis)
        for (bool flip : {false, true}) {
            auto cloth = rotate(patch(6, 84.), axis);
            if (flip)
                for (auto& f : cloth.faces)
                    std::swap(f[0], f[1]);
            const auto ribbon = rotate(strip, axis);
            const V direction = axis == 0 ? V{0., 1., 0.} : V{axis == 1 ? 1. : -1., 0., 0.};
            std::vector<Compliance> pins(4, {direction, 25., 4.});
            Surface out;
            Compression report;
            CHECK(Conform{}.solve(cloth, ribbon, pins, out, report, pack));
            CHECK(report.covered == 2 && report.moved == 2 && report.limited == 0);
            CHECK(std::abs(report.maximum - 12.) < 1.e-6 && out.faces == ribbon.faces);
            for (Index i = 0; i < 2; ++i)
                CHECK(dot(out.points[i], direction) <= 80.0001);
            for (Index i = 2; i < 4; ++i)
                CHECK(norm2(out.points[i] - ribbon.points[i]) == 0.);
            pins[0].travel = 0.;
            CHECK(Conform{}.solve(cloth, ribbon, pins, out, report, pack));
            CHECK(report.moved == 1 && norm2(out.points[0] - ribbon.points[0]) == 0.);
            auto clear = rotate(patch(6, 115.), axis);
            CHECK(Conform{}.solve(clear, ribbon, pins, out, report, pack));
            CHECK(same(out, ribbon));
        }
}
void errors() {
    const auto cloth = patch(5, -126.), lining = patch(3, -127.);
    auto result = lining;
    Compression stats;
    auto cs = std::vector<Compliance>(lining.points.size(), {{0, -1., 0}, 4., 4.});
    CHECK(!Conform{1}.solve(cloth, lining, cs, result, stats, pack));
    CHECK(!Conform{}.solve(cloth, lining, cs, result, stats, [](std::size_t, V&) { return false; }));
    CHECK(!Conform{}.solve(cloth, lining, cs, result, stats, [](std::size_t, V& v) {
        v.y -= 100.;
        return true;
    }));
    CHECK(same(result, lining));
    cs.back().gap = std::numeric_limits<double>::quiet_NaN();
    CHECK(!Conform{}.solve(cloth, lining, cs, result, stats, pack));
    cs.pop_back();
    CHECK(!Conform{}.solve(cloth, lining, cs, result, stats, pack));
    auto bad = cloth;
    bad.faces[0][0] = 200000;
    CHECK(!bad.valid());
    bad = lining;
    bad.points[1].y = std::numeric_limits<double>::infinity();
    CHECK(!bad.valid());
    Result before;
    Settings config;
    config.soften = -1.;
    CHECK(!Fit{config}.solve(cloth, lining, result, before, pack));
    CHECK(same(result, lining));
}
void moving() {
    auto shell = patch(24, -122.);
    auto inside = patch(18, -119.);
    for (auto& p : inside.points) {
        const double r = norm2(p - V{0, -119., 248.}) / (32. * 32.);
        if (r < 1) p.y -= 7.5 * (1. - r) * (1. - r);
    }
    auto cs = std::vector<Compliance>(inside.points.size(), {{0, -1., 0}, 5., 1.5});
    Surface adjusted, fitted;
    Compression stats;
    CHECK(Conform{}.solve(shell, inside, cs, adjusted, stats, pack));
    CHECK(stats.moved > 0 && stats.maximum <= 5.);
    Settings options;
    options.margin = 2.3;
    options.motion = 3.4;
    options.limit = 7.;
    options.spread = 44.;
    options.soften = 19.;
    options.frontOnly = true;
    Result report;
    CHECK(Fit{options}.solve(shell, adjusted, fitted, report, pack));
    CHECK(report.after.contacts == 0 && report.maxMove <= 7.01);
    int samples = 0;
    for (double x : {-2., 0., 2.})
        for (double y : {-4., -1., 0.})
            for (double z : {-3., 0., 3.}) {
                auto pose = adjusted;
                for (auto& v : pose.points)
                    v = v + V{x, y, z} * ramp((55. - std::abs(v.x)) / 19.) *
                                ramp((42. - std::abs(v.z - 248.)) / 17.);
                const auto tree = Tree(pose);
                Fit audit{options};
                audit.budget = options.maxChecks;
                Stats s;
                std::vector<double> h;
                CHECK(audit.measure(tree, fitted, h, s));
                CHECK(!s.contacts && !s.crossings);
                ++samples;
            }
    CHECK(samples == 27);
    // A new selection always starts at the original bind mesh.
    Surface repeat;
    CHECK(Fit{options}.solve(shell, adjusted, repeat, report, pack) && same(repeat, fitted));
    CHECK(Fit{options}.solve(shell, patch(3, -85.), repeat, report, pack) && same(shell, repeat));
    CHECK(same(shell, patch(24, -122.)));
}
} // namespace
int main() {
    covered();
    errors();
    moving();
    std::puts("Selection fit, exposed edges, both sides, reversed faces, 27 movement offsets and input "
              "guards passed");
}
