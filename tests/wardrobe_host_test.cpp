// SPDX-License-Identifier: MPL-2.0
#include "live/runtime.hpp"
#include <iostream>

namespace {
using namespace vf::win::live;
using vf::win::B;
using vf::win::P;
using vf::win::Q;
using vf::win::U;
int checks{};
void test(bool value, int line) {
    ++checks;
    if (!value) throw std::runtime_error("Wardrobe host check failed at " + std::to_string(line));
}
#define EXPECT(...) test(bool(__VA_ARGS__), __LINE__)

constexpr auto shirt = classify(1, 0xe0e0ab92, standard, 0x3f50f104).row;
constexpr auto bra = classify(1, 0x76d331dc, standard, 0xa997270c).row;
constexpr auto shoes = classify(1, 0x509d9c53, standard, 0xd7c6badd).row;
constexpr auto runners = classify(1, 0x7e861573, 0x1e2f0834, 0xd7c6badd).row;
constexpr auto dress = classify(1, 0x07e3474a, standard, 0xe067789f).row;
constexpr auto baseLayer = classify(1, bottomDefault, standard, 0x768bc00a).row;
constexpr auto bottom = classify(1, 0x77eeec25, standard, 0x768bc00a).row;
constexpr auto preview = Route::preview, confirm = Route::confirm;
struct Inputs {
    bool corrupt{}, lostFit{};
    bool parse(const Snapshot& raw, Rows& clothes) const {
        for (auto item : raw)
            for (auto r : {shirt, bra, shoes, runners, dress, baseLayer, bottom})
                if (r.item == item.item && r.fit == item.fit) clothes.push_back(r);
        return true;
    }
    bool validFit(const Row&) const { return !lostFit; }
    U group(const Row& r) const { return r.slot; }
    Rules rules(U id) const {
        Rules out{id, {shirt.slot, bra.slot, bottom.slot, dress.slot, 0xbad}};
        if (corrupt && id == shirt.slot) std::erase(out.values, bra.slot);
        return out;
    }
};
Snapshot image(const Rows& set) {
    Snapshot s;
    for (U i = 1; i <= 12; ++i)
        s.insert({i, standard});
    for (auto& r : set)
        s.insert({r.item, r.fit});
    return s;
}
struct Mutable {
    Snapshot data;
    bool broken{};
    bool read(Snapshot& out) {
        out = data;
        return true;
    }
    bool add(ItemFit v) { return data.insert(v) && !broken; }
    bool drop(Key k) {
        if (broken) return false;
        for (auto& v : data)
            if (k == v.item) return data.erase(v);
        return false;
    }
};
struct Fixture {
    Service service{};
    Inputs reader;
    bool owned = true, stale = false;
    Millis now = 200;
    Fixture() {
        service.enabled = true;
        service.signalReady = true;
    }
    bool submit(Route route, const Rows& from, const Rows& input, const Rows& expected, U selected = 0,
                bool accepted = true, bool broken = false) {
        if (selected) service.clicked = {selected, 123, now, false};
        Mutable target{image(input), broken};
        Service::Pending prepared;
        int reads = 0;
        const bool changed = service.process(
            prepared, 123, route, ++now, reader, target, [](auto fn) { return fn(); },
            [&](Snapshot& snapshot, Rows& clothes) {
                snapshot = image(from);
                clothes = from;
                if (++reads == 2 && stale) snapshot.rows[0].item = 111;
                return true;
            },
            [&](const Row&) { return owned; });
        EXPECT(target.data.equivalent(image(expected)));
        if (route == Route::hydrate) EXPECT(reads == 0);
        if (changed && accepted) service.accepted(std::move(prepared));
        return changed;
    }
};
void runService() {
    Fixture f;
    EXPECT(f.submit(preview, {bra}, {shirt}, {shirt, bra}));
    EXPECT(f.submit(confirm, {shirt}, {bra}, {shirt, bra}));
    EXPECT(f.submit(confirm, {shirt, bra}, {shirt, bra}, {shirt}, bra.item));
    EXPECT(f.submit(preview, {shirt}, {shirt, bra}, {shirt}));
    EXPECT(f.submit(confirm, {shirt, shoes}, {shirt}, {shirt}, shoes.item, false));
    EXPECT(!f.service.history.state.rejected.size());
    EXPECT(f.submit(confirm, {shirt, shoes}, {shirt}, {shirt}, shoes.item));
    f.now += 50000;
    EXPECT(f.submit(preview, {shirt}, {baseLayer, shoes, dress}, {dress}));
    EXPECT(f.submit(confirm, {shirt}, {baseLayer, shoes, dress}, {dress}));
    EXPECT(f.submit(confirm, {dress}, {dress, shoes}, {dress, shoes}));
    EXPECT(f.submit(confirm, {dress, shoes}, {dress}, {dress}, shoes.item));
    f.service.leave();
    EXPECT(!f.service.history.state.evidence());
    // The automatic shoe can have a completely different item and fit from
    // the pair removed. Both confirmation and preview must restore the bra.
    EXPECT(f.submit(confirm, {bra, runners}, {bra}, {bra}, runners.item));
    f.now += 30000;
    EXPECT(f.submit(preview, {bra}, {shirt, shoes}, {shirt, bra}));
    EXPECT(f.submit(confirm, {bra}, {shirt, shoes}, {shirt, bra}));
    EXPECT(f.submit(confirm, {shirt, bra}, {shirt, bra, shoes}, {shirt, bra, shoes}));
    EXPECT(!f.service.history.shoesCleared);
    f.service.leave();
    EXPECT(f.submit(preview, {bra}, {shirt, shoes}, {shirt, shoes, bra}));
    EXPECT(f.submit(Route::hydrate, {}, {bra, shirt}, {bra, shirt}));
    EXPECT(!f.submit(Route::hydrate, {}, {shirt}, {shirt}));
    f.owned = false;
    EXPECT(!f.submit(confirm, {bra}, {shirt}, {shirt}));
    f.owned = true;
    f.reader.lostFit = true;
    EXPECT(!f.submit(confirm, {bra}, {shirt}, {shirt}));
    f.reader.lostFit = false;
    f.reader.corrupt = true;
    EXPECT(!f.submit(confirm, {bra}, {shirt}, {shirt}));
    f.reader.corrupt = false;
    f.stale = true;
    EXPECT(!f.submit(confirm, {bra}, {shirt}, {shirt}));
    f.stale = false;
    EXPECT(!f.submit(confirm, {bra}, {shirt}, {shirt, bra}, 0, true, true));
    EXPECT(f.service.paused && !f.submit(confirm, {bra}, {shirt}, {shirt}));
}
void routes() {
    constexpr Visibility live{1, true, false, false}, closing{0, false, true, false},
        store{0, false, false, true};
    constexpr Site fitting{shopModule, 0x4c9570}, service{serviceModule, 0x2bb454};
    constexpr Builder basic = Builder::basic, extended = Builder::extended;
    EXPECT(builder(0x2773cbc) == basic && builder(0x27a4f0f) == extended && builder(9) == Builder::other);
    EXPECT(localRoute(basic, fitting, 0, 1, live) == preview);
    EXPECT(localRoute(extended, {shopModule, 0x6896d5}, lucia, 1, live) == preview);
    EXPECT(localRoute(extended, service, lucia, 1, live) == confirm);
    EXPECT(localRoute(extended, service, lucia, 1, closing) == confirm);
    EXPECT(localRoute(extended, service, lucia, 1, {}) == Route::hydrate);
    EXPECT(localRoute(extended, {serviceModule, 0x1e387f}, lucia, 1, closing) == Route::exit);
    EXPECT(!localRoute(basic, fitting, lucia, 1, store));
    EXPECT(!localRoute(extended, service, lucia, 1, store));
    EXPECT(!localRoute(basic, fitting, jason, 1, live));
    EXPECT(!localRoute(basic, fitting, jason, 2, live));
    EXPECT(localRoute(basic, fitting, jason, 2, {2, true, false, false}) == preview);
    EXPECT(!localRoute(extended, service, 0, 1, live));
    EXPECT(!localRoute(basic, fitting, lucia, 1, closing));
    EXPECT(!localRoute(basic, {shopModule, 0x4c956f}, lucia, 1, live));
    EXPECT(!localRoute(extended, fitting, lucia, 1, live));
    EXPECT(!localRoute(extended, {serviceModule, 0x2bb455}, lucia, 1, live));
}
void events() {
    Signals s;
    EXPECT(!s.receive(1, kitClick, 99, 10));
    EXPECT(!s.receive(1, endClick, 1, 11));
    EXPECT(!s.receive(1, beginClick, 0, 20));
    EXPECT(!s.receive(1, kitClick, 99, 21));
    EXPECT(s.receive(1, endClick, 1, 22) == 99);
    for (int bad = 0; bad < 6; ++bad) {
        s = {};
        EXPECT(!s.receive(1, beginClick, bad == 0, 30));
        EXPECT(!s.receive(1, kitClick, bad == 1 ? 0 : 99, 40));
        if (bad == 2) EXPECT(!s.receive(1, kitClick, 99, 41));
        EXPECT(!s.receive(bad == 3 ? 2 : 1, endClick, bad == 4 ? 0 : 1, bad == 5 ? 581 : 42));
    }
    using checked::State;
    const checked::Routines stock{};
    for (bool start : {true, false})
        for (int fault = 0; fault <= 3; ++fault) {
            auto live = start ? stock : checked::event;
            auto inspect = [&] { return checked::stateOf(live, stock); };
            int n = 0;
            bool retry = false;
            auto write = [&](bool helper, bool on) {
                const int step = n++;
                if (!retry && (step == fault || (fault == 3 && step >= 1))) return;
                const auto& to = on ? checked::event : stock;
                if (helper)
                    live.predicate = to.predicate;
                else
                    live.redirect = to.redirect;
                EXPECT(inspect() != State::unknown);
            };
            const auto outcome = checked::transition(start, inspect, write);
            EXPECT(outcome == inspect());
            if (fault == 0) EXPECT(outcome == (start ? State::stock : State::active));
            if (fault == 1) EXPECT(outcome == (start ? State::stock : State::helper));
            if (fault == 2) EXPECT(outcome == (start ? State::active : State::stock));
            if (fault == 3) EXPECT(outcome == State::helper);
            retry = true;
            EXPECT(checked::transition(false, inspect, write) == State::stock);
            EXPECT(live == stock);
        }
    auto foreign = checked::event;
    foreign.redirect[0] ^= 0x7f;
    bool touched = false;
    EXPECT(checked::transition(
               false, [&] { return checked::stateOf(foreign, stock); },
               [&](bool, bool) { touched = true; }) == State::unknown);
    EXPECT(!touched);
    std::array<B, 111> raw{};
    std::array<B, 88> saved{};
    auto hash = fingerprint(raw);
    EXPECT(checked::original(raw, 12, checked::event.predicate, saved, true, hash));
    std::copy(checked::event.predicate.begin(), checked::event.predicate.end(), raw.begin() + 12);
    auto swapped = raw;
    EXPECT(!checked::original(swapped, 12, checked::event.predicate, saved, true, hash));
    swapped[10] ^= 1;
    EXPECT(!checked::original(swapped, 12, checked::event.predicate, saved, false, hash));
    EXPECT(checked::original(raw, 12, checked::event.predicate, saved, false, hash));
    EXPECT(fingerprint(raw) == hash);
}
struct TestJob {
    B header[256]{};
    Q lookup{};
    B gap[4]{};
    B mode{};
    B pad[7]{};
    U count = 12;
    P data{};
};
static_assert(offsetof(TestJob, count) == 0x114 && offsetof(TestJob, data) == 0x118);
void wornMirror() {
    // The F12 stand-in copied 50 items, well after leaving the wardrobe.
    // Construct an independent actor with synthetic occupied component pages.
    constexpr Q key = 0xc43f26a3a900d1a0ull, copy = 0xc43f26a395ad3d2eull;
    constexpr U total = 50;
    std::vector<B> globals(0xabbeee8 - 0xab56e38 + sizeof(P));
    const P base = P(globals.data()) - 0xab56e38;
    alignas(8) B actor[256]{}, model[128]{}, component[640]{};
    std::array<unsigned short, 39> slots{};
    std::array<P, 16> pool{};
    std::array<std::array<P, 16>, (total + 2) / 3> pages{};
    auto place = [](P dst, auto v) { std::memcpy(reinterpret_cast<void*>(dst), &v, sizeof(v)); };
    place(base + 0xab56e38, P(actor));
    place(base + 0xabbeecc, U(slots.size()));
    place(base + 0xabbeed8, P(slots.data()));
    place(base + 0xabbeee8, P(pool.data()));
    place(P(actor) + 0x20, P(model));
    place(P(actor) + 0x9c, U(0x60000));
    place(P(model) + 0x60, luciaModel);
    pool[14] = P(component);
    pool[15] = sizeof(component);
    place(P(component) + 0x160, total);
    Service svc{};
    svc.base = base;
    Inputs query;
    auto grant = std::make_shared<Permit>();
    EXPECT(grant->build({shirt, bra}, query) && grant->needed());
    auto proof = std::make_shared<Reissue>();
    proof->actor = 1;
    proof->owner = P(actor);
    proof->visit = svc.epoch;
    proof->at = 1;
    std::array<WorkRow, total> rows{};
    for (U i = 0; i < total; ++i) {
        auto item = i == 0 ? shirt.item : i == 1 ? bra.item : i;
        auto slot = i == 0 ? shirt.slot : i == 1 ? bra.slot : 1000 + i;
        rows[i] = {item, standard, standard, slot, {}};
        if (!proof->outfit.insert({item, standard})) throw std::runtime_error("Invalid mirror data");
        auto& page = pages[i / 3];
        place(P(component) + 0x168 + (i / 3) * 8, P(page.data()));
        page[1 + 5 * (i % 3)] = P(&rows[i]);
    }
    svc.pending.put(key, grant, proof);
    svc.hasRules = true;
    svc.leave();
    TestJob job{};
    auto issued = rows;
    std::reverse(issued.begin(), issued.end());
    job.lookup = copy;
    job.count = U(issued.size());
    job.data = P(issued.data());
    EXPECT(svc.job(P(&job)) == grant && svc.mirrored == 1 && !svc.reissued);
    EXPECT(!svc.pending.get(copy));
    rows[2].fit++;
    EXPECT(!svc.job(P(&job)));
    rows[2].fit--;
    rows[3].item++;
    EXPECT(!svc.job(P(&job)));
    rows[3].item--;
    place(P(model) + 0x60, jasonModel);
    EXPECT(!svc.job(P(&job)));
    place(P(model) + 0x60, luciaModel);
    place(P(component) + 0x160, total - 1);
    EXPECT(!svc.job(P(&job)));
    place(P(component) + 0x160, total);
    EXPECT(svc.notWorn == 4);
    svc.screen.inShop = true;
    EXPECT(!svc.job(P(&job)));
    svc.screen.inShop = false;
    svc.screen.liveActor = 1;
    EXPECT(!svc.job(P(&job)));
    svc.screen.liveActor = 0;
    issued[0].item = 1234;
    EXPECT(!svc.job(P(&job)));
    issued[0] = rows.back();
    EXPECT(svc.job(P(&job)) == grant && svc.mirrored == 2);
    svc.pending.clear();
    EXPECT(!svc.job(P(&job)));

    // The free-roam wheel adds glasses to 49 items. The editor issues
    // the complete 50-item copy while the player still wears the old set.
    constexpr auto shades = classify(1, 0x25777ec0, standard, 0xd49a5421).row;
    constexpr auto other = classify(1, 0x0908afb8, standard, shades.slot).row;
    auto work = [](Row r) { return WorkRow{r.item, r.fit, r.fit, r.slot, {}}; };
    auto request = [&](Row before, Row after, Route route = Route::hydrate) {
        rows.back() = work(before);
        place(P(component) + 0x160, before.item ? total : total - 1);
        issued = rows;
        issued.back() = work(after);
        job.count = after.item ? total : total - 1;
        Service::Pending pending{};
        pending.actor = 1;
        pending.decision.route = route;
        pending.decision.rows = {shirt, bra};
        if (after.item) pending.decision.rows.push_back(after);
        pending.permit = grant;
        pending.proof = std::make_shared<Reissue>();
        auto evidence = pending.proof;
        evidence->actor = 1;
        evidence->at = GetTickCount64();
        for (U i = 0; i < job.count; ++i)
            EXPECT(evidence->outfit.insert({issued[i].item, issued[i].fit}));
        std::reverse(issued.begin(), issued.begin() + job.count);
        std::array<Q, 3> handle{key, 0, key & 0xffffffffu};
        pending.target.address = P(handle.data());
        pending.trackAccessory(Local::get(base), svc.epoch);
        svc.accepted(std::move(pending));
        return evidence;
    };
    auto wheel = request({}, shades);
    EXPECT(svc.job(P(&job)) == grant && svc.accessoryCopies == 1 && svc.accessoryRequests == 1);
    EXPECT(!svc.pending.get(copy));
    auto local = Local::get(base);
    auto checkAt = [&](Q now) { return local.wearing(*wheel, issued, svc.epoch, now); };
    EXPECT(checkAt(wheel->at + 1500) == Local::Worn::switchingAccessory);
    EXPECT(checkAt(wheel->at + 1501) == Local::Worn::different);
    EXPECT(checkAt(wheel->at - 1) == Local::Worn::different);
    EXPECT(issued[0].item == shades.item);
    issued[0].slot++;
    EXPECT(!svc.job(P(&job)));
    issued[0].slot--;
    issued[0].resolved++;
    EXPECT(!svc.job(P(&job)));
    issued[0].resolved--;
    issued[1].item++;
    EXPECT(!svc.job(P(&job)));
    issued[1].item--;
    rows[2].fit++;
    EXPECT(!svc.job(P(&job)));
    rows[2].fit--;
    rows[0].item++;
    EXPECT(!svc.job(P(&job)));
    rows[0].item--;
    svc.screen.inShop = true;
    EXPECT(!svc.job(P(&job)));
    svc.screen.inShop = false;
    svc.leave();
    EXPECT(!svc.job(P(&job)));
    rows.back() = work(shades);
    place(P(component) + 0x160, total);
    EXPECT(checkAt(wheel->at + 90000) == Local::Worn::exact);
    EXPECT(svc.job(P(&job)) == grant && svc.accessoryCopies == 1);
    request(shades, other);
    EXPECT(svc.job(P(&job)) == grant);
    request(other, {});
    EXPECT(svc.job(P(&job)) == grant);
    EXPECT(svc.accessoryCopies == 3 && svc.accessoryRequests == 3);
    request({}, shades, preview);
    EXPECT(!svc.job(P(&job)));
    request({}, shoes);
    EXPECT(!svc.job(P(&job)));
    request(bottom, {});
    EXPECT(!svc.job(P(&job)));
    constexpr auto crossSlot = classify(1, other.item, standard, 0xaa762282).row;
    request(shades, crossSlot);
    EXPECT(!svc.job(P(&job)));
    EXPECT(svc.accessoryRequests == 3);

    // Neither two accessories nor an unclassified change may accompany
    // the slot change, even if all the bound garments still agree.
    const Rows set{shirt, bra};
    auto allow = [&](const Rows& next, Snapshot raw) {
        return AccessoryChange::check(P(actor), svc.epoch, image(set), set, raw, next).player;
    };
    Rows withGlasses{shirt, bra, shades};
    auto raw = image(withGlasses);
    EXPECT(allow(withGlasses, raw) == P(actor));
    raw.rows[5].fit++;
    EXPECT(!allow(withGlasses, raw));
    withGlasses.push_back(other);
    EXPECT(!allow(withGlasses, image(withGlasses)));
    withGlasses.back() = crossSlot;
    EXPECT(!allow(withGlasses, image(withGlasses)));
}
void rebuiltOutfit(Row outside, Row inside, Q originalKey, Q secondKey, Route route, bool composed) {
    Service svc{};
    svc.enabled = true;
    svc.screen.liveActor = 1;
    struct Pair : Inputs {
        Row a, b;
        bool parse(const Snapshot& raw, Rows& clothes) const {
            for (auto r : {a, b})
                if (has(raw, ItemFit{r.item, r.fit})) clothes.push_back(r);
            return true;
        }
        U group(const Row& r) const { return r.item == 0xe7ff110d ? 0xdf793a5fu : r.slot; }
        Rules rules(U id) const { return {id, {group(a), group(b), 0xbad}}; }
    } query{{}, outside, inside};
    // Include all 46 unrelated entries from a representative 48-piece
    // request. They must survive a layer insertion and a second collection.
    auto complete = [](const Rows& clothes) {
        Snapshot out = image(clothes);
        for (U id = 13; id <= 46; ++id)
            out.insert({id, standard + id});
        EXPECT(out.count == 46 + clothes.size());
        return out;
    };
    const Rows chosen{outside, inside};
    Mutable target{complete(composed ? chosen : Rows{outside})};
    Service::Pending state{};
    state.actor = 1;
    std::array<Q, 3> handle{originalKey, 0, U(originalKey)};
    state.target.address = P(handle.data());
    const auto now = GetTickCount64();
    EXPECT(svc.process(
        state, 123, route, now, query, target, [](auto fn) { return fn(); },
        [&](Snapshot& snapshot, Rows& clothes) {
            clothes = {inside};
            snapshot = complete(clothes);
            return true;
        },
        [](const Row&) { return true; }));
    EXPECT(target.data.equivalent(complete(chosen)));
    EXPECT(state.permit && state.proof && state.proof->outfit.equivalent(target.data));
    const auto grant = state.permit;
    svc.accepted(std::move(state));
    std::array<WorkRow, 48> rows{};
    for (U i = 0; i < 46; ++i) {
        const auto fit = i < 12 ? standard : standard + i + 1;
        rows[i] = {i + 1, fit, fit, 0x1000 + i, {}};
    }
    rows[46] = {outside.item, outside.fit, outside.fit, outside.slot, {}};
    rows[47] = {inside.item, inside.fit, inside.fit, inside.slot, {}};
    std::reverse(rows.begin(), rows.end());
    TestJob job{};
    job.count = U(rows.size());
    job.data = P(rows.data());
    job.lookup = originalKey;
    EXPECT(svc.job(P(&job)) == grant && !svc.reissued);
    job.lookup = secondKey;
    EXPECT(svc.job(P(&job)) == grant && svc.reissued == 1);
    EXPECT(!svc.pending.get(secondKey));
    EXPECT(!svc.pending.find(secondKey, 1, svc.epoch, now + 2501).grant);
    EXPECT(svc.pending.find(secondKey, 1, svc.epoch, now + 2500).grant == grant);
    EXPECT(!svc.pending.find(secondKey & 0xffffffffull, 1, svc.epoch, now).grant);
    EXPECT(!svc.pending.find(secondKey & ~0xffffffffull, 1, svc.epoch, now).grant);
    EXPECT(!svc.pending.find(secondKey, 1, svc.epoch, now - 1).grant);
    EXPECT(!svc.pending.find(secondKey, 2, svc.epoch, now).grant);
    EXPECT(!svc.pending.find(secondKey, 1, svc.epoch + 1, now).grant);
    job.lookup ^= 1ull << 32;
    EXPECT(!svc.job(P(&job)));
    job.lookup = secondKey;
    job.mode = 1;
    EXPECT(!svc.job(P(&job)));
    job.mode = 0;
    svc.screen.liveActor = 0;
    EXPECT(!svc.job(P(&job)));
    svc.screen.liveActor = 1;
    svc.screen.inShop = true;
    EXPECT(!svc.job(P(&job)));
    svc.screen.inShop = false;
    svc.screen.liveActor = 2;
    EXPECT(!svc.job(P(&job)));
    svc.screen.liveActor = 1;
    rows[0].resolved++;
    EXPECT(!svc.job(P(&job)) && svc.differentFit == 1);
    rows[0].resolved--;
    --job.count;
    EXPECT(!svc.job(P(&job)));
    ++job.count;
    const auto saved = rows.back();
    rows.back().fit++;
    EXPECT(!svc.job(P(&job)));
    rows.back() = rows[3];
    EXPECT(!svc.job(P(&job)));
    rows.back() = saved;
    rows.back().item = 9999;
    EXPECT(!svc.job(P(&job)) && svc.differentOutfit == 4);
    rows.back() = saved;
    EXPECT(svc.job(P(&job)) == grant);
    svc.leave();
    EXPECT(!svc.job(P(&job)));
    job.lookup = originalKey;
    EXPECT(svc.job(P(&job)) == grant);
}
void worker() {
    Service svc{};
    Inputs src;
    auto perm = std::make_shared<Permit>();
    EXPECT(perm->build({shirt, bra}, src) && perm->needed());
    constexpr Q key = 0x100000001ull;
    svc.pending.put(key, perm);
    svc.hasRules = true;
    std::array<WorkRow, 12> rows{};
    rows[0] = {shirt.item, standard, standard, shirt.slot, {}};
    rows[1] = {bra.item, standard, standard, bra.slot, {}};
    TestJob job{};
    job.lookup = key;
    job.data = P(rows.data());
    EXPECT(svc.job(P(&job)) == perm);
    job.mode = 1;
    EXPECT(!svc.job(P(&job)));
    job.mode = 0;
    rows[1].resolved = 4;
    EXPECT(!svc.job(P(&job)));
    rows[1].resolved = standard;
    job.lookup++;
    EXPECT(!svc.job(P(&job)));
    job.lookup--;
    job.count = 256;
    EXPECT(!svc.job(P(&job)));
}
P VISE_CALL catalogueRoot(P array, U count, U code) {
    return array == 0x11223344 && count == 123 && code == wardrobeLucia ? 0x44332211 : 0;
}
void itemLists() {
    // The rack list may be cached, and an extension can own category navigation.
    EXPECT(profile[4].at == 0x05ebbd30);
    for (const auto& entry : profile)
        EXPECT(entry.at != 0x03e9b500 && entry.at != 0x03e9b7a0);
    host.racks.original = reinterpret_cast<void*>(&catalogueRoot);
    EXPECT(onRack(0x11223344, 123, wardrobeLucia) == 0x44332211);
    host.racks.original = nullptr;
    EXPECT(catalogueCall(categoryQuery) == 1 && catalogueCall(itemQuery) == 2 &&
           catalogueCall(hashQuery) == 4 && !catalogueCall(hashQuery + 1));
    for (U src : {1u, 2u, 4u}) {
        Screen screen;
        screen.observe(wardrobeLucia, 0, 0, 100);
        EXPECT(!screen.catalogue);
        screen.observe(wardrobeLucia, src, 0, 101);
        EXPECT(screen.catalogue == wardrobeLucia && screen.paths == src && !screen.context);
        EXPECT(!screen.update(wardrobeLucia, 0, 1, 150).open);
        EXPECT(screen.update(wardrobeLucia, 44, 1, 450).open);
        EXPECT(screen.update(wardrobeLucia, 44, 1, 5000).open);
        EXPECT(!screen.update(wardrobeLucia, 45, 1, 5100).open);
        EXPECT(screen.get(5180).closing && !screen.get(6800).closing);
        EXPECT(!screen.catalogue);
        screen.observe(wardrobeJason, src, 123, 7000);
        EXPECT(!screen.update(wardrobeJason, 50, 1, 7010).open);
        EXPECT(screen.update(wardrobeJason, 50, 2, 7020).actor == 2);
        screen.observe(0x112233, src, 456, 7400);
        EXPECT(screen.catalogue == 0x112233 && !screen.liveActor);
        EXPECT(screen.update(0x112233, 77, 2, 7410).shop);
        screen.observe(wardrobeJason, src, 456, 8000);
        EXPECT(screen.catalogue == 0x112233);
        EXPECT(!screen.update(0x112233, 0, 2, 10000).shop && !screen.catalogue);
    }
}
void customOnePiece() {
    constexpr U slot = 0xb26e035d;
    Local local{0, 0, 1};
    for (U base : {0xdb670846u, 0xec90aa99u}) {
        vf::Item item;
        item.base = item.sale.anchor = base;
        item.sku = 0xe7d2c311u;
        item.actor = vf::Actor::lucia;
        item.layer = vf::Layer::onePiece;
        Rows rows;
        EXPECT(local.append(rows, item.sku, standard, slot) && rows.empty());
        EXPECT(vf::win::layers.put(&item, item, slot));
        EXPECT(local.append(rows, item.sku, standard, slot));
        EXPECT(rows.size() == 1 && rows[0].layer == VF_LAYER_ONE_PIECE && rows[0].item == item.sku);
        EXPECT(!local.append(rows, item.sku, standard, shirt.slot));
        EXPECT(!Local{0, 0, 2}.append(rows, item.sku, standard, slot));
        vf::win::layers.erase(&item);
        EXPECT(local.append(rows, item.sku, standard, slot) && rows.size() == 1);
    }
}
struct HookTest {
    int calls{}, stopAt{6}, blocked{}, left{}, attempts{};
    bool good{true};
    int removed[5]{};
    vise_status_t status{VISE_ERR_UNAVAILABLE};
    std::array<B, 128> table{};
    std::array<Stamp, 5> locations{};
    vise_host_api_v1 api{};
    vf::win::Bridge bridge{};
    static vise_status_t VISE_CALL add(void* opaque, const vise_hook_desc_v1* in, vise_handle_t* out) {
        auto& self = *static_cast<HookTest*>(opaque);
        const auto i = ++self.calls;
        if (i > 5 || !in || in->size != sizeof *in || !in->original || !in->detour || !out ||
            in->target_rva != U(i) * 16 || in->expected_len != 5 || !in->expected ||
            std::memcmp(in->expected, self.table.data() + i * 16, 5) != 0) {
            self.good = false;
            return VISE_ERR_INVALID_ARG;
        }
        if (i == self.stopAt) return self.status;
        ++self.left;
        *in->original = self.table.data() + i * 16;
        *out = {U(i), 10};
        return VISE_OK;
    }
    static vise_status_t VISE_CALL remove(void* opaque, vise_handle_t item) {
        auto& self = *static_cast<HookTest*>(opaque);
        if (!item.id || item.id > 5 || item.generation != 10 || self.attempts >= 5) {
            self.good = false;
            return VISE_ERR_INVALID_ARG;
        }
        self.removed[self.attempts++] = int(item.id);
        if (int(item.id) == self.blocked) return VISE_ERR_UNAVAILABLE;
        --self.left;
        return VISE_OK;
    }
    HookTest() {
        for (U i = 1; i <= 5; ++i) {
            table[i * 16] = B(i);
            locations[i - 1] = {i * 16, 5, fingerprint({table.data() + i * 16, 5})};
        }
        api.ctx = this;
        api.register_hook = &add;
        api.unregister_hook = &remove;
        bridge.api = &api;
        bridge.base = P(table.data());
    }
};
void sharedLock() {
    // The title supplies one lock for the entire inventory. Validate its
    // caller signatures from the ABI constants instead of comparing a
    // prologue belonging to other menu consumers. Never call either target.
    for (auto [at, fn] : {std::pair{0x2773edcu, Lock::acquire}, std::pair{0x2773fc8u, Lock::release}}) {
        const auto row =
            std::find_if(std::begin(profile), std::end(profile), [&](Stamp s) { return s.at == at; });
        EXPECT(row != std::end(profile) && row->len == 12);
        EXPECT(std::none_of(std::begin(profile), std::end(profile), [&](Stamp s) { return s.at == fn; }));
        std::array<B, 24> fixture{0x48, 0x8d, 0x0d, 0, 0, 0, 0, 0xe8};
        const U argument = Lock::object - at - 7, relative = fn - at - 12;
        std::memcpy(fixture.data() + 3, &argument, 4);
        std::memcpy(fixture.data() + 8, &relative, 4);
        const Stamp call{0, row->len, row->digest};
        EXPECT(verify(P(fixture.data()), call));
        std::fill_n(fixture.begin() + 12, 6, B(0xcc));
        EXPECT(verify(P(fixture.data()), call));
        for (size_t i = 0; i < row->len; ++i) {
            fixture[i] ^= 1;
            EXPECT(!verify(P(fixture.data()), call));
            fixture[i] ^= 1;
        }
    }
}

void subscriptions() {
    for (auto error : {VISE_ERR_UNAVAILABLE, VISE_ERR_ALREADY_REGISTERED, VISE_ERR_NOT_FOUND}) {
        for (int position = 1; position <= 5; ++position) {
            Host isolated;
            HookTest r;
            r.status = error;
            r.stopAt = position;
            const auto response = isolated.subscribe(r.bridge, r.locations);
            EXPECT(response == (error == VISE_ERR_UNAVAILABLE ? Registration::busy : Registration::declined));
            EXPECT(r.good && r.calls == position && r.left == 0 && r.attempts == position - 1);
            for (int i = 0; i < position - 1; ++i)
                EXPECT(r.removed[i] == position - 1 - i);
            EXPECT(!isolated.service.enabled);
        }
    }
    Host isolated;
    HookTest r;
    r.blocked = 2;
    r.stopAt = 5;
    EXPECT(isolated.subscribe(r.bridge, r.locations) == Registration::declined);
    EXPECT(r.good && r.attempts == 4 && r.left == 1 && !isolated.service.enabled);
    r.blocked = 0;
    EXPECT(isolated.release(r.bridge) && r.left == 0 && r.removed[4] == 2);
    r.attempts = 0;
    r.calls = 0;
    r.stopAt = 6;
    EXPECT(isolated.subscribe(r.bridge, r.locations) == Registration::ok && r.left == 5);
    EXPECT(isolated.release(r.bridge) && r.good && !r.left && r.attempts == 5);
    EXPECT(isolated.release(r.bridge) && r.attempts == 5);
    r.attempts = 0;
    r.calls = 0;
    r.table[48] ^= 1;
    EXPECT(isolated.subscribe(r.bridge, r.locations) == Registration::declined && r.calls == 2 && !r.left);
    r.api.unregister_hook = nullptr;
    EXPECT(isolated.subscribe(r.bridge, r.locations) == Registration::declined && r.calls == 2);
    EXPECT(!isolated.schedule(Registration::declined, 10));
    for (unsigned i = 0; i < 5; ++i) {
        isolated.tried = true;
        EXPECT(isolated.schedule(Registration::busy, 10 + i) && !isolated.tried &&
               isolated.retryAt == 510 + i);
    }
    EXPECT(!isolated.schedule(Registration::busy, 20));
    isolated.mode = VF_WARDROBE_PAUSED;
    isolated.service.enabled = true;
    isolated.service.signalReady = true;
    isolated.tick(r.bridge, 600);
    EXPECT(!isolated.service.enabled && !isolated.service.signalReady && isolated.retryAt == 850);
    isolated.stop(r.bridge);
    EXPECT(!isolated.tried && !isolated.busyAttempts && !isolated.retryAt &&
           isolated.mode == VF_WARDROBE_IDLE);
}
void adapter() {
    // No target image and no host services. The live layer must stay idle.
    EXPECT(vf_wardrobe_status_v1() == 0);
    EXPECT(host.install({}) == Registration::declined);
    EXPECT(!checked::program(0) && !menuHandle(0, 0));
    EXPECT(!decode(0, 0, 0, 0, {}));
    Service svc;
    Q args[]{13, kitClick}, answer = 0;
    Service::Call call{P(args), P(&answer), 0};
    EXPECT(!svc.marker(P(&call)));
    svc.signalReady = true;
    EXPECT(svc.marker(P(&call)) && answer == 1);
    args[1] = 0;
    EXPECT(!svc.marker(P(&call)));
    args[1] = endClick;
    EXPECT(svc.marker(P(&call)) && answer == 13);
    EXPECT(svc.clicked.item == 0);
}
} // namespace
int main() {
    try {
        adapter();
        sharedLock();
        subscriptions();
        itemLists();
        customOnePiece();
        routes();
        events();
        runService();
        worker();
        wornMirror();
        // Collection IDs from the two failed wardrobe switches. Body rows
        // are synthetic. A replacement collection may reorder the pieces.
        for (auto route : {preview, confirm})
            for (bool composed : {true, false}) {
                rebuiltOutfit(classify(1, 0xe7ff110d, standard, 0x1b3e549c).row, bra,
                              0x6bcb0a012eca5f61ull, 0x6bcb0a010bf80d0dull, route, composed);
                rebuiltOutfit(classify(1, 0xdaf6ac13, standard, 0x917311a8).row,
                              classify(1, 0x50724f1e, standard, 0x768bc00a).row,
                              0x172b7b20622743eeull, 0x172b7b20633fbb9full, route, composed);
                // Open denim, including a different outfit ID from the cuffed pair.
                rebuiltOutfit(classify(1, 0xee2ca284, standard, 0x917311a8).row,
                              classify(1, 0x50724f1e, standard, 0x768bc00a).row,
                              0x1234567800000001ull, 0x1234567800000002ull, route, composed);
            }
        std::cout << checks << " game adapter checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
