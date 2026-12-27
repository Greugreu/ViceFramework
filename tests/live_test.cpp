// SPDX-License-Identifier: MPL-2.0
#include "../src/win/live/resolver.hpp"
#include <iostream>
#include <thread>
using namespace vf::win::live;
namespace {
int checks{};
void test(bool value, int line) {
    ++checks;
    if (!value) throw std::runtime_error("Live wardrobe check failed at " + std::to_string(line));
}
#define EXPECT(...) test(bool(__VA_ARGS__), __LINE__)
constexpr Row part(Key id, Key slot) {
    return classify(1, id, standard, slot).row;
}
constexpr auto tank = part(0xe0e0ab92, 0x3f50f104), bikini = part(0x76d331dc, 0xa997270c),
               mesh = part(0x0fc8e536, 0x34596ce1), band = part(0x28d00594, 0xa997270c),
               dress = part(0x07e3474a, 0xe067789f), bottom = part(0x77eeec25, 0x768bc00a),
               fallback = part(bottomDefault, 0x768bc00a), sneaker = part(0x509d9c53, 0xd7c6badd),
               boots = part(0x113, 0x777ec6ef), ring = part(0x117, 0x7939aa29),
               shorts = part(0x7010264d, 0x917311a8), coat = part(0x901, 0xb82d0dba),
               shrug = part(0xe7ff110d, 0x1b3e549c);
constexpr Actor player = 123;
constexpr auto preview = Route::preview, confirm = Route::confirm;
bool same(const Rows& a, const Rows& b) {
    return a.size() == b.size() && worn(a) == worn(b);
}
void catalogue() {
    EXPECT(sneaker.family == boots.family && boots.slot != sneaker.slot);
    EXPECT(sneaker.family != ring.family && mesh.bundled == band.item);
    EXPECT(sides(tank) == 1 && sides(bottom) == 2 && sides(dress) == 3 && !sides(ring));
    EXPECT(classify(1, 0x051239f9, standard, 0xb7174333).category == 0x290b0496);
    EXPECT(classify(1, 0x0bb17d98, standard, 0xb7174333).category == 0xdba10e76);
    EXPECT(classify(2, 0xfe635241, standard, 0xac82ad6b).category == 0xcbd6dce3);
    EXPECT(!classify(1, 1, standard, 0xb26e035d).row.item);
    EXPECT(!classify(1, bottomDefault, standard, mesh.slot).row.item);
    EXPECT(classify(2, 0x03473c39, standard, mesh.slot).row.layer == VF_LAYER_INNER_TOP);
    EXPECT(!classify(1, tank.item, 0, tank.slot).row.item);
    EXPECT(!classify(2, 42, standard, 0x999).row.item);
    vf_layer_profile_v1 prof{VF_LAYER_ABI, 1, 42, mesh.item, mesh.item, mesh.slot, VF_LAYER_TOP, 0};
    auto p = classify(1, 42, standard, mesh.slot, &prof);
    EXPECT(p.row.item == 42 && p.row.layer == VF_LAYER_TOP && p.row.bundled == band.item);
    EXPECT(!classify(2, 42, standard, mesh.slot, &prof).row.item);
    EXPECT(!classify(1, 42, standard, tank.slot, &prof).row.item);
    prof.layer = VF_LAYER_ACCESSORY;
    EXPECT(!classify(1, 42, standard, mesh.slot, &prof).row.item);
}
void actions() {
    Click click{tank.item, player, 100};
    EXPECT(click.take(preview, player, 111, {tank}) == tank.item);
    EXPECT(click.take(confirm, player, 120, {tank}) == tank.item);
    EXPECT(!click.take(confirm, player, 122, {tank}));
    for (auto action : {preview, confirm}) {
        for (auto& r : {tank, bikini, shorts, bottom, dress, coat, ring, sneaker, boots}) {
            auto out = plan({}, player, action, {r}, {r}, r.item, 120);
            EXPECT(out && out->rows.empty() && out->edits.size() == 1);
            out = plan({}, player, action, {r}, {}, r.item, 120);
            EXPECT(out && out->rows.empty() && out->edits.empty());
        }
        auto out = plan({}, player, action, {bikini, shorts}, {mesh, band, shorts}, 0, 125);
        EXPECT(out && same(out->rows, {bikini, mesh, shorts}));
        out = plan({}, player, action, {mesh, shorts}, {bikini, shorts}, 0, 125);
        EXPECT(out && same(out->rows, {bikini, mesh, shorts}));
        out = plan({}, player, action, {tank, bikini}, {}, bikini.item, 125);
        EXPECT(out && same(out->rows, {tank}));
        out = plan({}, player, action, {bottom}, {shorts}, bottom.item, 125);
        EXPECT(out && out->rows.empty());
        out = plan({}, player, action, {shorts}, {bottom}, shorts.item, 125);
        EXPECT(out && out->rows.empty());
        out = plan({}, player, action, {sneaker, ring}, {boots, ring}, sneaker.item, 125);
        EXPECT(out && same(out->rows, {ring}));
        out = plan({}, player, action, {ring}, {mesh, band, ring}, 0, 125);
        EXPECT(out && same(out->rows, {mesh, ring}));
        EXPECT(!plan({}, player, action, {sneaker}, {ring}, sneaker.item, 125));
        EXPECT(!plan({}, player, action, {sneaker}, {ring}, dress.item, 125));
        EXPECT(!plan({}, player, action, {tank, tank}, {}, tank.item, 125));
    }
    click = {tank.item, player, 100};
    EXPECT(!click.take(preview, player, 651, {tank}));
    click = {tank.item, player, 100};
    EXPECT(!click.take(confirm, player + 1, 101, {tank}));
    click = {tank.item, player, 100};
    EXPECT(!click.take(confirm, player, 99, {tank}));
    click = {tank.item, player, 100};
    EXPECT(!click.take(confirm, player, 101, {mesh}));
    click = {tank.item, player, 100};
    EXPECT(click.take(preview, player, 100, {tank}));
    EXPECT(!click.take(preview, player, 100, {tank}));
    EXPECT(!click.take(confirm, player, 100, {tank}));
}
void footwearReplay() {
    // Recorded sequence: remove athletic shoes, put on swimwear, then preview
    // a mesh top. The wardrobe suggested high tops and later a different sneaker.
    constexpr auto trainer = classify(1, 0x7e861573, 0x1e2f0834, 0xd7c6badd).row,
                   highTop = classify(1, 0xdc09f658, 0x1e2f0834, 0xd7c6badd).row,
                   teal = classify(1, 0x509d9c53, 0x1e2f0834, 0xd7c6badd).row,
                   meshTop = part(0x32682a74, 0x34596ce1);
    History h;
    auto drop = plan(h, player, confirm, {trainer, ring}, {ring}, trainer.item, 10);
    EXPECT(drop && footwear(trainer) && footwear(highTop) && footwear(teal));
    h.accept(std::move(*drop));
    auto swim = plan(h, player, confirm, {ring}, {ring, bikini}, 0, 10000);
    EXPECT(swim && swim->shoesCleared == player);
    h.accept(std::move(*swim));
    auto lower = plan(h, player, confirm, {ring, bikini}, {ring, bikini, bottom}, 0, 19000);
    EXPECT(lower && lower->shoesCleared == player);
    h.accept(std::move(*lower));
    const Rows base{ring, bikini, bottom};
    for (auto route : {preview, confirm}) {
        for (auto extra : {highTop, teal, trainer, boots}) {
            for (auto pick : {meshTop, shrug, tank, coat, shorts, dress}) {
                auto result = plan(h, player, route, base, {ring, bottom, pick, extra, bikini}, 0, 28000);
                EXPECT(result && same(result->rows, {ring, bottom, pick, bikini}));
                EXPECT(result->edits.size() == 1 && result->edits[0].remove_item == extra.item &&
                       result->edits[0].remove_fit == extra.fit);
            }
            auto direct = plan(h, player, route, base, {ring, bottom, extra, bikini}, 0, 28000);
            EXPECT(direct && same(direct->rows, {ring, bottom, extra, bikini}));
            auto outfit = plan(h, player, route, base, {ring, bottom, tank, shorts, extra, bikini}, 0, 28000);
            EXPECT(outfit && same(outfit->rows, {ring, bottom, tank, shorts, extra, bikini}));
        }
    }
    auto normal = plan(h, player, confirm, base, {ring, bottom, shrug, teal, bikini}, 0, 29000);
    EXPECT(normal && normal->shoesCleared == player && !any(normal->rows, footwear));
    h.accept(std::move(*normal));
    Rows withTop{ring, bikini, bottom, shrug};
    auto choose = plan(h, player, confirm, withTop, {ring, bikini, bottom, shrug, teal}, 0, 30000);
    EXPECT(choose && !choose->shoesCleared && any(choose->rows, footwear));
    h.accept(std::move(*choose));
    EXPECT(!h.shoesCleared);
}
void history() {
    History h;
    Rows outfit{bottom, bikini, shrug, shorts};
    auto from = outfit;
    from.push_back(sneaker);
    auto takeOff = plan(h, player, confirm, from, outfit, sneaker.item, 10);
    EXPECT(takeOff && takeOff->edits.empty());
    EXPECT(!h.state.evidence());
    auto stale = *takeOff;
    h.accept(std::move(*takeOff));
    EXPECT(h.state.evidence());
    auto show = plan(h, player, preview, outfit, {fallback, sneaker, dress}, 0, 200000);
    EXPECT(show && same(show->rows, {bikini, bottom, dress}) && show->edits.size() == 3);
    EXPECT(h.shoesCleared == player);
    // Hovered dress using a different fallback boot and a changed accessory
    // snapshot. Return to the shoe rack, where a deliberate selection wins.
    auto autoBoot = plan(h, player, preview, outfit, {boots, dress, fallback}, 0, 200044);
    EXPECT(autoBoot && same(autoBoot->rows, {bikini, bottom, dress}));
    auto different = plan(h, player, preview, {ring, shorts}, {sneaker, dress}, 0, 200060);
    EXPECT(different && same(different->rows, {dress}));
    auto direct = plan(h, player, preview, {dress}, {boots, dress}, 0, 200070);
    EXPECT(direct && same(direct->rows, {boots, dress}));
    auto already = plan(h, player, preview, {sneaker, tank}, {sneaker, dress}, 0, 200080);
    EXPECT(already && same(already->rows, {sneaker, dress}));
    auto independent = plan(h, player, preview, outfit, {boots, dress, ring}, 0, 200090);
    EXPECT(independent && same(independent->rows, {bikini, bottom, dress, boots, ring}));
    auto applyDress = plan(h, player, confirm, outfit, {fallback, sneaker, dress}, 0, 200100);
    EXPECT(applyDress && same(applyDress->rows, {bikini, bottom, dress}));
    auto both = plan(h, player, preview, outfit, {fallback, sneaker, dress, ring}, 0, 200100);
    EXPECT(both && same(both->rows, {bikini, bottom, dress, sneaker, ring}));
    auto choose = plan(h, player, confirm, outfit, from, 0, 200155);
    EXPECT(choose && same(choose->rows, from));
    auto other = plan(h, player + 1, preview, outfit, {fallback, sneaker, dress}, 0, 200240);
    EXPECT(other && same(other->rows, {bikini, bottom, dress, sneaker}));
    auto partial = plan(h, player, preview, outfit, {sneaker, bikini, bottom, shorts}, 0, 200250);
    EXPECT(partial && same(partial->rows, {bikini, bottom, shorts}));
    h.accept(std::move(*choose));
    h.accept(std::move(stale));
    EXPECT(!h.state.evidence() && !h.shoesCleared);
    auto drop = plan(h, player, confirm, {mesh, bikini}, {mesh}, bikini.item, 4500);
    EXPECT(drop);
    h.accept(std::move(*drop));
    auto immediate = plan(h, player, preview, {mesh}, {mesh, bikini}, 0, 4600);
    EXPECT(immediate && same(immediate->rows, {mesh}));
    auto later = plan(h, player, preview, {mesh}, {mesh, bikini}, 0, 5200);
    EXPECT(later && same(later->rows, {mesh, bikini}));
    auto remove = plan(h, player, confirm, {mesh}, {tank}, mesh.item, 5600);
    EXPECT(remove && remove->rows.empty());
    h.accept(std::move(*remove));
    auto first = plan(h, player, confirm, {}, {tank, boots}, 0, 15000);
    EXPECT(first && same(first->rows, {boots}));
    auto hydrate = plan(h, player, Route::hydrate, {}, {tank, boots}, 0, 15000);
    EXPECT(hydrate && hydrate->edits.empty() && !hydrate->publish);
    h.forget();
    h.accept(std::move(*first));
    EXPECT(!h.state.evidence());
}
struct Fake {
    Snapshot data;
    int fail{}, calls{};
    bool undoFails{};
    bool read(Snapshot& out) {
        out = data;
        return true;
    }
    bool add(ItemFit v) { return data.insert(v) && ++calls != fail; }
    bool drop(Key k) {
        if (undoFails && calls >= fail) return false;
        for (auto& v : data)
            if (k == v.item) return data.erase(v) && ++calls != fail;
        return false;
    }
};
void atomicity() {
    Snapshot input;
    for (auto id : {8u, 9u, 10u, 11u})
        EXPECT(input.insert({id, standard}));
    Edits edits{{1, 3, 8, standard, 19, standard}, {2, 4, 0, 0, 20, standard}};
    Snapshot proof;
    for (int fail = 1; fail <= 3; ++fail) {
        Fake data{input, fail};
        EXPECT(transact(data, input, edits, &proof) == Change::declined);
        EXPECT(data.data.equivalent(input) && proof.count == 0);
    }
    Fake wrong{input};
    wrong.data.erase({8, standard});
    EXPECT(transact(wrong, input, edits) == Change::declined && !wrong.calls);
    Fake complete{input};
    EXPECT(transact(complete, input, edits, &proof) == Change::accepted);
    EXPECT(proof.identical(complete.data));
    EXPECT(!has(complete.data, ItemFit{8, standard}) && has(complete.data, ItemFit{20, standard}));
    Fake refused{input, 2, 0, true};
    EXPECT(transact(refused, input, edits) == Change::incomplete);
    Fake confused{input};
    EXPECT(transact(confused, input, {edits[0], edits[0]}) == Change::declined && !confused.calls);
}
struct QueryFixture {
    bool mismatch{}, alias{}, duplicate{}, sameGroup{};
    Key group(const Row& r) {
        if (sameGroup) return bikini.slot;
        if (r.item == shrug.item) return 0xdf793a5f;
        return r.slot;
    }
    Rules rules(Key groupId) {
        Rules out{alias ? 1 : groupId, {dress.slot, bikini.slot, bottom.slot, coat.slot, 0x1234}};
        if (mismatch && groupId == dress.slot) std::erase(out.values, bikini.slot);
        if (duplicate) out.values.push_back(bikini.slot);
        return out;
    }
};
void streaming() {
    QueryFixture q;
    auto perm = std::make_shared<Permit>();
    const Rows set{bikini, bottom, dress, coat};
    EXPECT(perm->build(set, q) && perm->needed());
    auto kept = reinterpret_cast<const List*>(perm->filter(dress.slot, dress.slot));
    EXPECT(kept->count == 2 && kept->capacity == 2);
    auto values = reinterpret_cast<Key*>(kept->data);
    EXPECT(values[0] == dress.slot && values[1] == 0x1234);
    EXPECT(perm->filter(dress.slot, 44) == 44);
    std::array<WorkRow, 12> work{};
    for (size_t i = 0; i < set.size(); ++i)
        work[i] = {set[i].item, set[i].fit, set[i].fit, set[i].slot, {}};
    EXPECT(perm->matches(work));
    for (size_t i = 0; i < set.size(); ++i) {
        auto wrong = work;
        wrong[i].resolved = 0;
        EXPECT(!perm->matches(wrong));
        wrong = work;
        wrong.back() = work[i];
        EXPECT(!perm->matches(wrong));
        wrong = work;
        wrong[i].item = 111;
        EXPECT(!perm->matches(wrong));
    }
    Recent cache;
    cache.put(0, perm);
    EXPECT(!cache.get(0));
    cache.put(5, perm);
    auto held = cache.get(5);
    EXPECT(held == perm);
    {
        Walk scope(held.get());
        EXPECT(Walk::choose(dress.slot, dress.slot) != dress.slot);
        {
            Walk nested(nullptr);
            EXPECT(Walk::choose(dress.slot, dress.slot) == dress.slot);
        }
        bool isolated = false;
        std::thread([&] { isolated = Walk::choose(dress.slot, dress.slot) == dress.slot; }).join();
        EXPECT(isolated);
        for (Key k = 10; k < 139; ++k)
            cache.put(k, perm);
        EXPECT(!cache.get(5) && Walk::choose(dress.slot, dress.slot) != dress.slot);
    }
    EXPECT(Walk::choose(dress.slot, dress.slot) == dress.slot);
    for (auto bad : {QueryFixture{true}, QueryFixture{false, true}, QueryFixture{false, false, true},
                     QueryFixture{false, false, false, true}}) {
        Permit refused;
        EXPECT(!refused.build(set, bad) && !refused.needed());
    }
}
} // namespace
int main() {
    try {
        catalogue();
        actions();
        footwearReplay();
        history();
        atomicity();
        streaming();
        std::cout << checks << " live wardrobe checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
