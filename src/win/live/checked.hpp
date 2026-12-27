// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "screen.hpp"

namespace vf::win::live {
constexpr Q beginClick = 0x5646434845434b31ull, kitClick = 0x574452424b495431ull,
            endClick = 0x5646434c49434b31ull;
struct Signals {
    Q epoch{}, at{};
    U item{};
    U receive(Q epochId, Q marker, Q argument, Q now) noexcept {
        const auto old = std::exchange(*this, Signals{});
        const bool same = epochId && old.epoch == epochId && recent(now, old.at, 550);
        if (marker == beginClick && !argument && !same) *this = {epochId, now, 0};
        if (!same) return 0;
        if (marker == kitClick && !old.item && U(argument)) *this = {epochId, old.at, U(argument)};
        if (marker == endClick && argument == 1) return old.item;
        return 0;
    }
};

inline Q fingerprint(std::span<const B> data) noexcept {
    Q value = 14695981039346656037ull;
    for (B b : data)
        value = (value ^ b) * 1099511628211ull;
    return value;
}
struct Stamp {
    U at, len;
    Q digest;
};
inline bool verify(P base, Stamp mark) noexcept {
    B data[4096]{};
    return mark.len && mark.len <= sizeof data && bytes(base + mark.at, data, mark.len) &&
           fingerprint({data, mark.len}) == mark.digest;
}

namespace checked {
// These two short VF routines were assembled on an empty VM fixture.
//     predicate: push_local_0, push_i64 kitClick, native(2,1), return_1
//     dispatch:  call wrapper, jump back to the next selection instruction
//     wrapper:   enter(2,4), push_0, push_i64 beginClick, native(2,0)
//                push_param_0, push_param_1, call_virtual(2,0x211a,11)
//                push_i64 endClick, native(2,1), return_1
//     redirect:  jump dispatch
// Only the checked selection goes through the wrapper. The normal Wear
// branches, tab handlers and menu labels continue to run as usual.
struct Routines {
    std::array<B, 88> predicate{};
    std::array<B, 6> redirect{};
    bool operator==(const Routines&) const = default;
};
constexpr Routines event{{0x19, 0xb7, 0x70, 0xcb, 0xd0, 0xb0, 0x6a, 0x21, 0xcb, 0x8a, 0x37, 0xa1, 0x1f,
                          0xcd, 0x35, 0x38, 0x2f, 0x99, 0x0b, 0xb5, 0x8d, 0xe6, 0xb1, 0xb3, 0x85, 0xab,
                          0x3b, 0xa0, 0xc1, 0x2c, 0x95, 0xf8, 0x4e, 0xda, 0xb6, 0x37, 0xab, 0x25, 0xdd,
                          0x0b, 0x70, 0xcb, 0xd0, 0x03, 0xc8, 0x8f, 0xa9, 0xbf, 0x7d, 0x1c, 0x1f, 0xcd,
                          0x35, 0x38, 0x2f, 0x99, 0x0b, 0xd0, 0x7a, 0x08, 0xb7, 0x8c, 0x68, 0x40, 0x4f,
                          0xd6, 0xa2, 0xe1, 0x70, 0xcb, 0xd0, 0x03, 0xc8, 0x7b, 0x3d, 0xbf, 0x7d, 0x1c,
                          0x1f, 0xcd, 0x35, 0x38, 0x2f, 0x99, 0x0b, 0xb5, 0x8d, 0xe6},
                         {0x2c, 0x95, 0x0f, 0x55, 0xb9, 0x2d}};
constexpr U begin = 0x5e6c7c, action = 0x5e6cb0, selection = 0x982b1e, click = 0x983f02;
constexpr Stamp callers[] = {{0x378981, 157, 0x46492e89bf85a8f2ull},
                             {0x60e30b, 216, 0xc37016f85c706fd5ull},
                             {0x6804d8, 3597, 0x1ca196e3c0830887ull},
                             {0x8b3f91, 3626, 0x5dafc897a5e32b87ull},
                             {0x9826da, 277, 0xc928d10bae9a1d11ull}};
inline P program(P base) noexcept {
    const P pool = base + 0x09dd7c00, index = pool + 0x48, slots = pointer(pool), mapping = pointer(index);
    const U count = peek<U>(index + 28), cap = peek<U>(pool + 12), limit = peek<U>(index + 8);
    if (!slots || !mapping || peek<U>(pool + 8) != 56 || count == 0 || count > cap || cap > 4096 ||
        count > limit || limit > 4096 || peek<U>(pool + 16) != count)
        return 0;
    P result = 0;
    struct Script {
        U id, slot, flags;
    };
    Script batch[64]{};
    for (U i = 0; i < count;) {
        const U n = std::min(count - i, 64u);
        if (!bytes(mapping + i * sizeof(Script), batch, n * sizeof(Script))) return 0;
        for (U j = 0; j < n; ++j)
            if (batch[j].id == shopModule) {
                if (result || batch[j].slot >= cap) return 0;
                const P at = slots + batch[j].slot * 56;
                const P vm = pointer(at);
                if (!vm || peek<U>(vm + 16) != shopModule || peek<U>(vm + 24) != 0x6f ||
                    peek<U>(vm + 40) != 0x727c || peek<U>(vm + 248) != 0x9d2547 ||
                    pointer(vm + 232) != vm + 384 || pointer(at) != vm)
                    return 0;
                result = vm + 384;
            }
        i += n;
    }
    return slots == pointer(pool) && mapping == pointer(index) && count == peek<U>(index + 28) ? result : 0;
}
inline bool writable(P at, size_t n) noexcept {
    MEMORY_BASIC_INFORMATION region{};
    return sensible(at, n) &&
           VirtualQuery(reinterpret_cast<const void*>(at), &region, sizeof region) == sizeof region &&
           region.Type == MEM_PRIVATE && region.State == MEM_COMMIT && region.Protect == PAGE_READWRITE &&
           region.RegionSize >= n && at - P(region.BaseAddress) <= region.RegionSize - n;
}
inline bool read(P code, Routines& copy) noexcept {
    return load(code + action, copy.predicate) && load(code + click, copy.redirect);
}
template <size_t N> bool replace(P at, const std::array<B, N>& from, const std::array<B, N>& into) noexcept {
    std::array<B, N> now{};
    if (!writable(at, N) || !load(at, now) || from != now) return false;
    __try {
        std::memcpy(reinterpret_cast<void*>(at), into.data(), N);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return load(at, now) && now == into;
}
// The menu can receive a new version while an outfit is being applied.
// Track both pieces independently. Never leave a jump into a restored helper,
// and never roll back an interval changed by another owner.
enum class State { stock, helper, active, unknown };
constexpr State stateOf(const Routines& current, const Routines& stock) noexcept {
    if (current == stock) return State::stock;
    if (current == event) return State::active;
    if (current.predicate == event.predicate && current.redirect == stock.redirect) return State::helper;
    return State::unknown;
}

template <class Read, class Write> State transition(bool enable, Read inspect, Write write) {
    auto state = inspect();
    if (enable) {
        if (state != State::stock) return State::unknown;
        write(true, true);
        state = inspect();
        if (state != State::helper) return state;
        write(false, true);
        state = inspect();
        if (state != State::helper) return state;
        // The helper alone is redundant. Roll back, or retry on the next tick.
    } else if (state == State::active) {
        write(false, false);
        state = inspect();
    }
    if (state == State::helper) {
        write(true, false);
        state = inspect();
    }
    return state;
}
template <size_t N, size_t M>
bool original(std::array<B, N>& fn, size_t pos, const std::array<B, M>& installed, std::array<B, M>& saved,
              bool enable, Q digest) noexcept {
    if (N < M || pos > N - M) return false;
    auto first = fn.data() + pos;
    const bool patched = std::equal(installed.begin(), installed.end(), first);
    if (patched == enable) return false;
    if (enable)
        std::copy_n(first, M, saved.begin());
    else
        std::copy(saved.begin(), saved.end(), first);
    return fingerprint(fn) == digest;
}
struct Menu {
    P active{};
    Millis due{};
    Routines saved{};
    bool clearing{};
    bool change(P base, P code, bool enable) noexcept {
        Routines stock = enable ? Routines{} : saved, observed{};
        if (!read(code, observed)) return false;
        const State before = enable ? State::stock : stateOf(observed, stock);
        if (!enable && before == State::stock) {
            active = 0;
            clearing = false;
            return true;
        }
        if (before == State::unknown) return false;
        std::array<B, 868> rule{};
        std::array<B, 5663> choice{};
        if (!load(code + begin, rule) || !load(code + selection, choice) ||
            !original(rule, action - begin, event.predicate, stock.predicate, enable,
                      0xc56de9dc535d841aull) ||
            !original(choice, click - selection, event.redirect, stock.redirect,
                      enable || before == State::helper, 0xc7901a13edd9262full) ||
            !std::equal(stock.redirect.begin(), stock.redirect.end(), event.predicate.begin() + 62))
            return false;
        if (enable)
            for (auto callerStamp : callers)
                if (!verify(code, callerStamp)) return false;
        if (stateOf(observed, stock) != before || !writable(code + action, 88) ||
            (before != State::helper && !writable(code + click, 6)))
            return false;
        if (enable) saved = stock;
        const auto inspect = [&] {
            Routines current{};
            return program(base) == code && read(code, current) ? stateOf(current, stock) : State::unknown;
        };
        bool touched = false;
        const State after = transition(enable, inspect, [&](bool helper, bool on) {
            if (program(base) != code) return;
            touched = true;
            const auto& a = on ? stock : event;
            const auto& b = on ? event : stock;
            if (helper)
                replace(code + action, a.predicate, b.predicate);
            else
                replace(code + click, a.redirect, b.redirect);
        });
        if (enable && !touched) return false;
        active = after == State::stock ? 0 : code;
        clearing = active && (!enable || after != State::active);
        return after == (enable ? State::active : State::stock);
    }
    void tick(const Bridge& host, bool open, Millis now) noexcept {
        if (!open && !active) {
            due = 0;
            return;
        }
        if (open && now < due) return;
        due = now + 1000;
        const P code = program(host.base);
        if (!code) return;
        if (active && code != active) {
            active = 0;
            clearing = false;
        }
        if (active && open && !clearing) {
            Routines observed{};
            if (!read(active, observed) || observed != event)
                clearing = true;
            else
                return;
        }
        const bool install = open && !clearing;
        if (change(host.base, code, install))
            host.msg(install ? "Wardrobe checked Remove active" : "Wardrobe menu restored");
        else if (install) {
            if (!active) due = now + 10000;
            host.msg("Checked Remove skipped, unrecognized or busy wardrobe menu");
        }
    }
};
} // namespace checked
} // namespace vf::win::live
