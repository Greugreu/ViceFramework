// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "service.hpp"
#ifdef VF_NATIVE_WARDROBE
#include <vise/entry_hook.hpp>
#endif

namespace vf::win::live {
// Both adapters run this code. Only the host's method of subscribing to a
// matched function differs. Do not chain an unknown handler or edit its data.
inline constexpr Stamp profile[] = {
    {0x2791bb0, 12, 0xb9ff4fd494bab900ull}, // job
    {0x3e49510, 13, 0xc4166623d936a42full}, // exclusions
    {0x27743b0, 11, 0x5be283f1bc6e8480ull}, // finish
    {0x3e83cf0, 13, 0x555a9364ef37d3d2ull}, // signal
    {0x5ebbd30, 12, 0xece82aff28b19cbfull}, // catalogue root
    {categoryQuery - 5, 9, 0xad306035f519da56ull},
    {itemQuery - 5, 9, 0xa61398d196a39f91ull},
    {hashQuery - 5, 9, 0xa890c94342799d02ull},
    {0x3e49490, 12, 0x40eafa5feec0b20dull}, // group
    {0x2791db4, 12, 0x1d7ddda63f3bb7d1ull}, // inspect
    {0x2778011, 5, 0x48d55587f58524a7ull},  // ref
    {0x8747f4, 7, 0x666452a263e03da5ull},   // lookup
    {0x2773c10, 19, 0x1721e682a2f2db37ull}, // basic
    {0x27a4e60, 19, 0x1721e682a2f2db37ull}, // extended
    {0x2772240, 17, 0x5ee89a1d5b69b21dull}, // inventory
    {0x3e47940, 12, 0x44df896a2b329dfaull}, // valid fit
    // The title lock is shared with other mods. We only consume this API.
    // Verify both wardrobe callers and their lock argument. Requiring a
    // pristine callee would reject normal Salon Plus and emote installs.
    {0x2773edc, 12, 0x73ba06355ca4ca16ull}, // acquire
    {0x2773fc8, 12, 0x0819baa1ffe60827ull}, // release
    {0x2776b30, 12, 0xc02b5ba3e1ee3257ull}, // temporary
    {0x2772490, 12, 0x6643581a58b7f740ull}, // read
    {0x2777040, 12, 0x879cbc5fdb0a6951ull}, // drop
    {0x1d8e120, 12, 0x045aa609d2bdb0deull}, // add
};
enum class Registration { ok, busy, declined };
struct Subscription {
    void* original = nullptr;
#ifdef VF_NATIVE_WARDROBE
    vise::core::EntryHook entry;
#else
    vise_handle_t handle{};
#endif
    Registration attach(const Bridge& b, Stamp guard, void* replacement) noexcept {
        B before[32]{};
        if (!guard.len || guard.len > sizeof before || !bytes(b.base + guard.at, before, guard.len) ||
            fingerprint({before, guard.len}) != guard.digest)
            return Registration::declined;
#ifdef VF_NATIVE_WARDROBE
        using Result = vise::core::EntryHookResult;
        const auto result = entry.install(reinterpret_cast<void*>(b.base + guard.at), replacement,
                                          {before, guard.len}, &original);
        if (result == Result::busy) return Registration::busy;
        return result == Result::ok ? Registration::ok : Registration::declined;
#else
        auto* api = b.api;
        if (!api || !api->register_hook || !api->unregister_hook || vise_handle_valid(handle))
            return Registration::declined;
        vise_hook_desc_v1 descriptor{sizeof descriptor, 0,      guard.at,  replacement,
                                     &original,         before, guard.len, 0};
        vise_handle_t next{};
        const auto result = api->register_hook(api->ctx, &descriptor, &next);
        if (result == VISE_ERR_UNAVAILABLE) return Registration::busy;
        if (result != VISE_OK) return Registration::declined;
        handle = next;
        return Registration::ok;
#endif
    }
    bool detach(const Bridge& b) noexcept {
#ifdef VF_NATIVE_WARDROBE
        (void)b;
        if (!entry.installed() || entry.uninstall()) return true;
        entry.disarm();
        return false;
#else
        if (!vise_handle_valid(handle)) return true;
        if (!b.api || !b.api->unregister_hook || b.api->unregister_hook(b.api->ctx, handle) != VISE_OK)
            return false;
        handle = {};
        return true;
#endif
    }
    template <class Fn> Fn call() const noexcept { return reinterpret_cast<Fn>(original); }
};

struct Host {
    Service service;
    Subscription jobs, lists, finish, signals, racks;
    std::atomic<U> mode{};
    bool tried{};
    U checksMade{};
    Q retryAt{};
    U busyAttempts{};
    bool release(const Bridge& b) noexcept {
        service.enabled = false;
        bool detached = true;
        for (auto part : {&racks, &signals, &finish, &lists, &jobs}) {
            if (!part->detach(b)) detached = false;
        }
        return detached;
    }
    Registration subscribe(const Bridge& b, std::span<const Stamp, 5> locations) noexcept;
    Registration install(const Bridge& b) noexcept;
    bool schedule(Registration result, Q now) noexcept {
        if (result != Registration::busy || ++busyAttempts > 5) return false;
        tried = false;
        retryAt = now + 500;
        return true;
    }
    void start(const Bridge& b, const fs::path& plugins) noexcept {
        const auto now = GetTickCount64();
        if (tried || now < retryAt) return;
        tried = true;
        try {
            std::error_code ec;
            if (fs::exists(plugins / "ViceFramework" / "disable-wardrobe.txt", ec) || ec) {
                b.msg("Live wardrobe disabled by local configuration");
                return;
            }
            if (!compatible(b.base)) {
                // A provider can briefly reserve kit lookup while loading a save.
                // Wait for that original entry to return before installing anything.
                if (++checksMade < 120) {
                    if (checksMade == 1) b.msg("Waiting for the unmodified wardrobe catalogue");
                    retryAt = now + 500;
                    tried = false;
                } else
                    b.msg("Live wardrobe skipped, unknown or occupied catalogue entry");
                return;
            }
            // A pre-existing host with this versioned interface already
            // owns the menu, request and geometry lifecycle. Give it the
            // same public plan/lookup service as older VF installations.
            auto previous = GetModuleHandleW(L"vi_body.dll");
            if (previous && GetProcAddress(previous, "vf_wardrobe_view_v1")) {
                mode = VF_WARDROBE_DELEGATED;
                b.msg("Live wardrobe delegated to the existing layer host, no duplicate handlers");
                return;
            }
            const auto result = install(b);
            if (result != Registration::ok) {
                if (schedule(result, now)) {
                    if (busyAttempts == 1) b.msg("Waiting to register the wardrobe after a busy frame");
                    return;
                }
                b.msg("Live wardrobe idle, unsupported or occupied entry. Pack registration remains "
                      "available.");
                return;
            }
            service.enabled = true;
            mode = VF_WARDROBE_ACTIVE;
            b.msg("Live wardrobe active, waiting for the local home or trunk wardrobe");
        } catch (...) {
            release(b);
            b.msg("Live wardrobe unavailable, continuing with pack registration");
        }
    }
    void tick(const Bridge& b, Millis now) noexcept {
        if (mode == VF_WARDROBE_PAUSED) {
            if (now >= retryAt) {
                retryAt = now + 250;
                service.cleanup(b, now);
            }
            return;
        }
        if (mode != VF_WARDROBE_ACTIVE || !service.enabled) return;
        try {
            if (!service.paused) service.tick(b, now);
            if (!service.paused) return;
            b.msg("Live wardrobe paused after an incomplete change, restart before using the wardrobe");
        } catch (...) {
            service.paused = true;
            b.msg("Live wardrobe paused after an unexpected error");
        }
        mode = VF_WARDROBE_PAUSED;
        service.cleanup(b, now);
        retryAt = now + 250;
    }
    void stop(const Bridge& b) noexcept {
        const auto old = mode.exchange(VF_WARDROBE_IDLE);
        if (old == VF_WARDROBE_ACTIVE || old == VF_WARDROBE_PAUSED) {
            try {
                service.stop(b);
            } catch (...) {
            }
            // VISE removes its own subscriptions before shutdown.
#ifdef VF_NATIVE_WARDROBE
            release(b);
#endif
        }
        tried = false;
        checksMade = 0;
        busyAttempts = 0;
        retryAt = 0;
    }
};
#ifdef VF_NATIVE_WARDROBE
// The native App is pinned before any callbacks are registered. Its
// subscriptions must not uninstall themselves under the loader lock at exit.
inline std::atomic<Host*> resident{};
inline Host* currentHost() noexcept {
    return resident.load(std::memory_order_acquire);
}
#else
inline Host host;
inline Host* currentHost() noexcept {
    return &host;
}
#endif
inline P VISE_CALL onList(U id) {
    auto& active = *currentHost();
    P result = active.lists.call<Query::GetList>()(id);
    return Walk::active ? Walk::choose(id, result) : result;
}
inline P VISE_CALL onJob(P context) {
    auto& active = *currentHost();
    Granted grant;
    if (active.service.enabled && !active.service.paused && active.service.hasRules) try {
            grant = active.service.job(context);
        } catch (...) {
        }
    Walk scope(grant.get());
    return active.jobs.call<P (*)(P)>()(context);
}
// The menu can cache an entire rack, skipping the ordinary item list.
// Leave category and item data unmodified and return the exact result.
using FindCatalogue = P(VISE_CALL*)(P, U, U);
__declspec(noinline) inline P VISE_CALL onRack(P array, U count, U catalogue) {
    auto& active = *currentHost();
    const P caller = reinterpret_cast<P>(_ReturnAddress());
    const P result = active.racks.call<FindCatalogue>()(array, count, catalogue);
    if (result && active.service.enabled && !active.service.paused) {
        const U source = catalogueCall(caller - active.service.base);
        if (source) {
            const P ctx = pointer(titleBlock(active.service.tls) + 0x1470);
            if (wardrobeActor(catalogue)) active.service.observedRack = catalogue;
            active.service.screen.observe(catalogue, source, ctx, GetTickCount64());
        }
    }
    return result;
}
inline void VISE_CALL onSignal(P ctx) {
    auto& active = *currentHost();
    if (active.service.signalReady) {
        try {
            if (active.service.marker(ctx)) return;
        } catch (...) {
        }
    }
    active.signals.call<void (*)(P)>()(ctx);
}
inline U processRequest(P request, P sp) {
    auto& active = *currentHost();
    Service::Pending change{};
    bool planned = false;
    try {
        planned = active.service.prepare(request, sp, active.lists.call<Query::GetList>(), change);
    } catch (...) {
    }
    const U result = active.finish.call<U (*)(P)>()(request);
    if (planned && B(result) && active.service.enabled) {
        try {
            active.service.accepted(std::move(change));
        } catch (...) {
        }
    }
    return result;
}
__declspec(noinline) inline U VISE_CALL onFinish(P request) {
    auto& active = *currentHost();
    // Capture the entry return slot before entering any nested helper.
    const P sp = reinterpret_cast<P>(_AddressOfReturnAddress());
    if (!active.service.enabled || active.service.paused) return active.finish.call<U (*)(P)>()(request);
    return processRequest(request, sp);
}
inline Registration Host::install(const Bridge& b) noexcept {
    const auto slot = titleSlot(b.base);
    if (slot < 0 || slot >= 4096) return Registration::declined;
    service.base = b.base;
    service.tls = U(slot);
    for (auto part : profile)
        if (!verify(b.base, part)) {
            b.msg("Wardrobe compatibility check declined at %08X", part.at);
            return Registration::declined;
        }
    return subscribe(b, std::span(profile).first<5>());
}

inline Registration Host::subscribe(const Bridge& b, std::span<const Stamp, 5> locations) noexcept {
    const std::pair<Subscription*, void*> entries[] = {{&jobs, reinterpret_cast<void*>(&onJob)},
                                                       {&lists, reinterpret_cast<void*>(&onList)},
                                                       {&finish, reinterpret_cast<void*>(&onFinish)},
                                                       {&signals, reinterpret_cast<void*>(&onSignal)},
                                                       {&racks, reinterpret_cast<void*>(&onRack)}};
    static_assert(std::size(entries) == decltype(locations)::extent);
    for (size_t i = 0; i < std::size(entries); ++i) {
        const auto status = entries[i].first->attach(b, locations[i], entries[i].second);
        if (status != Registration::ok) {
            // A partial installation must remain inert. Only retry after
            // all earlier callbacks are confirmed detached.
            return release(b) ? status : Registration::declined;
        }
    }
    return Registration::ok;
}

} // namespace vf::win::live

extern "C" __declspec(dllexport) uint32_t vf_wardrobe_status_v1() noexcept {
    const auto* instance = vf::win::live::currentHost();
    return instance ? instance->mode.load() : VF_WARDROBE_IDLE;
}
