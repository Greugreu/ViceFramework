// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "request.hpp"
#include <atomic>
#include <intrin.h>
namespace vf::win::live {
constexpr U wardrobeLucia = 0xd1f7f979, wardrobeJason = 0x584369cb;
constexpr U shopModule = 0x08d17348, serviceModule = 0x17ca1d94;
constexpr U worldView = 0x56460101, wardrobeView = 0x56460102;

inline int titleSlot(P base) noexcept {
    namespace tls = vise_menu::tls_decode;
    B ins[tls::kTitleTlsLoadSize]{}, shim[tls::kTitleTlsThunkSize]{};
    const P at = base + 0x4b40 + 18;
    P destination{};
    if (!load(at, ins)) return -1;
    const int kind = tls::decode_title_tls_load(ins, at, destination);
    if (!kind) return 0;
    if (kind != 1 || !load(destination, shim)) return -1;
    return tls::decode_title_tls_thunk(shim);
}
inline P titleBlock(U idx) noexcept {
    if (idx >= 4096) return 0;
    return pointer(__readgsqword(0x58) + idx * sizeof(P));
}
struct Site {
    U module{}, pc{};
    static Site get(U idx) noexcept {
        const P vm = pointer(titleBlock(idx) + 0x1478), frame = pointer(vm + 0x48);
        P pair[2]{};
        if (!vm || !frame || !load(frame, pair) || !sensible(pair[1], 0xf0)) return {};
        const auto start = pointer(pair[1] + 0xe8);
        if (!start || pair[0] < start || pair[0] - start > 0x1000000) return {};
        return {peek<U>(pair[1] + 0x10), U(pair[0] - start)};
    }
};

// A root binding can outlive a menu. Require both a live GC entry and
// an observed local catalogue query. Never retain a movable UI address.
inline U menuHandle(P base, P context) noexcept {
    const P mgr = pointer(base + 0x09e24da8), table = pointer(mgr + 32);
    const U count = peek<U>(mgr + 24);
    if (!context || !mgr || !table || count > 1024) return 0;
    for (U i = 0; i < count; ++i) {
        B page[400]{};
        if (!load(table + sizeof(page) * i, page)) return 0;
        for (U j = 0; j < 16; ++j) {
            const B* cell = page + 16 + j * 24;
            if ((page[j] & 0x80) || field<U>(cell) != 0x37a25411) continue;
            const P binding = field<P>(cell, 8);
            if (!sensible(binding, 1220)) return 0;
            const U token = peek<U>(binding + 0x4c0);
            if (!(token & 0x80000000)) return 0;
            const P at = context + 0x1590 + 64 * (token & 15);
            const P block = pointer(at);
            const U step = peek<U>(at + 12);
            if (!step || step > 64 || !block) return 0;
            const P live = peek<Q>(block + ((token >> 4) & 0xffff) * step) & 0x00ffffffffffffffull;
            return sensible(live, 8) && token == peek<U>(binding + 0x4c0) ? token : 0;
        }
    }
    return 0;
}
struct Visibility {
    U actor{};
    bool open{}, closing{}, shop{};
    U view() const noexcept { return open || shop ? wardrobeView : worldView; }
};
// All three menu paths use the same read-only catalogue lookup. Subcategory
// pickers, dynamic item lists and cached (hash-based) lists otherwise take
// different routes. Only accept lookups made by those three title callers.
constexpr U categoryQuery = 0x03e9b545, itemQuery = 0x03e9b7e2, hashQuery = 0x03e9bf5e;
constexpr U catalogueCall(P relative) noexcept {
    return relative == categoryQuery ? 1u : relative == itemQuery ? 2u : relative == hashQuery ? 4u : 0u;
}
constexpr U wardrobeActor(U cat) noexcept {
    return cat == wardrobeLucia ? 1u : cat == wardrobeJason ? 2u : 0u;
}
struct Screen {
    std::atomic<P> context{};
    std::atomic<U> catalogue{}, paths{};
    std::atomic<Q> observed{};
    std::atomic<Q> closed{};
    std::atomic<U> liveActor{};
    std::atomic<bool> inShop{};
    U handle{};

    void observe(U cat, U source, P ctx, Millis now) noexcept {
        if (!cat || !source) return;
        const bool wardrobe = wardrobeActor(cat) != 0;
        const U before = catalogue.load();
        // Shop panels consult the player's wardrobe while building stock.
        // Never let nested stock lookups claim an active shop's controls.
        if (wardrobe && (inShop || (before && !wardrobeActor(before) && recent(now, observed.load(), 500))))
            return;
        if (ctx || cat != before) context = ctx;
        observed = now;
        catalogue = cat;
        if (wardrobe)
            paths.fetch_or(source);
        else {
            closed = 0;
            liveActor = 0;
        }
    }

