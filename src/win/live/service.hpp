// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "checked.hpp"
#include "../fitting/runtime.hpp"

namespace vf::win::live {
struct Service {
    P base{};
    U tls{};
    std::atomic<bool> enabled{}, signalReady{}, paused{};
    Screen screen;
    checked::Menu menu;
    Recent pending;
    std::atomic<bool> hasRules{};
    std::atomic<Q> epoch{1};
    std::atomic<U> previews{}, confirmations{}, resolved{}, refused{};
    std::atomic<U> reissued{}, differentOutfit{}, differentFit{};
    std::atomic<U> mirrored{}, notWorn{};
    std::atomic<U> accessoryRequests{}, accessoryCopies{};
    std::mutex guard;
    History history;
    Click clicked;
    U lastActor{};
    std::atomic<U> observedRack{}, missedInputs{}, missedOwnership{}, missedGroups{};
    U reportedRack{}, reportedPaths{};
    std::atomic<U> observedRequests{}, missedRoutes{}, missedSnapshots{}, missedWorn{};
    Q nextReport{};
    using GetList = Query::GetList;
    struct Call {
        P args, output;
        int mode;
    };

    void leave() {
        std::lock_guard lock(guard);
        ++epoch;
        clicked = {};
        history.forget();
    }
    void tick(const Bridge& host, Q now) {
        const auto menuState = screen.sample(base, now, tls);
        if (lastActor != menuState.actor)
            host.msg("Wardrobe view changed actor=%u closing=%u", menuState.actor, U(menuState.closing));
        if (lastActor && menuState.actor != lastActor) leave();
        lastActor = menuState.actor;
        const bool open = menuState.open && !paused;
        menu.tick(host, open, now);
        signalReady = menu.active != 0;
        if (paused) {
            fitting::stop(host);
            return;
        }
        fitting::tick(host, now, menuState.view());
        if (now >= nextReport) {
            nextReport = now + 1000;
            const auto p = previews.exchange(0), c = confirmations.exchange(0), r = resolved.exchange(0),
                       f = refused.exchange(0);
            const U rack = observedRack.load();
            const auto paths = screen.paths.load();
            if (rack && (rack != reportedRack || paths != reportedPaths)) {
                reportedRack = rack;
                reportedPaths = paths;
                host.msg("Wardrobe catalogue %08X, view=%u paths=%u context=%u menu=%u", rack,
                         menuState.actor, paths, U(screen.context.load() != 0), U(screen.handle != 0));
            }
            const auto attempts = observedRequests.exchange(0), blocked = missedRoutes.exchange(0),
                       snapshots = missedSnapshots.exchange(0), worn = missedWorn.exchange(0);
            if (attempts && (blocked || snapshots || worn))
                host.msg("Wardrobe requests=%u unsupported=%u snapshots=%u worn=%u", attempts, blocked,
                         snapshots, worn);
            const U input = missedInputs.exchange(0), ownership = missedOwnership.exchange(0),
                    rules = missedGroups.exchange(0);
            if (p || c || r || f || input || ownership || rules)
                host.msg("Wardrobe edits preview=%u confirmed=%u jobs=%u unchanged=%u input=%u ownership=%u "
                         "groups=%u",
                         p, c, r, f, input, ownership, rules);
            const auto copies = reissued.exchange(0), different = differentOutfit.exchange(0),
                       fits = differentFit.exchange(0);
            if (copies || different || fits)
                host.msg("Wardrobe rebuilds matched=%u different_outfit=%u different_fit=%u", copies,
                         different, fits);
            const auto mirrors = mirrored.exchange(0), stale = notWorn.exchange(0);
            if (mirrors || stale)
                host.msg("Outfit mirrors matched=%u not_worn=%u", mirrors, stale);
            const auto changes = accessoryRequests.exchange(0), carried = accessoryCopies.exchange(0);
            if (changes || carried)
                host.msg("Outfit accessories requests=%u copies=%u", changes, carried);
        }
    }
    void cleanup(const Bridge& host, Q now) noexcept {
        enabled = false;
        hasRules = false;
        // Handle any installed marker until its matching menu is retired.
        // A busy renderer or a moving script can require another tick.
        if (menu.active) menu.tick(host, false, now);
        signalReady = menu.active != 0;
        fitting::stop(host);
    }
    void stop(const Bridge& host) {
        enabled = false;
        leave();
        cleanup(host, GetTickCount64());
        signalReady = false;
        pending.clear();
    }
    static bool reply(P output, Q value) noexcept {
        if (!sensible(output, sizeof(Q))) return false;
        __try {
            std::memcpy(reinterpret_cast<void*>(output), &value, sizeof value);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool marker(P request) {
        Call c{};
        Q args[2]{};
        if (!signalReady || !load(request, c) || c.mode < 0 || !load(c.args, args)) return false;
        const Q tag = args[1], arg = args[0];
        if (tag != beginClick && tag != kitClick && tag != endClick) return false;
        static thread_local Signals sequence;
        const auto now = GetTickCount64(), v = epoch.load();
        if (tag == beginClick) {
            std::lock_guard lock(guard);
            clicked = {};
        }
        if (tag != beginClick && !reply(c.output, tag == kitClick ? Q(U(arg) != 0) : arg)) {
            sequence = {};
            return true;
        }
        const U item = sequence.receive(v, tag, arg, now);
        if (item && enabled && screen.get(now).open && !paused) {
            const auto local = Local::get(base);
            std::lock_guard lock(guard);
            if (v == epoch && local.actor && local.current()) clicked = {item, local.player, now, false};
        }
        return true;
    }
    Granted job(P ctx) {
        if (!hasRules || !sensible(ctx, 0x120)) return {};
        const Q key = peek<Q>(ctx + 0x100);
        const auto now = GetTickCount64();
        const auto view = screen.get(now);
        const auto visit = epoch.load();
        const bool outside = !view.open && !view.closing && !view.shop;
        auto [grant, proof] = pending.find(key, view.shop ? 0u : view.actor, visit, now, outside);
        if (!grant) return {};
        const auto count = peek<U>(ctx + 0x114);
        const auto data = pointer(ctx + 0x118);
        B mode = 0xff;
        std::array<WorkRow, 255> work;
        if (!data || (data & 3) || count < 12 || count > work.size() || !load(ctx + 0x10c, mode) || mode ||
            !bytes(data, work.data(), count * sizeof(WorkRow)))
            return {};
        const std::span<const WorkRow> rows{work.data(), count};
        if (proof && !proof->matches(rows)) {
            ++differentOutfit;
            return {};
        }
        if (!grant->matches(rows)) {
            if (proof) ++differentFit;
            return {};
        }
        auto wearing = Local::Worn::different;
        if (proof && outside) {
            // The editor can open long after leaving the wardrobe. A
            // cached key never proves that the player still wears the set.
            if (base) wearing = Local::get(base).wearing(*proof, rows, visit, now);
            if (wearing == Local::Worn::different) {
                ++notWorn;
                return {};
            }
            const auto latest = screen.get(GetTickCount64());
            if (latest.open || latest.closing || latest.shop || epoch.load() != visit) return {};
        } else if (proof && (screen.inShop ||
                             !proof->active(screen.liveActor.load(), epoch.load(), GetTickCount64()))) {
            return {};
        }
        if (key != peek<Q>(ctx + 0x100) || count != peek<U>(ctx + 0x114) || data != pointer(ctx + 0x118) ||
            !load(ctx + 0x10c, mode) || mode)
            return {};
        if (wearing == Local::Worn::switchingAccessory) ++accessoryCopies;
        if (proof) {
            if (outside)
                ++mirrored;
            else
                ++reissued;
        }
        ++resolved;
        return grant;
    }

    struct Pending {
        Request target;
        Granted permit;
        std::shared_ptr<Reissue> proof;
        Proposal decision;
        U actor{};
        void trackAccessory(const Local& player, Q visit) {
            if (!proof || decision.route != Route::hydrate || !decision.edits.empty() ||
                !actor || actor != player.actor || !player.current())
                return;
            Snapshot before;
            Rows worn;
            if (player.capture(before, worn))
                proof->accessory = AccessoryChange::check(player.player, visit, before, worn,
                                                           proof->outfit, decision.rows);
        }
    };
    void accepted(Pending&& state) {
        if (!state.decision.edits.empty()) {
            if (state.decision.route == Route::preview)
                ++previews;
            else
                ++confirmations;
        }
        if (state.decision.publish) {
            std::lock_guard lock(guard);
            history.accept(std::move(state.decision));
        }
        if (state.permit) {
            const Q key = state.target.key();
            if (key) {
                if (state.proof && state.proof->accessory.player) ++accessoryRequests;
                pending.put(key, std::move(state.permit), std::move(state.proof));
                hasRules = true;
            }
        }
    }

    template <class Reader, class Target, class Protect, class Capture, class Own>
    bool process(Pending& state, Actor player, Route route, Q now, Reader& query, Target& request,
                 Protect protect, Capture capture, Own own) {
        const auto visit = epoch.load();
        Snapshot input, original;
        Rows from, incoming;
        if (!protect([&] { return request.read(input); }) || input.count < 12) {
            ++missedSnapshots;
            ++missedInputs;
            return false;
        }
        if (!query.parse(input, incoming)) {
            ++missedInputs;
            return false;
        }
        if (route != Route::hydrate && !capture(original, from)) {
            ++missedWorn;
            ++missedInputs;
            return false;
        }
        if (incoming.empty() && from.empty()) return false;
        History prior;
        U selected = 0;
        if (route != Route::hydrate) {
            std::lock_guard lock(guard);
            prior = history;
            if (signalReady) selected = clicked.take(route, player, now, from);
        }
        auto decision = plan(prior, player, route, from, incoming, selected, now);
        if (!decision) return false;
        for (auto& e : decision->edits)
            if (e.add_item) {
                auto match = std::find_if(from.begin(), from.end(), [&](auto& r) {
                    return r.item == e.add_item && r.slot == e.slot && r.fit == e.add_fit;
                });
                if (match == from.end() || match->item == selected || !query.validFit(*match) ||
                    !own(*match)) {
                    ++missedOwnership;
                    return false;
                }
            }
        if (selected)
            for (auto& w : decision->rows) {
                if (!any(from,
                         [&](auto& r) { return r.item == w.item && r.fit == w.fit && r.slot == w.slot; }) &&
                    !query.validFit(w))
                    return false;
            }
        auto rules = std::make_shared<Permit>();
        if (!rules->build(decision->rows, query)) {
            ++missedGroups;
            return false;
        }
        if (rules->needed()) {
            state.permit = std::move(rules);
            if (state.actor) {
                state.proof = std::make_shared<Reissue>();
                state.proof->actor = state.actor;
                if (route != Route::hydrate) state.proof->owner = player;
                if (route == Route::preview || route == Route::confirm) state.proof->visit = visit;
                state.proof->at = now;
                if (decision->edits.empty()) state.proof->outfit = input;
            }
        }
        state.decision = std::move(*decision);
        if (state.decision.edits.empty()) return state.permit || state.decision.publish;
        Snapshot check;
        Rows rechecked;
        if (route == Route::hydrate || !capture(check, rechecked) || !check.identical(original) ||
            rechecked.size() != from.size())
            return false;
        for (size_t i = 0; i < from.size(); ++i)
            if (from[i].item != rechecked[i].item || from[i].fit != rechecked[i].fit ||
                from[i].slot != rechecked[i].slot || from[i].layer != rechecked[i].layer)
                return false;
        if (!enabled || paused) return false;
        return protect([&] {
            const auto status = transact(request, input, state.decision.edits,
                                         state.proof ? &state.proof->outfit : nullptr);
            if (status == Change::incomplete) paused = true;
            return status == Change::accepted;
        });
    }
    bool prepare(P at, P sp, GetList list, Pending& state) {
        if (!enabled || paused || !sensible(at, 128)) return false;
        const auto now = GetTickCount64();
        auto player = Local::get(base);
        const auto view = screen.get(now);
        const auto visit = epoch.load();
        if (view.open) ++observedRequests;
        auto ctx = decode(base, sp, tls, player.actor, view);
        if (!ctx) {
            if (view.open) ++missedRoutes;
            return false;
        }
        state.target = {base, at, ctx->id};
        state.actor = ctx->actor;
        if (!state.target.temporary()) return false;
        if (ctx->route == Route::hydrate) player.actor = ctx->actor;
        Query native{base, list};
        struct Reader : Query {
            Local actor{};
            bool parse(const Snapshot& input, Rows& output) const {
                return Query::parse(actor, input, output);
            }
        } reader{native, player};
        const bool acceptedPlan = process(
            state, ctx->route == Route::hydrate ? Actor(ctx->actor) : player.player, ctx->route, now, reader,
            state.target,
            [&](auto fn) {
                Lock locked(base);
                return fn();
            },
            [&](Snapshot& snapshot, Rows& rows) { return player.capture(snapshot, rows); },
            [&](auto& part) { return player.owns(part); });
        if (acceptedPlan && !view.open && !view.closing && !view.shop && visit == epoch.load())
            state.trackAccessory(player, visit);
        if (!acceptedPlan && ctx->route != Route::hydrate) ++refused;
        return acceptedPlan;
    }
};
} // namespace vf::win::live
