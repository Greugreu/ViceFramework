// SPDX-License-Identifier: MPL-2.0
#include "fitting/runtime.hpp"
#include <cstdio>

namespace {
using namespace vf;
using namespace vf::win;
using namespace vf::win::fitting;
#define EXPECT(expr)                                                                                         \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::fprintf(stderr, "fitting test, line %d failed (%s)\n", __LINE__, #expr);                    \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

template <class T> void put(B* bytes, size_t offset, T value) {
    std::memcpy(bytes + offset, &value, sizeof value);
}
struct Quantizer : geo::Quant {
    bool pack(geo::Point p, Q& result) const noexcept {
        const double x = (p.x - base.x) / step.x, y = (p.y - base.y) / step.y, z = (p.z - base.z) / step.z;
        if (!(x >= 0 && x <= 16777215 && y >= 0 && y <= 65535 && z >= 0 && z <= 16777215)) return false;
        result = geo::encode({U(x + 0.5), U(y + 0.5), U(z + 0.5)});
        return true;
    }
};
// The fixture owns all the objects the test renderer visits. Each surface
// consists of two triangles, four quantized positions, and one cluster.
struct ShapeData {
    alignas(8) B mesh[144]{}, level[32]{}, model[64]{}, geometry[88]{}, buffer[64]{}, group[144]{};
    P mm = P(model), gg = P(geometry);
    struct {
        B header[geo::headerBytes]{};
        Q words[4]{};
    } data{};
    void init() {
        put(mesh, 0x50, P(level));
        put(level, 0, P(&mm));
        put(level, 8, W(1));
        put(model, 8, P(&gg));
        put(model, 16, W(1));
        put(geometry, 8, P(buffer));
        put(buffer, 12, W(4));
        put(buffer, 14, W(9));
        put(buffer, 24, P(&data));
        put(buffer, 56, Q(42));
        put(data.header, 0, U(0x4042));
        put(data.header, 108, U(1));
        put(data.header, 100, -.5f);
        put(data.header, 104, -.25f);
        put(data.header, 112, 1.f / 16777216);
        put(data.header, 116, 1.f / 16777216);
        put(data.header, 120, 1.f / 131072);
    }
};
struct Person {
    alignas(8) B look[96]{}, rows[3][272]{}, handler[0x168]{};
    draw::Fit fits[3]{};
    void init(ShapeData& a, B* ped, P identity) {
        put(ped, 32, identity);
        put(ped, 40, P(handler));
        put(ped, 48, B(3));
        put(look, 28, U(2));
        put(look, 32, P(rows));
        put(look, 40, U(2));
        put(look, 44, U(2));
        put(look, 48, P(fits));
        put(rows[0], 16, shrugId);
        put(rows[0], 28, shirtSlot);
        put(rows[0], 38, B(1));
        put(handler, 0x150, P(look));
        fits[0].rows[2] = {P(a.mesh), P(a.group), 0};
        fits[1].rows[2].model = P(a.group);
    }
};
struct Fixture {
    ShapeData data;
    alignas(8) B idx[64]{}, ib[64]{};
    P descriptor = P(idx);
    void init(double depth) {
        data.init();
        put(data.geometry, 64, P(&descriptor));
        put(idx, 8, U(16));
        put(idx, 12, W(4));
        put(idx, 14, W(8));
        put(idx, 24, P(ib));
        put(ib, 0, W(1));
        put(ib, 4, U(2));
        put(ib, 8, U(4));
        put(ib, 28, U(0 | (1 << 7) | (2 << 14)));
        put(ib, 32, U(1 | (2 << 7) | (3 << 14)));
        for (W i = 0; i < 4; i++)
            put(ib, 36 + 2 * i, i);
        put(data.data.header, 8, U((64 + 16) * 256 + 33));
        Quantizer q{};
        q.init(data.data.header);
        for (U j = 0; j < 4; j++)
            q.pack({j % 2 ? .020 : -.020, depth, j < 2 ? .230 : .255}, data.data.words[j]);
        put(data.buffer, 8, U(40));
    }
};
struct Sink {
    U calls{};
    P address{};
    U len{};
    Q word{};
    bool refuse = false;
    bool ready() const { return true; }
    bool sendRange(P p, U n) noexcept {
        ++calls;
        address = p;
        len = n;
        word = peek<Q>(p);
        return !refuse;
    }
};
struct SinkRef {
    Sink* sink;
    bool sendRange(P p, U n) const noexcept { return sink->sendRange(p, n); }
    bool ready() const noexcept { return sink->ready(); }
};
inline int panels() {
    Layout layout{};
    for (U tier = 0; tier < 4; ++tier) {
        EXPECT(layout.select(shrugId, tier) && layout.count == 1 && !layout.panels[0].groups);
        for (U key : {shrugId, 0xcbc49eb2u, 0xdb0a3d3du, 0xe6205369u}) {
            EXPECT(outerLayer(key) == shirtSlot && !tailoredCut(key));
            EXPECT(layout.select(key, tier) && layout.count == 1 &&
                   layout.panels[0].sig.index == shrug[tier].index);
        }
        EXPECT(layout.select(tankId, tier) && layout.count == 1 && layout.panels[0].triangles);
        EXPECT(layout.select(cropId, tier) && layout.panels[0].groups == 2);
        for (U key : {0x27b83944u, 0xebbac146u, 0x52b09050u, 0xd2240e19u})
            EXPECT(layout.select(key, tier) && layout.panels[0].sig.index == tankPanels[tier].sig.index);
        for (U key : {0xd39a8edcu, 0xc0af643du})
            EXPECT(layout.select(key, tier) && layout.panels[0].sig.index == cropPanels[tier].sig.index);
        for (U key : {0x1b72fd10u, 0xee2ca284u})
            EXPECT(layout.select(key, tier) && layout.panels[0].sig.index == openPanels[tier].sig.index);
        EXPECT(layout.select(shortsId, tier) && layout.panels[0].groups == 7);
        EXPECT(layout.count == (tier ? 1u : 2u));
        if (!tier) EXPECT(layout.panels[1].groups == 6 && layout.panels[1].section == 2);
        for (U item : {0x0fc8e536u, 0x821f49e1u, 0x32682a74u, 0x93dded5eu})
            EXPECT(layout.select(item, tier) && layout.count == 2 && !layout.panels[0].groups);
    }
    EXPECT(!layout.select(0x1234, 0) && !layout.select(tankId, 4));
    {
        constexpr U sku = 0x9a1f0031;
        vf_layer_profile_v1 info{VF_LAYER_ABI, 1, sku, tankId, tankId, tankLayer, VF_LAYER_TOP, 0};
        EXPECT(interpret(sku, tankLayer, info).key == sku);
        info.cut = tankId;
        EXPECT(interpret(sku, tankLayer, info).key == tankId);
        EXPECT(interpret(sku, shortsLayer, info).key == sku);
        info.actor = 2;
        EXPECT(interpret(sku, tankLayer, info).key == sku);
        info.actor = 1;
        info.layer = VF_LAYER_INNER_TOP;
        EXPECT(interpret(sku, tankLayer, info).key == sku);
        info.slot = meshLayer;
        info.cut = 0;
        EXPECT(interpret(sku, meshLayer, info).layer == VF_LAYER_INNER_TOP);
        info.slot = innerTopSlot;
        info.cut = 0x76d331dc;
        EXPECT(interpret(sku, innerTopSlot, info).key == 0x76d331dc);
        info.abi = 2;
        EXPECT(interpret(sku, innerTopSlot, info).key == sku);
    }
    // The local front solve is available for registered stock cuts and VF
    // templates. Unknown IDs, inappropriate slots and accessories opt out.
    EXPECT(upperCandidate(0x18cd978d, tankLayer, 0) && upperCandidate(0x2cb6e427, cropLayer, 0));
    EXPECT(upperCandidate(0x55001546, hoodLayer, 0) && upperCandidate(0x7bfeb245, coatLayer, 0));
    EXPECT(upperCandidate(0x07e3474a, dressLayer, 0) && upperCandidate(0xc0af643d, cropLayer, 0));
    EXPECT(!upperCandidate(0x18cd978d, cropLayer, 0) && !upperCandidate(0x76d331dc, tankLayer, 0));
    EXPECT(!upperCandidate(0x1234, tankLayer, 0) && !upperCandidate(0x03473c39, meshLayer, 0));
    EXPECT(!upperCandidate(0x1234, tankLayer, VF_LAYER_ACCESSORY));
    EXPECT(upperCandidate(0x1234, tankLayer, VF_LAYER_TOP));
    EXPECT(upperCandidate(0x1234, dressLayer, VF_LAYER_ONE_PIECE));
    EXPECT(!upperCandidate(0x1234, shortsLayer, VF_LAYER_TOP));
    EXPECT(rank(tankLayer) < rank(hoodLayer) && rank(hoodLayer) < rank(coatLayer));
    EXPECT(fixedDrape(shortsId, 0x77eeec25) && fixedDrape(tankId, 0x4dceeff5));
    EXPECT(!fixedDrape(cropId, 0x76d331dc) && !fixedDrape(tankId, 0x76d331dc));
    EXPECT(pairSettings(0xcbc49eb2, 0x76d331dc).motion > 3.);
    EXPECT(pairSettings(0x18cd978d, 0x76d331dc).frontOnly);
    EXPECT(pairSettings(cropId, 0x76d331dc).frontOnly);
    EXPECT(pairSettings(tankId, 0x76d331dc).limit <= 10.);
    EXPECT(!pairSettings(shrugId, 0x76d331dc).frontOnly);
    EXPECT(pairSettings(0x2cb6e427, 0x4dceeff5).frontOnly);
    Controller scheduler{true};
    scheduler.selected.outer = shortsId;
    for (U row = 0; row < scheduler.selected.outside.size(); ++row)
        scheduler.selected.outside[row] = P(&scheduler.uploads[row]);
    for (U t = 0; t < 32; ++t) {
        const auto now = ULONGLONG(t) * 2000;
        EXPECT(scheduler.readyAt(now) && scheduler.cursor == 0);
        scheduler.attempts[0].failed(now, true, true);
        EXPECT(scheduler.readyAt(now) && scheduler.cursor == 1);
    }
    EXPECT(scheduler.attempts[0].tries == 32);
    auto nextColor = scheduler.selected;
    nextColor.outer = 0xee2ca284;
    scheduler.choose(nextColor);
    EXPECT(scheduler.readyAt(62000) && scheduler.cursor == 0);
    for (U i = 0; i < 8; i++)
        scheduler.attempts[0].failed(i * 1500, false, false);
    EXPECT(scheduler.readyAt(99000) && scheduler.cursor == 1);
    for (auto& step : scheduler.uploads)
        step.complete = true;
    EXPECT(!scheduler.readyAt(999999));
    EXPECT(clearance(false, 0x76d331dc).limit == 11.5 && clearance(false, 0xc8e155f7).spread == 35.);
    EXPECT(clearance(false, 0x4dceeff5).limit == 14. && clearance(true, 0x76d331dc).limit == 14.);
    EXPECT(!tailoredCut(shrugId) && !tailoredCut(0x0fc8e536));
    std::vector<B> omit;
    Surface cloth{{{-140, -115, 151},
                   {135, -115, 156},
                   {0, 0, 450},
                   {-19, -156, 153},
                   {12, -164, 171},
                   {7, -144, 192},
                   {102, -70, 258},
                   {120, -50, 346},
                   {104, 34, 441},
                   {102, -70, 258},
                   {120, -58, 261},
                   {108, -50, 280},
                   {-119, -54, 259},
                   {-124, -58, 300},
                   {-111, 69, 443}},
                  {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {9, 10, 11}, {12, 13, 14}}};
    Panel spec{{}, 0, 2, 9, 3};
    EXPECT(Islands{}.select(cloth, tankId, spec, omit));
    EXPECT(omit == std::vector<B>({0, 0, 1, 1, 1}));
    EXPECT(!Islands{}.select(cloth, cropId, spec, omit));
    spec.points++;
    EXPECT(!Islands{}.select(cloth, tankId, spec, omit));
    spec.points--;
    cloth.points[9].x += .08;
    EXPECT(!Islands{}.select(cloth, tankId, spec, omit));
    cloth.points[9] = cloth.points[6];
    cloth.faces.push_back({1, 7, 8});
    EXPECT(!Islands{}.select(cloth, tankId, spec, omit));
    Surface shorts{{{-193, -146, -204},
                    {180, -110, -188},
                    {1, 127, 91},
                    {123, -75, 42},
                    {165, -46, 71},
                    {173, -32, -53},
                    {-137, -112, 82},
                    {135, -122, 77},
                    {-20, 19, -75},
                    {-136, -63, 54},
                    {-130, -60, 61},
                    {-131, -54, 66},
                    {-136, -118, 20},
                    {-115, -112, 17},
                    {-111, -109, -2}},
                   {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {9, 10, 11}, {12, 13, 14}}};
    spec.groups = 3;
    EXPECT(Islands{}.select(shorts, shortsId, spec, omit));
    EXPECT(omit == std::vector<B>({0, 1, 1, 1, 0}));
    // Two neighbouring triangle words share one 64-bit write. Verify
    // cluster bits on the second word and all surrounding metadata.
    std::vector<B> ib(96);
    put(ib.data(), 0, W(2));
    put(ib.data(), 4, U(4));
    for (U i = 0; i < 4; ++i)
        put(ib.data(), 44 + 4 * i, U((i > 1 ? 1u << 21 : 0u) | (i + 1) | (14 << 7) | (23 << 14)));
    auto saved = ib;
    std::vector<geo::Delta> diff;
    EXPECT(maskedWords(ib, {0, 1, 1, 0}, diff) && diff.size() == 1 && diff[0].index == 6);
    EXPECT(diff[0].before == field<Q>(ib.data(), 48));
    put(ib.data(), 48, diff[0].after);
    EXPECT(field<U>(ib.data(), 48) == 2 * 0x4081u);
    EXPECT(field<U>(ib.data(), 52) == ((1u << 21) | 3 * 0x4081u));
    put(ib.data(), 48, diff[0].before);
    EXPECT(ib == saved);
    EXPECT(!maskedWords(ib, {0, 0, 0, 0}, diff) && !maskedWords(ib, {1}, diff));
    ib.resize(48);
    EXPECT(!maskedWords(ib, {0, 0, 0, 1}, diff));
    printf("PASS full panels, weld checks, straps, trim, fasteners, knot, waistband, adjacent faces and "
           "cluster IDs\n");
    return 0;
}
struct Capture {
    P index{};
    mutable U calls{}, maskedCalls{}, cleanCalls{};
    U at{};
    bool ready() const { return true; }
    bool open(P) const { return true; }
    bool sendRange(P ptr, U) const {
        ++calls;
        if (ptr == index) {
            const auto v = peek<U>(ptr + 28);
            if (v == 0)
                ++maskedCalls;
            else if (v == (1u << 7 | 2u << 14))
                ++cleanCalls;
        }
        return at != calls;
    }
};
inline int optionalLevels() {
    // Recorded upper combination while browsing the lower rack. Only the
    // identity and slot are needed to check the missing far-level path.
    Controller c{};
    c.selected.outer = 0xcbc49eb2;
    c.selected.inner = 0x9f022ee9;
    c.selected.physical = shirtSlot;
    c.selected.innerPhysical = innerTopSlot;
    Fixture shirt{}, lining{};
    shirt.init(-.110);
    c.selected.outside[0] = P(shirt.data.mesh);
    for (U i = 0; i < 100; ++i)
        EXPECT(!c.readyAt(i * 500));
    c.selected.inside[0] = P(lining.data.mesh);
    c.selected.outside[1] = P(shirt.data.mesh);
    c.selected.inside[1] = P(lining.data.mesh);
    EXPECT(c.selected.drawable(1) && c.selected.drawable(2) && !c.selected.drawable(3));
    c.selected.outside[1] = c.selected.inside[1] = 0;
    EXPECT(c.selected.drawable(3));
    Capture sink{};
    U logged = 0;
    vise_host_api_v1 api{};
    api.ctx = &logged;
    api.log = [](void* ctx, vise_log_level_t, vise_str_view_t) { ++*static_cast<U*>(ctx); };
    Bridge host{};
    host.api = &api;
    geo::Roster roster{};
    for (U i = 0; i < 20; ++i) {
        const auto now = ULONGLONG(i) * 1000;
        EXPECT(c.readyAt(now) && c.cursor == 3);
        c.transient = false;
        EXPECT(!c.inspect(host, roster, sink, now) && c.transient);
        c.attempts[3].failed(now, true, false);
        auto reordered = c.selected;
        ++reordered.topSlot;
        c.choose(reordered);
        EXPECT(!c.readyAt(now + 40));
    }
    EXPECT(!logged && !sink.calls && c.attempts[3].tries == 20);
    printf("PASS skipped absent distant layers and retained silent stream retries across rack changes\n");
    return 0;
}
inline int multipart() {
    Fixture one, two, base;
    one.init(-.110);
    two.init(-.109);
    base.init(-.111);
    put(two.data.buffer, 56, Q(43));
    put(base.data.buffer, 56, Q(44));
    Combination job{};
    job.sections = 2;
    U i = 0;
    for (auto* row : {&one, &two}) {
        Parts p{};
        EXPECT(p.find(P(row->data.mesh), 0));
        auto& piece = job.outer[i++];
        EXPECT(piece.original.fetch(p));
        piece.proof.bind(piece.original);
    }
    LiningParts parts{};
    EXPECT(parts.read(P(base.data.mesh), 0) && job.collect(parts) && job.intact());
    EXPECT(job.fitLayers(false) && job.modified == 8 && job.metrics.after.contacts == 0);
    auto& a = job.outer[0];
    EXPECT(maskedWords(a.original.ib, {1, 0}, a.trim));
    for (U stop = 0; stop < 4; ++stop) {
        Capture capture{P(one.ib)};
        capture.at = stop;
        AppliedCut batch{};
        bool paused = false;
        const auto result = batch.apply(job, capture, [] { return true; }, paused);
        EXPECT(!paused && job.intact() && result == (!stop) && batch.complete == result);
        EXPECT(batch.active() == result);
        if (!stop) {
            EXPECT(capture.calls == 3 && capture.maskedCalls == 1 && capture.cleanCalls == 0);
            EXPECT(batch.restore(capture) && !batch.active() && capture.calls == 6);
        }
        EXPECT(capture.maskedCalls == capture.cleanCalls && job.intact());
    }
    bool paused = false;
    Capture capture{P(one.ib)};
    AppliedCut batch{};
    U valid = 0;
    EXPECT(!batch.apply(job, capture, [&]() { return ++valid < 3; }, paused));
    EXPECT(!paused && !batch.active() && capture.maskedCalls == 1 && capture.cleanCalls == 1 && job.intact());
    EXPECT(batch.apply(job, capture, [] { return true; }, paused));
    capture.at = capture.calls + 1;
    EXPECT(!batch.restore(capture) && batch.active());
    EXPECT(batch.restore(capture) && !batch.active() && job.intact());
    // A shirt with no trim recipe may change only the positions of
    // its owned draw. A damaged section disqualifies the transaction.
    Combination variable{};
    variable.sections = 2;
    for (U j = 0; j < 2; ++j) {
        auto& dst = variable.outer[j];
        dst.original = job.outer[j].original;
        EXPECT(dst.cloth() && dst.trim.empty());
        auto sample = dst;
        sample.original.mesh.points[1].y = 830.;
        EXPECT(!sample.cloth());
        sample = dst;
        sample.original.words.pop_back();
        EXPECT(!sample.cloth());
    }
    EXPECT(variable.collect(parts));
    EXPECT(variable.fitLayers(false, 0x76d331dc, 0x18cd978d) && variable.intact() && variable.modified == 8);
    EXPECT(variable.removed == 0 && !variable.trimOnly(0x18cd978d));
    for (const auto& part : variable.outer)
        EXPECT(part.trim.empty());
    EXPECT(variable.metrics.after.contacts == 0 && variable.metrics.maxMove <= 7.01);
    auto fallback = variable;
    for (U j = 0; j < 2; ++j) {
        auto& part = fallback.outer[j];
        EXPECT(maskedWords(part.original.ib, {1, 0}, part.trim));
        part.hidden = 1;
    }
    EXPECT(fallback.trimOnly(cropId) && fallback.intact() && fallback.removed == 2);
    EXPECT(!fallback.layers && !fallback.modified && fallback.inside.points.empty());
    EXPECT(fallback.outer[0].positions.empty() && fallback.outer[1].positions.empty());
    AppliedCut many{};
    many.sections[maxSections - 1].changed = true;
    EXPECT(many.active());
    Combination fixed{};
    fixed.sections = 2;
    for (U j = 0; j < 2; ++j) {
        auto& dst = fixed.outer[j];
        dst.original = job.outer[j].original;
        dst.proof.bind(dst.original);
        EXPECT(maskedWords(dst.original.ib, {1, 0}, dst.trim));
        dst.hidden = 1;
    }
    EXPECT(!fixed.detach(shrugId));
    fixed.outer[0].positions = job.outer[0].positions;
    EXPECT(!fixed.detach(shortsId));
    fixed.outer[0].positions.clear();
    EXPECT(fixed.detach(shortsId) && fixed.intact() && fixed.removed == 2 && !fixed.modified);
    EXPECT(!fixed.fitLayers(true) && !fixed.fitLayers(false));
    Capture noStretch{P(one.ib)};
    EXPECT(batch.apply(fixed, noStretch, [] { return true; }, paused));
    EXPECT(noStretch.calls == 2 && noStretch.maskedCalls == 1 && !batch.sections[0].changed &&
           !batch.sections[1].changed);
    EXPECT(batch.restore(noStretch) && noStretch.calls == 4 && noStretch.cleanCalls == 1);
    EXPECT(job.intact() && fixed.intact());
    Controller controller{true};
    // Simulate a private close-up with only the distant resource now
    // shared. The close-up must stay masked even after dozens of ticks.
    Combination nearJob{}, distantJob{};
    nearJob.sections = distantJob.sections = 1;
    nearJob.outer[0] = fixed.outer[0];
    distantJob.outer[0] = fixed.outer[1];
    EXPECT(nearJob.detach(shortsId) && distantJob.detach(shortsId));
    EXPECT(controller.uploads[0].apply(nearJob, noStretch, [] { return true; }, paused));
    EXPECT(controller.uploads[3].apply(distantJob, noStretch, [] { return true; }, paused));
    // Missing or malformed inner geometry must not cause a visible trim
    // reset every half second. It can arrive on the same model later.
    const auto masked = noStretch.calls;
    controller.uploads[3].deferred = true;
    controller.selected.inside[0] = P(base.data.mesh);
    auto privateDraw = [](const Parts&) { return true; };
    put(base.data.mesh, 0x50, P{});
    for (U pass = 0; pass < 10; ++pass)
        EXPECT(controller.revalidate(noStretch, privateDraw));
    put(base.data.mesh, 0x50, P(base.data.level));
    put(base.ib, 0, W{});
    EXPECT(controller.revalidate(noStretch, privateDraw));
    EXPECT(controller.uploads[3].active() && noStretch.calls == masked);
    put(base.ib, 0, W(1));
    EXPECT(controller.revalidate(noStretch, privateDraw));
    EXPECT(!controller.uploads[3].complete && noStretch.calls == masked + 1);
    EXPECT(controller.uploads[3].apply(distantJob, noStretch, [] { return true; }, paused));
    const auto prior = noStretch.calls;
    auto nearOnly = [&](const Parts& p) { return p.mesh == P(one.data.mesh); };
    for (U n = 0; n < 40; ++n)
        EXPECT(controller.revalidate(noStretch, nearOnly));
    EXPECT(controller.uploads[0].complete && controller.uploads[0].active() &&
           !controller.uploads[3].complete && !controller.uploads[3].active() &&
           noStretch.calls == prior + 1);
    EXPECT(controller.uploads[0].restore(noStretch) && noStretch.calls == prior + 2);
    EXPECT(noStretch.maskedCalls == noStretch.cleanCalls && nearJob.intact() && distantJob.intact());
    printf("PASS immediate color-change retry, long-lived conflicts and independent near / far retirement\n");
    printf("PASS fixed silhouettes for all three trim families, zero position edits and two independent "
           "section masks\n");
    printf(
        "PASS combined fit, original index and position streams, interruption, partial refusal and retry\n");
    return 0;
}
inline int flexiblePair() {
    Fixture coat, under;
    coat.init(-.110);
    under.init(-.111);
    Quantizer wider{};
    EXPECT(wider.init(coat.data.data.header));
    for (U i = 0; i < 4; ++i)
        EXPECT(wider.pack({i % 2 ? .030 : -.030, -.110, i < 2 ? .221 : .268}, coat.data.data.words[i]));
    put(under.data.buffer, 56, Q(44));
    auto pair = [&](Combination& job) {
        Parts a{};
        LiningParts parts{};
        job.sections = 1;
        return a.find(P(coat.data.mesh), 0) && job.outer[0].original.fetch(a) && job.outer[0].cloth() &&
               parts.read(P(under.data.mesh), 0) && job.collect(parts) && job.intact();
    };
    Combination job{};
    EXPECT(pair(job));
    EXPECT(job.fitLayers(false, 0x76d331dc, 0x18cd978d, true));
    EXPECT(job.modified == 4 && job.compression.moved == 4 && job.compression.maximum <= 5.42);
    EXPECT(job.metrics.after.contacts == 0 && job.metrics.maxMove <= 7.02);
    EXPECT(job.lining[0].positions.size() == 4 && job.lining[0].trim.empty() && job.intact());
    for (U refusal = 0; refusal < 3; ++refusal) {
        Capture capture{};
        capture.at = refusal;
        AppliedCut pass{};
        bool paused = false;
        EXPECT(pass.apply(job, capture, [] { return true; }, paused) == !refusal);
        EXPECT(job.intact() && !paused && pass.active() == !refusal);
        if (!refusal) {
            EXPECT(pass.lining[0].active() && pass.sections[0].active());
            EXPECT(capture.calls == 2 && pass.restore(capture) && capture.calls == 4);
        } else
            EXPECT(capture.calls == refusal * 2);
        EXPECT(!pass.active() && job.intact());
    }
    {
        Handoff h{};
        h.arm(100);
        EXPECT(!h.take(499) && h.take(500) && !h.take(501));
        h.arm(700);
        EXPECT(!h.take(3000));
        Capture replay{};
        Active panel{};
        EXPECT(panel.apply(job.outer[0], replay) == geo::Result::sent);
        EXPECT(panel.refresh(job.outer[0], replay) == geo::Result::sent && replay.calls == 2);
        EXPECT(panel.refresh(job.lining[0], replay) == geo::Result::changed);
        auto wrong = job.outer[0];
        wrong.proof.indices[0] ^= 1;
        EXPECT(panel.refresh(wrong, replay) == geo::Result::changed);
        wrong = job.outer[0];
        wrong.positions[1].index = 0;
        Active empty{};
        EXPECT(empty.apply(wrong, replay) == geo::Result::invalid && !empty.active());
        EXPECT(empty.restore(replay) && replay.calls == 2);
        EXPECT(panel.restore(replay) && replay.calls == 3 && job.intact());
        EXPECT(panel.refresh(job.outer[0], replay) == geo::Result::changed && replay.calls == 3);
        printf(
            "PASS provider handoff once, stale or different panel skipped, malformed request never sent\n");
    }
    Controller c{};
    Capture capture{};
    EXPECT(c.uploads[0].apply(job, capture, [] { return true; }, c.paused));
    EXPECT(c.revalidate(capture, [&](const Parts& p) { return p.mesh != P(under.data.mesh); }));
    EXPECT(!c.uploads[0].active() && !c.uploads[0].complete && capture.calls == 4);
    U stable = 0;
    EXPECT(!c.uploads[0].apply(job, capture, [&] { return ++stable != 3; }, c.paused));
    EXPECT(capture.calls == 6 && !c.uploads[0].active() && job.intact() && !c.paused);
    // A pressure-free fallback stays on screen while the inner mesh is
    // busy, then yields once to a new solve when it becomes private.
    c.uploads[0].complete = true;
    c.uploads[0].deferred = true;
    c.uploads[0].blocked = job.lining[0].original.parts;
    EXPECT(c.revalidate(capture, [](const Parts&) { return false; }) && c.uploads[0].complete);
    EXPECT(c.revalidate(capture, [](const Parts&) { return true; }) && !c.uploads[0].complete);
    Combination stock{};
    EXPECT(pair(stock) && stock.fitLayers(false, 0x76d331dc, 0x18cd978d, false));
    EXPECT(stock.lining[0].positions.empty() && stock.modified == 4);
    // Two open sides of a waistband. Only the two vertices covered
    // by the fabric are pressed, and only on the correct hip.
    for (double sign : {-1., 1.}) {
        Quantizer cloth{}, bow{};
        EXPECT(cloth.init(coat.data.data.header) && bow.init(under.data.data.header));
        for (U i = 0; i < 4; ++i) {
            EXPECT(cloth.pack({sign * .145, i % 2 ? .030 : -.065, i < 2 ? .004 : .059},
                              coat.data.data.words[i]));
            EXPECT(
                bow.pack({sign * .152, i % 2 ? .004 : -.052, i < 2 ? .023 : .070}, under.data.data.words[i]));
        }
        Combination waist{};
        EXPECT(pair(waist) && waist.fitLayers(true, 0x6c1c0671, 0xdaf6ac13, true));
        EXPECT(waist.compression.moved == 2 && waist.compression.covered == 2);
        EXPECT(waist.outer[0].positions.empty() && !waist.modified && !waist.metrics.maxMove);
        EXPECT(waist.lining[0].positions.size() == 2 && waist.intact());
        for (const auto& diff : waist.lining[0].positions) {
            EXPECT(diff.index < 2 && bow.unpack(diff.after).x * sign < .141);
        }
        EXPECT(c.uploads[0].apply(waist, capture, [] { return true; }, c.paused));
        EXPECT(c.uploads[0].active() && !c.uploads[0].sections[0].active());
        EXPECT(c.uploads[0].restore(capture) && waist.intact());
    }
    EXPECT(detail({{-55., 44., 388.}, {36., 85., 501.}}, false) == Region::neck);
    EXPECT(detail({{-34., 69., 112.}, {-3., 84., 199.}}, false) == Region::rear);
    EXPECT(detail({{-71., -138., 234.}, {63., -133., 241.}}, false) == Region::bridge);
    EXPECT(detail({{-137., -139., 226.}, {-57., -78., 342.}}, false) == Region::cloth);
    EXPECT(detail({{-142., -109., -162.}, {139., 110., 58.}}, true) == Region::cloth);
    EXPECT(detail({{137., -46., -96.}, {182., 23., 62.}}, true) == Region::hip);
    printf("PASS dual-sided fit, hip bows, exposed tips, private draws, rollback after either refusal and "
           "stale preview cancellation\n");
    return 0;
}
inline int hostSession() {
    // Same physical slot while changing source, active layer or registry
    // ownership. No renderer or installed game is needed for these ticks.
    const Bridge bridge{};
    Fixture top{}, lining{};
    top.init(-.110);
    lining.init(-.111);
    put(lining.data.buffer, 56, Q(43));
    Quantizer q{};
    EXPECT(q.init(top.data.data.header));
    for (U i = 0; i < 4; ++i)
        EXPECT(q.pack({i % 2 ? .030 : -.030, -.110, i < 2 ? .221 : .268}, top.data.data.words[i]));
    alignas(8) B pool[80]{}, actors[2][256]{}, id[160]{};
    alignas(8) U marks[2] = {3, 0};
    put(id, 96, Costume::lucia);
    put(pool, 0, P(actors));
    put(pool, 8, U(256));
    put(pool, 12, U(2));
    put(pool, 40, P(marks));
    put(pool, 48, U(1));
    Person person{};
    person.init(top.data, actors[0], P(id));
    for (auto& row : person.rows) {
        put(row, 20, baseState);
        put(row, 24, baseState);
    }
    constexpr U model = 0x9a1f0031u;
    put(person.rows[0], 16, model);
    put(person.rows[0], 28, tankLayer);
    put(person.rows[1], 16, U(0x76d331dc));
    put(person.rows[1], 28, innerTopSlot);
    person.fits[1].rows[2].model = P(lining.data.mesh);
    geo::Roster roster{};
    EXPECT(roster.init(P(actors), P(pool)));
    auto& view = geo::presentation;
    view.refresh(geo::View::world);
    Capture sink{};
    Controller upper{};
    upper.update(bridge, 0, sink, roster);
    EXPECT(!upper.owns && !sink.calls);
    Item item{};
    item.sku = model;
    item.sale.anchor = item.base = tankId;
    item.layer = Layer::top;
    item.source = Source::model;
    EXPECT(vf::win::layers.put(&item, item, tankLayer));
    // Original models have no cut identity. The same template must not
    // trigger a bundled strap mask on a creator's new model.
    EXPECT(garment(model, tankLayer).key == model);
    EXPECT(!garment(model, cropLayer).layer);
    view.refresh(geo::View::unknown);
    upper.update(bridge, 32, sink, roster);
    EXPECT(!upper.owns && !sink.calls);
    view.refresh(geo::View::world);
    upper.update(bridge, 64, sink, roster);
    EXPECT(upper.owns && upper.uploads[0].active() && upper.uploads[0].complete && sink.calls == 2);
    EXPECT(!upper.uploads[0].sections[0].masked);
    EXPECT(upper.uploads[0].sections[0].original.intact() && upper.uploads[0].lining[0].original.intact());
    for (U i = 0; i < 60; ++i)
        upper.update(bridge, 80 + i * 40, sink, roster);
    EXPECT(upper.uploads[0].active() && sink.calls == 2);
    // A second draw of this actor references the same surface.
    auto& owner = upper.uploads[0].sections[0].original.part;
    person.fits[2] = person.fits[0];
    for (U offset : {28u, 40u, 44u})
        put(person.look, offset, U(3));
    EXPECT(!exclusive(roster, upper.selected, owner));
    for (U offset : {28u, 40u, 44u})
        put(person.look, offset, U(2));
    EXPECT(exclusive(roster, upper.selected, owner));
    vf::win::layers.erase(&item);
    upper.update(bridge, 2600, sink, roster);
    EXPECT(!upper.owns && !upper.uploads[0].active() && sink.calls == 4);
    item.source = Source::restyle;
    EXPECT(vf::win::layers.put(&item, item, tankLayer));
    EXPECT(garment(model, tankLayer).key == tankId);
    upper.update(bridge, 2700, sink, roster);
    // A real restyle must pass the stock fingerprint, too.
    EXPECT(upper.owns && !upper.uploads[0].active() && sink.calls == 4);
    vf::win::layers.erase(&item);
    item.source = Source::provider;
    item.base = item.sale.anchor = shrugId;
    put(person.rows[0], 28, shirtSlot);
    EXPECT(vf::win::layers.put(&item, item, shirtSlot));
    upper.update(bridge, 2800, sink, roster);
    EXPECT(upper.owns && upper.uploads[0].active() && sink.calls == 6);
    EXPECT(!upper.handoff.scheduled); // Correct provider template, synthetic geometry.
    // Selecting another item with no garment geometry or an unknown SKU
    // must release both previously uploaded surfaces exactly once.
    put(person.rows[1], 16, U(0x1234));
    upper.update(bridge, 2900, sink, roster);
    upper.update(bridge, 3000, sink, roster);
    EXPECT(!upper.owns && sink.calls == 8);
    vf::win::layers.erase(&item);
    put(person.rows[1], 16, U(0x76d331dc));
    put(person.rows[0], 16, U(0x18cd978d));
    put(person.rows[0], 28, tankLayer);
    upper.update(bridge, 3100, sink, roster);
    EXPECT(upper.owns && upper.uploads[0].active() && sink.calls == 10);
    // The distant shirt may be present while its lining has no far draw.
    // Neither a missing row nor a partial descriptor should restart the
    // near fit as the lower rack moves the actor's rows around.
    Fixture farTop{}, farLining{};
    farTop.init(-.110);
    farLining.init(-.111);
    std::memcpy(farTop.data.data.words, top.data.data.words, sizeof(top.data.data.words));
    put(farTop.data.buffer, 56, Q(44));
    put(farLining.data.buffer, 56, Q(45));
    person.fits[0].rows[0].model = P(farTop.data.mesh);
    upper.update(bridge, 3200, sink, roster);
    EXPECT(!upper.attempts[3].tries && !upper.readyAt(12000) && sink.calls == 10);
    put(farLining.data.mesh, 0x50, P{});
    person.fits[1].rows[0].model = P(farLining.data.mesh);
    upper.update(bridge, 3300, sink, roster);
    EXPECT(upper.attempts[3].tries == 1 && upper.attempts[3].blocked && sink.calls == 10);
    std::swap(person.rows[0], person.rows[1]);
    std::swap(person.fits[0], person.fits[1]);
    upper.update(bridge, 3340, sink, roster);
    EXPECT(upper.selected.topSlot == 1 && upper.attempts[3].due == 3380 && sink.calls == 10);
    put(farLining.data.mesh, 0x50, P(farLining.data.level));
    upper.update(bridge, 3380, sink, roster);
    EXPECT(upper.uploads[0].active() && upper.uploads[3].active() && sink.calls == 12);
    person.fits[0].rows[0].model = P(lining.data.mesh);
    upper.update(bridge, 3420, sink, roster);
    EXPECT(upper.uploads[0].active() && !upper.uploads[3].active() && sink.calls == 14);
    person.fits[0].rows[0].model = 0;
    upper.update(bridge, 3460, sink, roster);
    EXPECT(upper.uploads[0].active() && !upper.uploads[3].active() && sink.calls == 14);
    marks[0] = 7;
    EXPECT(!roster.stable());
    upper.update(bridge, 3600, sink, roster);
    EXPECT(!upper.owns && !upper.uploads[0].active() && sink.calls == 16);
    put(id, 96, Q(0));
    EXPECT(!roster.init(P(actors), P(pool)));
    geo::Display display{};
    EXPECT(!display.open(P(actors)) && !display.ready());
    EXPECT(!display.sendRange(P(top.data.data.words), sizeof(top.data.data.words)));
    tick(bridge, 3700, U(geo::View::fitting));
    EXPECT(geo::presentation.view == geo::View::unknown);
    stop(bridge);
    printf("PASS registered model, restyle and provider, unknown views, actor retirement and idle frames\n");
    return 0;
}
// This enumerates supported item/slot pairs on a synthetic actor. It
// checks dispatch only. The surfaces are fixed triangles, not game assets.
inline int stockDispatch() {
    U count = 0, sides = 0, trimmed = 0;
    alignas(8) B rig[160]{}, ped[256]{};
    put(rig, 96, Costume::lucia);
    Fixture one, two;
    one.init(-.110);
    two.init(-.111);
    put(two.data.buffer, 56, Q(43));
    Person person{};
    person.init(one.data, ped, P(rig));
    for (auto& row : person.rows) {
        put(row, 20, baseState);
        put(row, 24, baseState);
    }
    person.fits[1].rows[2].model = P(two.data.mesh);

    for (const auto& category : supported::wardrobe) {
        const auto slot = category.slot;
        EXPECT(slot && !category.ids.empty());
        EXPECT(std::is_sorted(category.ids.begin(), category.ids.end()));
        EXPECT(std::adjacent_find(category.ids.begin(), category.ids.end()) == category.ids.end());
        for (const auto id : category.ids) {
            for (const auto& other : supported::wardrobe)
                if (other.slot != slot) EXPECT(!knownLayer(id, other.slot));
            auto role = knownLayer(id, slot);
            EXPECT(role && role != VF_LAYER_ACCESSORY);
            ++count;
            if (tailoredCut(id)) ++trimmed;
            const bool inner = role == VF_LAYER_INNER_TOP || role == VF_LAYER_INNER_BOTTOM;
            for (bool lower : {false, true}) {
                const bool includes =
                    lower ? role == VF_LAYER_INNER_BOTTOM || role == VF_LAYER_BOTTOM
                          : role == VF_LAYER_INNER_TOP || role == VF_LAYER_TOP || role == VF_LAYER_OUTERWEAR;
                if (!includes && role != VF_LAYER_ONE_PIECE) continue;
                ++sides;
                put(person.rows[0], 16, inner ? (lower ? 0xdaf6ac13u : 0x18cd978du) : id);
                put(person.rows[0], 28, inner ? (lower ? shortsLayer : tankLayer) : slot);
                put(person.rows[1], 16, inner ? id : (lower ? 0x6c1c0671u : 0x76d331dcu));
                put(person.rows[1], 28, inner ? slot : (lower ? lowerLayer : innerTopSlot));
                Choice choice{};
                EXPECT(choice.resolve(P(ped), lower) && choice.stable());
                EXPECT((inner ? choice.inner : choice.outer) == id);
                put(rig, 96, Q(0));
                EXPECT(!choice.stable());
                put(rig, 96, Costume::lucia);
            }
        }
    }
    EXPECT(count == 1496 && sides == 1644 && trimmed == 25);
    printf("PASS %u stock identities, %u side selections and %u trim candidates on synthetic actors\n", count,
           sides, trimmed);
    return 0;
}

inline int run() {
    EXPECT(!stockDispatch());
    EXPECT(!panels() && !optionalLevels() && !multipart() && !flexiblePair() && !hostSession());
    Fixture outer{}, inner{};
    outer.init(-.110);
    inner.init(-.111);
    Parts a{}, b{};
    EXPECT(a.find(P(outer.data.mesh), 0) && b.find(P(inner.data.mesh), 0));
    EXPECT(a.shares(b));
    put(inner.data.buffer, 56, Q(43));
    EXPECT(b.find(P(inner.data.mesh), 0));
    EXPECT(a.count == 4 && b.count == 4 && !a.shares(b));
    Snapshot top{}, bra{};
    EXPECT(top.fetch(a) && bra.fetch(b) && !top.verifyNear());
    for (Q endpoint : {Q(0), Q(0xffffffffffffffffull), Q(0x1234abcdef445566ull)}) {
        auto p = top.quant.unpack(endpoint);
        Q repacked = 0;
        V v{p.x * 1000, p.y * 1000, p.z * 1000};
        EXPECT(top.packed(v, repacked) && repacked == endpoint);
        v.y = top.quant.base.y * 1000 - .001;
        EXPECT(!top.packed(v, repacked));
    }
    EXPECT(!recognised(top, shrug[0]));
    EXPECT(top.mesh.faces.size() == 2 && top.mesh.faces[1][2] == 3);
    Proof under{};
    under.bind(bra);
    Active state{};
    state.original.bind(top);
    EXPECT(under.intact() && state.original.intact());
    Edits plan{};
    EXPECT(plan.make(top, bra.mesh) && plan.diff.size() == 4 && plan.metrics.before.contacts == 2);
    EXPECT(plan.metrics.after.contacts == 0 && plan.metrics.maxMove > 4);
    Sink sink{};
    SinkRef uploadTo{&sink};
    EXPECT(upload(a.positions(), a.count, plan.diff, uploadTo) == geo::Result::sent);
    EXPECT(sink.calls == 1 && sink.len == 32 && sink.address == a.positions() && sink.word != top.words[0]);
    EXPECT(under.intact() && state.original.intact());
    state.changed = true;
    EXPECT(state.restore(uploadTo) && sink.calls == 2 && sink.word == top.words[0] && !state.changed);
    EXPECT(state.restore(uploadTo) && sink.calls == 2);
    sink.refuse = true;
    EXPECT(upload(a.positions(), a.count, plan.diff, uploadTo) == geo::Result::refused);
    EXPECT(under.intact() && state.original.intact() && sink.calls == 3);
    sink.refuse = false;
    auto bad = plan.diff;
    bad.back().before++;
    EXPECT(upload(a.positions(), a.count, bad, uploadTo) == geo::Result::changed);
    EXPECT(state.original.intact() && sink.calls == 3);
    bad[1].index = 0;
    EXPECT(upload(a.positions(), a.count, bad, uploadTo) == geo::Result::invalid);
    state.changed = true;
    outer.data.data.words[0]++;
    EXPECT(!state.original.intact() && state.restore(uploadTo) && sink.calls == 3);
    outer.data.data.words[0]--;
    EXPECT(state.original.intact());
    auto damaged = top.ib;
    std::vector<drape::Face> f;
    for (U offset : {0u, 4u, 8u, 16u, 28u, 36u}) {
        damaged = top.ib;
        damaged[offset] = 0xff;
        EXPECT(!decodeFaces(damaged, 4, f));
    }
    for (U n = 0; n < 44; n++) {
        damaged.assign(top.ib.begin(), top.ib.begin() + n);
        EXPECT(!decodeFaces(damaged, 4, f));
    }
    put(outer.data.buffer, 8, U(39));
    EXPECT(!a.same());
    put(outer.data.buffer, 8, U(40));
    EXPECT(a.same());
    alignas(8) B id[168]{}, ped[256]{};
    put(id, 96, Costume::lucia);
    Person actor{};
    actor.init(outer.data, ped, P(id));
    Choice c{};
    EXPECT(!c.resolve(P(ped)));
    put(actor.rows[1], 16, U(0x4dceeff5));
    put(actor.rows[1], 28, innerTopSlot);
    for (auto& row : actor.rows) {
        put(row, 20, baseState);
        put(row, 24, baseState);
    }
    actor.fits[1].rows[2].model = P(inner.data.mesh);
    EXPECT(c.resolve(P(ped)) && c.stable() && c.inner == 0x4dceeff5);
    EXPECT(aliases(P(actor.look), a) && aliases(P(actor.look), b));
    {
        // A wardrobe clone can keep an earlier, unlayered shrug while the
        // actual player has confirmed the two-section lace piece. An actor
        // outside this one preview must never acquire shared access.
        using geo::View;
        EXPECT(geo::decodeView(0x56460101u) == View::world);
        EXPECT(geo::decodeView(0x56460102u) == View::fitting);
        EXPECT(geo::decodeView(3) == View::unknown);
        alignas(8) B pool[80]{}, actors[2][256]{};
        alignas(8) U marks[2] = {3, 7};
        put(pool, 0, P(actors));
        put(pool, 8, U(256));
        put(pool, 12, U(2));
        put(pool, 40, P(marks));
        put(pool, 48, U(1));
        Person live{}, copy{};
        live.init(outer.data, actors[0], P(id));
        copy.init(outer.data, actors[1], P(id));
        for (auto person : {&live, &copy})
            for (auto& row : person->rows) {
                put(row, 20, baseState);
                put(row, 24, baseState);
            }
        put(live.rows[1], 16, U(0x9f022ee9));
        put(live.rows[1], 28, innerTopSlot);
        live.fits[1].rows[2].model = P(inner.data.mesh);
        geo::Roster r{};
        EXPECT(r.init(P(actors[0]), P(pool)));
        Choice current{};
        auto& view = geo::presentation;
        view.refresh(View::world);
        EXPECT(pick(r, current) && current.actor == P(actors[0]) && current.inner == 0x9f022ee9);
        EXPECT(!exclusive(r, current, a));
        view.refresh(View::fitting);
        EXPECT(!pick(r, current));
        const auto seen = view.last;
        EXPECT(seen.valid() && seen.actor == P(actors[1]));
        put(copy.rows[1], 16, U(0x76d331dc));
        put(copy.rows[1], 28, innerTopSlot);
        copy.fits[1].rows[2].model = P(inner.data.mesh);
        EXPECT(pick(r, current) && current.actor == P(actors[1]) && current.inner == 0x76d331dc);
        EXPECT(exclusive(r, current, a) && !exclusive(r, current, b));
        put(copy.rows[1], 16, U(0));
        put(copy.rows[1], 28, U(0));
        copy.fits[1].rows[2].model = P(outer.data.group);
        view.refresh(View::world);
        EXPECT(pick(r, current) && current.actor == P(actors[0]) && current.inner == 0x9f022ee9);
        EXPECT(exclusive(r, current, a));
        marks[1] = 9;
        EXPECT(!exclusive(r, current, a));
        marks[1] = 7;
        EXPECT(exclusive(r, current, a));
        put(actors[1], 48, B(2));
        EXPECT(!exclusive(r, current, a));
        put(actors[1], 48, B(3));
        EXPECT(!view.retained({}) && view.retained(seen));
        view.refresh(View::fitting);
        EXPECT(!view.last.valid());
        view.refresh(View::unknown);
        EXPECT(!exclusive(r, current, a));
    }
    Choice other = c;
    other.inner = 0x9f022ee9;
    EXPECT(!c.sameOutfit(other));
    put(actor.rows[1], 16, U(0x9f022ee9));
    EXPECT(!c.stable() && other.stable());
    actor.fits[1].rows[2].model = P(outer.data.mesh);
    EXPECT(!c.resolve(P(ped)));
    actor.fits[1].rows[2].model = P(inner.data.mesh);
    put(actor.rows[0], 16, shrugId);
    EXPECT(c.resolve(P(ped)) && c.stable());
    put(actor.rows[0], 16, U(0xcbc49eb2));
    put(actor.rows[1], 16, U(0x76d331dc));
    EXPECT(c.resolve(P(ped)) && c.stable());
    Choice mirror = c;
    mirror.actor = P(id);
    Choice earlier = c;
    earlier.inner = 0;
    EXPECT(mirror.previewOf(earlier, a, P(ped)));
    EXPECT(!mirror.previewOf(earlier, a, P(id)) && !mirror.previewOf(earlier, b, P(ped)));
    EXPECT(!c.previewOf(earlier, a, P(ped)));
    earlier.outer = tankId;
    EXPECT(!mirror.previewOf(earlier, a, P(ped)));
    put(actor.rows[1], 28, meshLayer);
    EXPECT(!c.resolve(P(ped)));
    put(actor.rows[1], 16, U(0x03473c39));
    EXPECT(c.resolve(P(ped)) && c.stable());
    put(actor.rows[1], 28, U(0));
    EXPECT(!c.resolve(P(ped)));
    put(actor.rows[0], 16, U(0x1234));
    EXPECT(!c.resolve(P(ped)));
    for (auto item : {std::pair{0x18cd978du, tankLayer}, std::pair{0x2cb6e427u, cropLayer},
                      std::pair{0x55001546u, hoodLayer}, std::pair{0x7bfeb245u, coatLayer}}) {
        put(actor.rows[0], 16, item.first);
        put(actor.rows[0], 28, item.second);
        put(actor.rows[1], 16, U(0x76d331dc));
        put(actor.rows[1], 28, innerTopSlot);
        EXPECT(c.resolve(P(ped)) && c.stable() && c.physical == item.second && c.outer == item.first);
        const auto initial = c;
        put(actor.rows[0], 24, U(0xfa675a1e));
        EXPECT(c.resolve(P(ped)) && !initial.sameOutfit(c));
        put(actor.rows[0], 24, baseState);
        put(actor.rows[1], 28, U(0));
        EXPECT(!c.resolve(P(ped)));
    }
    put(actor.rows[0], 16, U(0xc0af643d));
    put(actor.rows[0], 28, cropLayer);
    put(actor.rows[1], 16, U(0x76d331dc));
    put(actor.rows[1], 28, innerTopSlot);
    EXPECT(c.resolve(P(ped)));
    auto changedPair = c;
    changedPair.inner = 0x4dceeff5;
    EXPECT(!changedPair.sameOutfit(c) && !changedPair.sameTrim(c, a));
    changedPair.actor = P(id);
    changedPair.inner = 0;
    changedPair.inside = {};
    EXPECT(changedPair.previewOf(c, a, P(ped)));
    changedPair.physical = hoodLayer;
    EXPECT(!changedPair.previewOf(c, a, P(ped)));
    EXPECT(fixedDrape(tankId, 0xb5623f1a) && !fixedDrape(tankId, 0x9f022ee9));
    for (U key : {tankId, cropId, shortsId, 0x0fc8e536u}) {
        const bool bottom = key == shortsId;
        put(actor.rows[0], 16, key);
        put(actor.rows[0], 28, outerLayer(key));
        put(actor.rows[1], 16, U(bottom ? 0x6c1c0671 : 0x4dceeff5));
        put(actor.rows[1], 28, bottom ? lowerLayer : innerTopSlot);
        EXPECT(c.resolve(P(ped), bottom) && c.stable());
        if (bottom) {
            Choice same = c;
            same.outer = 0x1b72fd10;
            same.inner = 0;
            EXPECT(!c.sameOutfit(same) && c.sameTrim(same, a));
            same.inner = c.inner;
            EXPECT(c.sameOutfit(same));
            same.outside[0] = P(inner.data.mesh);
            EXPECT(!c.sameOutfit(same) && c.sameTrim(same, a));
            same.outside[2] = P(inner.data.mesh);
            EXPECT(!c.sameTrim(same, a));
            same = c;
            same.outer = tankId;
            EXPECT(!c.sameOutfit(same) && !c.sameTrim(same, a));
            same = c;
            ++same.outerState;
            EXPECT(!c.sameOutfit(same) && !c.sameTrim(same, a));
            same = c;
            Parts unknown = a;
            unknown.lodLevel = 4;
            EXPECT(!c.sameTrim(same, unknown));
        }
        EXPECT(!c.resolve(P(ped), !bottom));
        put(actor.rows[1], 16, bottom ? stockLower : 0x28d00594u);
        EXPECT(c.resolve(P(ped), bottom) == tailoredCut(key));
        put(actor.rows[1], 28, U(0));
        EXPECT(c.resolve(P(ped), bottom) == tailoredCut(key));
    }
    for (auto garmentCase : {std::pair{0xdaf6ac13u, shortsLayer}, std::pair{0xd5fff6bfu, skirts},
                             std::pair{0x07e3474au, dressLayer}, std::pair{0x490cc29cu, swimLayer},
                             std::pair{0x38f46105u, trainingLayer}, std::pair{0x918af9f1u, jeansLayer}}) {
        const auto key = garmentCase.first;
        put(actor.rows[0], 16, key);
        put(actor.rows[0], 28, garmentCase.second);
        put(actor.rows[1], 16, U(0x6c1c0671));
        put(actor.rows[1], 28, lowerLayer);
        EXPECT(c.resolve(P(ped), true) && c.stable() && c.bottomHalf && c.inner == 0x6c1c0671);
        auto copy = c;
        copy.actor = P(id);
        EXPECT(copy.previewLining(c, b, P(ped)) && !copy.previewLining(c, a, P(ped)));
        const auto both = c;
        put(actor.rows[0], 28, U(0));
        EXPECT(!c.resolve(P(ped), true) && c.resolve(P(ped), true, true) && c.stable(true));
        EXPECT(copy.previewLining(c, b, P(ped)) && !c.sameOutfit(both));
        put(actor.rows[1], 16, U(0x03a335c5));
        EXPECT(c.resolve(P(ped), true, true) && !copy.previewLining(c, b, P(ped)));
        put(actor.rows[0], 28, garmentCase.second);
        EXPECT(c.resolve(P(ped), true) && !c.sameOutfit(both));
        put(actor.rows[1], 16, stockLower);
        EXPECT(!c.resolve(P(ped), true));
    }
    EXPECT(!lowerCandidate(0x063f7dd9, trainingLayer, 0) && !lowerCandidate(0x76d331dc, shortsLayer, 0));
    EXPECT(lowerCandidate(0x31605944, jeansLayer, 0) && lowerCandidate(0xe1881f42, jeansLayer, 0));
    EXPECT(!lowerCandidate(0x31605944, shortsLayer, 0) && !lowerCandidate(0xe1881f42, trainingLayer, 0));
    EXPECT(lowerCandidate(0x1234, jeansLayer, VF_LAYER_BOTTOM) &&
           !lowerCandidate(0x1234, jeansLayer, VF_LAYER_TOP));
    EXPECT(lowerCandidate(0x1234, dressLayer, VF_LAYER_ONE_PIECE));
    EXPECT(!lowerCandidate(0x1234, trainingLayer, VF_LAYER_INNER_BOTTOM));
    {
        constexpr U sku = 0x9a1f0031;
        vf_layer_profile_v1 info{VF_LAYER_ABI, 1, sku, shortsId, shortsId, shortsLayer, VF_LAYER_BOTTOM, 0};
        EXPECT(interpret(sku, shortsLayer, info).layer == VF_LAYER_BOTTOM);
        info.slot = lowerLayer;
        info.layer = VF_LAYER_INNER_BOTTOM;
        info.base = 0x6c1c0671;
        EXPECT(interpret(sku, lowerLayer, info).layer == VF_LAYER_INNER_BOTTOM);
        info.cut = info.base;
        EXPECT(interpret(sku, lowerLayer, info).key == info.base);
    }
    printf("PASS paired garment selection, unrelated cut, changed inner, shared data, meshlet bounds, "
           "temporary upload, comparison failure, retirement and exact restoration\n");
    return 0;
}

// Optional release check. Supply local renderer paths as arguments. The
// images are mapped as data only, without invoking any renderer code.
int checkRenderer(const wchar_t* path) {
    const auto* r = geo::matchFile(path);
    EXPECT(r);
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    EXPECT(file != INVALID_HANDLE_VALUE);
    HANDLE section = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    CloseHandle(file);
    EXPECT(section);
    const auto* base = static_cast<const B*>(MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0));
    CloseHandle(section);
    EXPECT(base);
    EXPECT(!geo::Display::textMatches(P(base), r));
    B data[geo::maxRoutine]{};
    EXPECT(bytes(P(base) + r->upload, data, r->uploadBytes));
    EXPECT(geo::digest(data, r->uploadBytes, r->uploadHash));
    data[r->uploadBytes - 1] ^= 1;
    EXPECT(!geo::digest(data, r->uploadBytes, r->uploadHash));
    EXPECT(bytes(P(base) + r->caller, data, r->callerBytes));
    EXPECT(geo::digest(data, r->callerBytes, r->callerHash));
    // The three RIP-relative loads must resolve to consecutive window
    // pointers. The last relative call must reference this profile's upload.
    const auto ref = [&](U i) { return int64_t(r->caller) + i + 4 + field<int32_t>(data, i); };
    EXPECT(r->callerBytes > 134);
    for (U i = 0; i < 3; ++i) EXPECT(ref(86 + 10 * i) == int64_t(r->globals + 8 * i));
    const U call = r->callerBytes - 16;
    EXPECT(data[call - 1] == 0xe8 && ref(call) == int64_t(r->upload));
    data[call] ^= 1;
    EXPECT(!geo::digest(data, r->callerBytes, r->callerHash));
    EXPECT(UnmapViewOfFile(base));
    std::printf("PASS %s renderer identity, routine integrity and window references\n", r->name);
    return 0;
}
} // namespace
int wmain(int argc, wchar_t** argv) {
    EXPECT(!geo::matchFile(nullptr) && !geo::matchFile(L""));
    EXPECT(!geo::fileMatch(GetModuleHandleW(nullptr)));
    for (int i = 1; i < argc; ++i) EXPECT(checkRenderer(argv[i]) == 0);
    return run();
}