    Visibility update(U cat, U token, U actor, Millis now) noexcept {
        const bool fresh = recent(now, observed.load(), 1500);
        const bool visible = cat && token && (handle == token || fresh);
        U who = visible ? wardrobeActor(cat) : 0;
        if (who != actor) who = 0;
        const U was = liveActor.exchange(who);
        if (who)
            closed = 0;
        else if (was)
            closed = now;
        handle = visible ? token : 0;
        inShop = visible && !who;
        if (!visible && !fresh) {
            U previous = cat;
            catalogue.compare_exchange_strong(previous, 0u);
        }
        return get(now);
    }
    Visibility sample(P base, Millis now, U tls) noexcept {
        const U cat = catalogue.load();
        U token = 0;
        if (cat) {
            const P ctx = context.load();
            token = menuHandle(base, ctx);
            // The picker can first run on a worker with no script context.
            // Resolve the GC handle again on the script tick in that case.
            if (!token) {
                const P other = pointer(titleBlock(tls) + 0x1470);
                if (other && other != ctx) token = menuHandle(base, other);
            }
        }
        return update(cat, token, token ? Local::get(base).actor : 0, now);
    }
    Visibility get(Millis now) const noexcept {
        const auto who = liveActor.load();
        const auto sampleTime = closed.load();
        return {who, who != 0, !who && sampleTime && recent(now, sampleTime, 1500), inShop.load()};
    }
};

enum class Builder { other, basic, extended };
constexpr Builder builder(U pc) noexcept {
    switch (pc) {
    case 0x02773cbc:
    case 0x02773cdb:
    case 0x02773cfb:
        return Builder::basic;
    case 0x027a4f0f:
    case 0x027a4f2e:
    case 0x027a4f4e:
        return Builder::extended;
    default:
        return Builder::other;
    }
}
struct Context {
    U id{}, tag{}, actor{};
    Route route{};
};
inline std::optional<Route> localRoute(Builder branch, Site script, U tag, U actor,
                                       Visibility menu) noexcept {
    if (!actor || actor > 2 || menu.shop || (menu.open && menu.actor != actor)) return {};
    const U expected = actor == 1 ? lucia : jason;
    const bool extended = branch == Builder::extended;
    if (branch == Builder::other || (tag && tag != expected)) return {};
    if (script.module == shopModule && menu.open && script.pc == (extended ? 0x6896d5u : 0x4c9570u))
        return Route::preview;
    if (script.module != serviceModule || tag != expected) return {};
    if (menu.open || menu.closing) {
        if (!extended) return {};
        if (script.pc == 0x2bb454) return Route::confirm;
        if (script.pc == 0x1e3215 || script.pc == 0x1e387f) return Route::exit;
    } else if (extended ? (script.pc == 0x2ac327 || script.pc == 0x2ea79b || script.pc == 0x2bb454)
                        : script.pc == 0x2b9ed8)
        return Route::hydrate;
    return {};
}
// Read only the pinned 1.0.2.1 callers of the temporary outfit builder.
// A save hydrate can prove a pair already exists. It never allows an edit.
inline std::optional<Context> decode(P base, P sp, U tls, U actor, Visibility menu) noexcept {
    auto site = [&](P at) -> U {
        const P pc = peek<P>(sp + at);
        return pc >= base && pc - base < imageSize ? U(pc - base) : 0;
    };
    const auto kind = builder(site(0));
    if (kind == Builder::other) return {};
    const U parent = site(0xf0);
    const bool inventory = parent == 0x0277243b && kind == Builder::basic;
    const bool basic = kind == Builder::basic && parent == 0x03eb4421;
    if (!inventory && !basic && !(kind == Builder::extended && parent == 0x03eb535a)) return {};
    P cb[2]{};
    U tag{}, id{};
    const auto expected = inventory ? 0x02772140u : basic ? 0x03eb5010u : 0x03eb5d90u;
    if (!load(pointer(sp + 0x120), cb) || cb[1] != base + expected || !load(cb[0], id) ||
        (id & 0xffff) == 0xffff || !load(sp + 0x3c, tag))
        return {};
    if (inventory) {
        if (menu.open || menu.shop || site(0x1e0) != 0x0277195d ||
            (site(0x2a0) != 0x027c61ab && site(0x2a0) != 0x01aaa704) || (tag != lucia && tag != jason) ||
            peek<U>(cb[0] + 4) != tag)
            return {};
        return Context{id, tag, tag == lucia ? 1u : 2u, Route::hydrate};
    }
    auto route = localRoute(kind, Site::get(tls), tag, actor, menu);
    if (!route) return {};
    return Context{id, tag, actor, *route};
}
} // namespace vf::win::live
