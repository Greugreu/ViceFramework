// SPDX-License-Identifier: MPL-2.0
#include "../src/win/layer_registry.hpp"
#include <iostream>
#include <initializer_list>
using namespace vf;
namespace {
unsigned checks{};
void check(bool value, int line) {
    ++checks;
    if (!value) throw Error("layer test failed at line " + std::to_string(line));
}
#define CHECK(x) check(bool(x), __LINE__)
using Row = vf_clothing_row_v1;
using Request = vf_wardrobe_request_v1;
using Plan = vf_wardrobe_plan_v1;
constexpr Row piece(Id k, Layer layer, Id family, Id slot, Id bundle = 0) {
    return {k, normalFit, slot, family, Id(layer), 0, bundle, 1};
}
constexpr auto top = piece(0xcbc49eb2, Layer::top, 1, 0x1b3e549c);
constexpr auto mesh = piece(0x0fc8e536, Layer::top, 10, 0x34596ce1, 0x28d00594);
constexpr auto band = piece(0x28d00594, Layer::underTop, 2, 0xa997270c);
constexpr auto bikini = piece(0x76d331dc, Layer::underTop, 2, 0xa997270c);
constexpr auto shorts = piece(0xee2ca284, Layer::bottom, 3, 0x917311a8, 0x41102f7b);
constexpr auto bottom = piece(0x77eeec25, Layer::underBottom, 4, 0x768bc00a);
constexpr auto nativeBottom = piece(0x41102f7b, Layer::underBottom, 4, 0x768bc00a);
constexpr auto dress = piece(0x07e3474a, Layer::onePiece, 3, 0xe067789f);
constexpr auto jacket = piece(0x10, Layer::outerwear, 5, 0xb82d0dba);
constexpr auto ring = piece(0x11, Layer::accessory, 6, 0x7939aa29);
constexpr auto replacement = piece(0x12, Layer::underTop, 2, 0xa997270c);
Request request(std::initializer_list<Row> before, std::initializer_list<Row> incoming, Id remove = 0) {
    Request r{};
    r.abi = VF_LAYER_ABI;
    r.action = remove ? VF_LAYER_REMOVE : VF_LAYER_COMPOSE;
    r.selected = remove;
    r.before_count = Id(before.size());
    r.incoming_count = Id(incoming.size());
    std::copy(before.begin(), before.end(), r.before);
    std::copy(incoming.begin(), incoming.end(), r.incoming);
    return r;
}
Plan run(const Request& r, Id expected = VF_LAYER_CHANGE) {
    Plan out{};
    out.count = 8;
    CHECK(planLayers(r, out) == expected);
    CHECK(out.abi == (expected == VF_LAYER_REJECT ? 0u : VF_LAYER_ABI));
    CHECK((out.count > 0) == (expected == VF_LAYER_CHANGE));
    return out;
}
void removePieces() {
    for (auto pair : {std::pair{top, bikini}, std::pair{shorts, bottom}}) {
        const auto [outer, inner] = pair;
        for (auto direction : {true, false}) {
            const Row last = direction ? outer : inner, prior = direction ? inner : outer;
            const auto one = run(request({last}, {prior}, last.item));
            CHECK(one.count == 1 && one.edits[0].remove_item == prior.item && !one.edits[0].add_item);
            const auto refused = run(request({last}, {last}, last.item));
            CHECK(refused.count == 1 && refused.edits[0].remove_item == last.item);
            run(request({last}, {}, last.item), VF_LAYER_KEEP);
            run(request({last, prior, ring}, {prior, ring}, last.item), VF_LAYER_KEEP);
            const auto kept = run(request({last, prior, ring}, {ring}, last.item));
            CHECK(kept.count == 1 && kept.edits[0].add_item == prior.item);
            // The very same input during Wear must carry the missing layer.
            const auto wear = run(request({last}, {prior}));
            CHECK(wear.count == 1 && wear.edits[0].add_item == last.item);
        }
    }
    run(request({ring, top}, {top, ring}, ring.item));
    run(request({top, bikini}, {bikini}, shorts.item), VF_LAYER_REJECT);
    run(request({top, bottom}, {shorts}, top.item), VF_LAYER_REJECT);
    run(request({top, bikini, bottom}, {top, bikini}, bikini.item), VF_LAYER_REJECT);
    // The wardrobe can reissue a *pair* when only one checked row
    // remains. Refuse changes to real opposite-side pieces or accessories.
    constexpr auto tank = piece(0x18cd978d, Layer::top, 1, 0x3f50f104);
    constexpr auto cuffs = [] {
        auto row = piece(0xdaf6ac13, Layer::bottom, 3, 0x917311a8);
        row.fit = 0x0ca9532a;
        return row;
    }();
    for (const auto& last : {tank, cuffs, bikini, bottom, jacket, dress}) {
        for (const auto& lhs : {tank, bikini}) {
            for (const auto& rhs : {cuffs, bottom}) {
                const auto p = run(request({last, ring}, {lhs, rhs, ring}, last.item));
                CHECK(p.count == 2 && p.edits[0].remove_item == lhs.item && p.edits[0].side == 1);
                CHECK(p.edits[1].remove_item == rhs.item && p.edits[1].side == 2);
                CHECK(!p.edits[0].add_item && !p.edits[1].add_item);
                const auto q = run(request({last}, {rhs, lhs}, last.item));
                CHECK(q.count == 2 && q.edits[0].remove_item == rhs.item &&
                      q.edits[1].remove_item == lhs.item);
            }
        }
        run(request({last}, {tank, cuffs, ring}, last.item), VF_LAYER_REJECT);
        run(request({last, ring}, {tank, cuffs}, last.item), VF_LAYER_REJECT);
    }
    const auto fallback = run(request({cuffs, jacket}, {jacket, top, cuffs}, cuffs.item));
    CHECK(fallback.count == 2 && fallback.edits[0].remove_item == top.item &&
          fallback.edits[1].remove_item == cuffs.item);
    const auto opposite = run(request({tank, cuffs}, {cuffs, bottom}, tank.item));
    CHECK(opposite.count == 1 && opposite.edits[0].remove_item == bottom.item);
    run(request({tank, bottom}, {tank, cuffs}, tank.item), VF_LAYER_REJECT);
    run(request({cuffs, bikini}, {tank, cuffs}, cuffs.item), VF_LAYER_REJECT);
    run(request({ring}, {tank, cuffs}, ring.item), VF_LAYER_REJECT);
    run(request({tank}, {tank, cuffs}), VF_LAYER_KEEP);
    run(request({cuffs}, {tank, cuffs}), VF_LAYER_KEEP);
    auto lost = request({top, bikini}, {}, bikini.item);
    lost.before[0].eligible = 0;
    run(lost, VF_LAYER_REJECT);
}
void mix() {
    const auto both = run(request({bikini, bottom}, {mesh, band, shorts, nativeBottom}));
    CHECK(both.count == 2 && both.edits[0].remove_item == band.item &&
          both.edits[0].add_item == bikini.item && both.edits[1].add_item == bottom.item);
    const auto noExtras = run(request({}, {mesh, band, shorts, nativeBottom}));
    CHECK(noExtras.count == 2 && !noExtras.edits[0].add_item && !noExtras.edits[1].add_item);
    run(request({band}, {mesh, band}), VF_LAYER_KEEP);
    run(request({top, bikini}, {top}), VF_LAYER_KEEP);
    run(request({top, bikini, shorts}, {top, replacement, shorts}), VF_LAYER_KEEP);
    const auto keep = run(request({jacket, top, bikini, shorts, ring}, {replacement, shorts, ring}));
    CHECK(keep.count == 2 && keep.edits[0].add_item == jacket.item && keep.edits[1].add_item == top.item);
    CHECK(run(request({top}, {jacket})).edits[0].add_item == top.item);
    CHECK(run(request({jacket}, {top})).edits[0].add_item == jacket.item);
    const auto all = run(request({top, bikini}, {jacket}));
    CHECK(all.count == 2 && all.edits[0].add_item == bikini.item && all.edits[1].add_item == top.item);
    CHECK(run(request({jacket, top}, {mesh})).edits[0].add_item == jacket.item);
    run(request({jacket, top}, {mesh, jacket}), VF_LAYER_KEEP);
    run(request({top}, {jacket, dress}), VF_LAYER_KEEP);
    run(request({dress}, {shorts}), VF_LAYER_KEEP);
    // The second choice must work in either order. The dress is one
    // garment even when the game drops it along with both inner layers.
    CHECK(run(request({jacket}, {dress})).edits[0].add_item == jacket.item);
    CHECK(run(request({dress}, {jacket})).edits[0].add_item == dress.item);
    const auto covered = run(request({dress, bikini, bottom}, {jacket}));
    CHECK(covered.count == 3 && covered.edits[0].add_item == bikini.item &&
          covered.edits[1].add_item == dress.item && covered.edits[2].add_item == bottom.item);
    run(request({dress}, {jacket, shorts}), VF_LAYER_KEEP);
    run(request({dress}, {jacket, top}), VF_LAYER_KEEP);
    run(request({dress, jacket}, {jacket}, dress.item), VF_LAYER_KEEP);
    run(request({dress, jacket}, {dress}, jacket.item), VF_LAYER_KEEP);
    auto unavailable = request({dress}, {jacket});
    unavailable.before[0].eligible = 0;
    run(unavailable, VF_LAYER_KEEP);
    auto overlap = request({dress}, {jacket});
    overlap.before[0].group = overlap.incoming[0].group = 14;
    run(overlap, VF_LAYER_REJECT);
    // When the native preview keeps only one of two outer garments
    // while changing a base layer, preserve the other eligible choice.
    CHECK(run(request({dress, jacket}, {jacket, bottom})).edits[0].add_item == dress.item);
    CHECK(run(request({dress, jacket}, {dress, bikini})).edits[0].add_item == jacket.item);
    run(request({dress, jacket}, {top, bottom, jacket}), VF_LAYER_KEEP);
    run(request({dress, jacket}, {shorts, bikini, jacket}), VF_LAYER_KEEP);
    run(request({dress, jacket}, {dress, bottom}, jacket.item), VF_LAYER_CHANGE);
    auto x = run(request({dress, bottom}, {bikini}));
    CHECK(x.count == 2 && x.edits[0].add_item == dress.item && x.edits[1].add_item == bottom.item);
    auto shared = request({top}, {bikini});
    shared.before[0].group = shared.incoming[0].group = 99;
    run(shared, VF_LAYER_REJECT);
    shared.incoming[0].slot = shared.before[0].slot;
    run(shared, VF_LAYER_KEEP);
    run(request({bikini, replacement}, {top}), VF_LAYER_REJECT);
    run(request({top}, {top, top}), VF_LAYER_REJECT);
    auto bad = request({mesh}, {band});
    bad.abi++;
    run(bad, VF_LAYER_REJECT);
    bad.abi--;
    bad.incoming_count = VF_LAYER_ROWS + 1;
    run(bad, VF_LAYER_REJECT);
    bad.incoming_count = 1;
    bad.before[0].layer = 255;
    run(bad, VF_LAYER_REJECT);
}
// Compare the plan's result to the player's selection, including identical
// proposals that would otherwise put a removed garment back on.
void replayOutfits() {
    constexpr std::array pieces{mesh, bikini, shorts, bottom};
    const auto apply = [&](unsigned before, unsigned action, bool removing) {
        auto q = request({ring}, {ring}, removing ? pieces[action].item : 0);
        const auto side = action / 2;
        for (unsigned i = 0; i < pieces.size(); ++i) {
            if (!(before & (1u << i))) continue;
            q.before[q.before_count++] = pieces[i];
            if (i / 2 != side) q.incoming[q.incoming_count++] = pieces[i];
        }
        // Wear drops the covered layer or the garment over it. On Remove
        // the game may try to reuse either a previous item or the checked
        // item itself, even when the user has already removed its partner.
        if (removing) {
            const unsigned other = action ^ 1u;
            q.incoming[q.incoming_count++] = pieces[(before & (1u << other)) ? action : other];
        } else {
            q.incoming[q.incoming_count++] = pieces[action];
            if (!(action & 1u)) q.incoming[q.incoming_count++] = side == 0 ? band : nativeBottom;
        }
        Plan edits{};
        const Id status = planLayers(q, edits);
        CHECK(status == VF_LAYER_KEEP || status == VF_LAYER_CHANGE);
        std::map<Id, Id> after;
        for (unsigned i = 0; i < q.incoming_count; ++i)
            after.emplace(q.incoming[i].item, q.incoming[i].fit);
        for (unsigned i = 0; i < edits.count; ++i) {
            const auto& e = edits.edits[i];
            if (e.remove_item) {
                CHECK(after.at(e.remove_item) == e.remove_fit);
                after.erase(e.remove_item);
            }
            if (e.add_item) CHECK(after.emplace(e.add_item, e.add_fit).second);
        }
        const unsigned expected = before ^ (1u << action);
        CHECK(after.at(ring.item) == ring.fit);
        after.erase(ring.item);
        for (unsigned i = 0; i < pieces.size(); ++i) {
            if (expected & (1u << i)) {
                CHECK(after.at(pieces[i].item) == pieces[i].fit);
                after.erase(pieces[i].item);
            }
        }
        CHECK(after.empty());
        return expected;
    };
    unsigned runs = 0;
    std::array<unsigned, 4> wear{0, 1, 2, 3};
    do {
        auto remove = std::array<unsigned, 4>{0, 1, 2, 3};
        do {
            unsigned mask = 0;
            for (auto i : wear)
                mask = apply(mask, i, false);
            CHECK(mask == 15u);
            for (auto i : remove)
                mask = apply(mask, i, true);
            CHECK(mask == 0);
            ++runs;
        } while (std::next_permutation(remove.begin(), remove.end()));
    } while (std::next_permutation(wear.begin(), wear.end()));
    CHECK(runs == 576);
}
void independentAccessories() {
    constexpr auto heels = piece(0x8fc8b43fu, Layer::accessory, 7, 0xd7c6baddu);
    constexpr auto shoes = [] {
        auto r = piece(0x509d9c53u, Layer::accessory, 7, 0xd7c6baddu);
        r.fit = 0x1e2f0834;
        return r;
    }();
    constexpr auto boots = piece(0x19, Layer::accessory, 7, 0x777ec6efu);
    constexpr auto socks = piece(0x1a, Layer::accessory, 8, 0x7b420f92u);
    for (auto fallback : {heels, shoes, boots}) {
        auto p = run(request({heels, socks, ring, top}, {socks, ring, top, fallback}, heels.item));
        CHECK(p.count == 1 && !p.edits[0].side && p.edits[0].remove_item == fallback.item);
        CHECK(p.edits[0].remove_fit == fallback.fit && p.edits[0].slot == fallback.slot &&
              !p.edits[0].add_item);
        p = run(request({heels, ring}, {fallback, ring, shorts, top}, heels.item));
        CHECK(p.count == 3 && !p.edits[0].side && p.edits[1].side == 2 && p.edits[2].side == 1);
    }
    // The game can change the fold of retained pants as the boots go off.
    auto cuffs = shorts;
    cuffs.fit = 0x0ca9532au;
    run(request({shoes, shorts}, {cuffs}, shoes.item), VF_LAYER_KEEP);
    auto off = run(request({boots, shorts}, {heels, cuffs}, boots.item));
    CHECK(off.count == 1 && off.edits[0].remove_item == heels.item);
    auto moved = cuffs;
    moved.slot = 100;
    run(request({boots, shorts}, {heels, moved}, boots.item), VF_LAYER_REJECT);
    run(request({shoes, socks}, {socks}, shoes.item), VF_LAYER_KEEP);
    run(request({shoes, socks}, {heels, socks}), VF_LAYER_KEEP);
    run(request({shoes, socks}, {heels}, shoes.item), VF_LAYER_REJECT);
    run(request({shoes}, {heels, ring}, shoes.item), VF_LAYER_REJECT);
    run(request({shoes}, {socks}, shoes.item), VF_LAYER_REJECT);
    auto malformed = request({shoes}, {shoes}, shoes.item);
    malformed.incoming[0].slot = boots.slot;
    run(malformed, VF_LAYER_REJECT);
    // Exhaust every removal order. Each request includes the previous
    // footwear or the selected item as a native replacement.
    const std::array looks = {top, bikini, shorts, bottom, shoes, ring};
    std::array order = {0, 1, 2, 3, 4, 5};
    unsigned sequences = 0;
    do {
        auto r = request({}, {});
        r.action = VF_LAYER_REMOVE;
        std::copy(looks.begin(), looks.end(), r.before);
        r.before_count = Id(looks.size());
        for (auto i : order) {
            r.selected = looks[i].item;
            r.incoming_count = r.before_count;
            std::copy_n(r.before, r.before_count, r.incoming);
            auto it = std::find_if(r.incoming, r.incoming + r.incoming_count,
                                   [&](auto& x) { return x.item == r.selected; });
            CHECK(it != r.incoming + r.incoming_count);
            if (r.selected == shoes.item) *it = boots;
            auto p = run(r);
            CHECK(p.count == 1 && p.edits[0].remove_item == it->item && !p.edits[0].add_item);
            r.before_count = Id(std::remove_if(r.before, r.before + r.before_count,
                                               [&](auto& x) { return x.item == r.selected; }) -
                                r.before);
        }
        CHECK(r.before_count == 0);
        ++sequences;
    } while (std::next_permutation(order.begin(), order.end()));
    CHECK(sequences == 720);
}
void sharedSlots() {
    // The logical role must agree in the manifest, live registry and
    // actor-specific lookup even on cuts that share a slot with an outer.
    win::LayerRegistry db;
    auto checkTemplate = [&](Id id, Id slot, Layer expected, Actor actor) {
        CHECK(inferLayer(id, id) == expected);
        CHECK(physicalLayer(slot, id) == expected);
        CHECK(compatibleLayer(expected, id, id, slot));
        Item item{};
        item.actor = actor;
        item.base = item.sale.anchor = id;
        item.sku = 99;
        CHECK(db.put(&item, item, slot));
        vf_layer_profile_v1 value{};
        CHECK(db.get(item.sku, value) && value.layer == Id(expected) && value.slot == slot);
        CHECK(value.actor == (actor == Actor::jason ? 2u : 1u));
        db.erase(&item);
        item.layer = expected == Layer::top ? Layer::underTop : Layer::top;
        CHECK(!db.put(&item, item, slot));
    };
    for (Id id : {0x2a8b7f69u, 0x7641dbfbu, 0xae080664u, 0xe244eee5u, 0xf4001253u})
        checkTemplate(id, 0x34596ce1, Layer::underTop, Actor::jason);
    for (Id id : {0x44dbe88bu, 0x569d8c0eu, 0x79cdd26eu, 0x8c207713u, 0xafa93e24u})
        checkTemplate(id, 0x4e347dc1, Layer::underBottom, Actor::jason);
    for (Id id : {0x20603c91u, 0x43420234u, 0x590d2dcau})
        checkTemplate(id, 0xac641c9a, Layer::outerwear, Actor::jason);
    checkTemplate(0x67350368, 0x7a4cdfc3, Layer::accessory, Actor::jason);
    checkTemplate(0x03473c39, 0x34596ce1, Layer::underTop, Actor::lucia);
    checkTemplate(0x7b0e2420, 0x96b79275, Layer::top, Actor::lucia);
    for (Id id : {0x02dad88bu, 0x5a98b754u, 0x6d3b06acu})
        checkTemplate(id, 0xa997270c, Layer::underTop, Actor::lucia);
    checkTemplate(0x063f7dd9, 0x4e347dc1, Layer::underBottom, Actor::lucia);
    checkTemplate(0xdb670846, 0xb26e035d, Layer::onePiece, Actor::lucia);
    checkTemplate(0xec90aa99, 0xac82ad6b, Layer::onePiece, Actor::lucia);
    CHECK(physicalLayer(0xb26e035d, 123) == Layer::automatic);
    CHECK(!compatibleLayer(Layer::automatic, 0x2a8b7f69, mesh.item, mesh.slot));
    CHECK(!compatibleLayer(Layer::underTop, 0x2a8b7f69, 0x2a8b7f69, 0x4e347dc1));
    CHECK(!compatibleLayer(Layer::underBottom, 0x44dbe88b, 0x44dbe88b, 0x34596ce1));
}
void profiles() {
    for (size_t i = 0; i < layerNames.size(); ++i)
        CHECK(parseLayer(layerNames[i]) == static_cast<Layer>(i));
    CHECK(!parseLayer("other") && !parseLayer("TOP"));
    CHECK(physicalLayer(0x34596ce1, 0x03473c39) == Layer::underTop);
    CHECK(physicalLayer(0x34596ce1, mesh.item) == Layer::top);
    CHECK(physicalLayer(0x4e347dc1, 0x063f7dd9) == Layer::underBottom);
    CHECK(physicalLayer(0x96b79275u) == Layer::top);
    CHECK(physicalLayer(0xac82ad6bu) == Layer::onePiece);
    for (auto slot : {0xd7c6baddu, 0x777ec6efu, 0x7b420f92u, 0x284f1925u, 0x7939aa29u, 0xaa762282u}) {
        CHECK(physicalLayer(slot) == Layer::accessory);
        CHECK(inferLayer(12, 12, slot) == Layer::accessory);
        CHECK(compatibleLayer(Layer::accessory, 12, 12, slot));
        CHECK(!compatibleLayer(Layer::top, 12, 12, slot));
        CHECK(!compatibleLayer(Layer::bottom, 12, 12, slot));
    }
    CHECK(physicalLayer(0xff998811) == Layer::automatic);
    CHECK(!compatibleLayer(Layer::bottom, top.item, top.item));
    CHECK(!compatibleLayer(Layer::automatic, top.item, bottom.item));
    CHECK(!compatibleLayer(Layer::top, 10, 11, bottom.slot));
    CHECK(compatibleLayer(Layer::top, 10, 11, top.slot));
    win::LayerRegistry db;
    vf_layer_profile_v1 value{};
    Item item{};
    item.sku = 99;
    item.base = item.sale.anchor = top.item;
    CHECK(db.put(&item, item, top.slot));
    CHECK(db.get(item.sku, value) && value.layer == VF_LAYER_TOP && value.base == top.item &&
          value.slot == top.slot && value.actor == 1);
    CHECK(!value.cut);
    Item other = item;
    CHECK(!db.put(&other, other, top.slot));
    db.erase(&other);
    CHECK(db.get(item.sku, value));
    db.erase(&item);
    CHECK(!db.get(item.sku, value) && !value.abi);
    item.source = Source::restyle;
    CHECK(db.put(&item, item, top.slot));
    CHECK(db.get(item.sku, value) && value.cut == top.item);
    db.erase(&item);
    item.source = Source::kit;
    item.donor = mesh.item;
    CHECK(db.put(&item, item, top.slot));
    CHECK(db.get(item.sku, value) && value.cut == mesh.item);
    db.erase(&item);
    item.layer = Layer::underTop;
    CHECK(!db.put(&item, item, top.slot));
}
} // namespace
int main() {
    try {
        removePieces();
        independentAccessories();
        mix();
        replayOutfits();
        profiles();
        sharedSlots();
        std::cout << checks << " layer checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
