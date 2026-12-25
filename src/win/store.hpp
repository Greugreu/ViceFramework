// SPDX-License-Identifier: MPL-2.0
#pragma once
// Local VISE script-thread helpers. This file only reads our current process.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <array>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <vise.h>
#include "viceframework.hpp"
namespace vf::win {
using U = uint32_t;
using P = uintptr_t;
using B = uint8_t;
using W = uint16_t;
using Q = uint64_t;
static_assert(sizeof(P) == 8);
constexpr U baseState = normalFit;
constexpr U imageSize = 0xb06d000, stamp = 0x6af783d4, catalogs = 0xab566c0, shopRva = 0xabb8e50;
constexpr U funds = 0xabb9aa8, items = 0xabb75a0;
constexpr size_t stride = 0xb8;
constexpr size_t maxParts = 32;
template <size_t N> constexpr vise_str_view_t view(const char (&a)[N]) noexcept {
    return {a, N - 1};
}
template <class T> T field(const void* p, size_t off = 0) noexcept {
    T t{};
    memcpy(&t, static_cast<const B*>(p) + off, sizeof t);
    return t;
}
inline bool sensible(P a, size_t n) noexcept {
    return n && n <= 0x2000000 && a >= 0x10000 && a < 0x800000000000ull - n;
}
inline bool bytes(P p, void* out, size_t n) noexcept {
    SIZE_T got = 0;
    return sensible(p, n) &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), out, n, &got) && got == n;
}
template <class T> bool load(P p, T& t) noexcept {
    return bytes(p, &t, sizeof t);
}
template <class T> T peek(P p) noexcept {
    T t{};
    return load(p, t) ? t : T{};
}
struct Bridge {
    const vise_host_api_v1* api = nullptr;
    vise_handle_t tick{};
    P base = 0;
    void msg(const char* fmt, ...) const noexcept {
        char line[480] = "[ViceFramework] ";
        constexpr size_t n = sizeof("[ViceFramework] ") - 1;
        va_list args;
        va_start(args, fmt);
        vsnprintf_s(line + n, sizeof(line) - n, _TRUNCATE, fmt, args);
        va_end(args);
        api->log(api->ctx, VISE_LOG_INFO, {line, strlen(line)});
    }
    bool ready() noexcept {
        int32_t yes = 0;
        if (api->query_capability(api->ctx, view("script_tick"), &yes) != VISE_OK || !yes) return false;
        vise_target_image_info_v1 i{};
        i.size = sizeof i;
        if (api->target_image(api->ctx, &i) != VISE_OK || !i.build.data || i.build.len != 7 ||
            memcmp(i.build.data, "1.0.2.1", 7) || i.coff_timestamp != stamp || i.image_size != imageSize ||
            i.base_address < 0x10000 || i.base_address > UINTPTR_MAX - imageSize || (i.base_address & 4095))
            return false;
        base = static_cast<P>(i.base_address);
        return true;
    }
};
struct Span {
    P list;
    W count, capacity;
    U pad;
};
static_assert(sizeof(Span) == 16);
inline bool span(P a, Span& s, U cap = 65535) noexcept {
    return load(a, s) && s.count <= cap &&
           (!s.count || (s.list >= 65536 && !(s.list & 3) && s.list <= UINTPTR_MAX - 0x2000000u));
}
inline P row(P a, size_t width, U key) noexcept {
    Span s{};
    if (!span(a, s) || !s.count) return 0;
    unsigned low = 0, high = s.count;
    while (low < high) {
        const unsigned mid = (low + high) / 2;
        U k = 0;
        if (!load(s.list + width * mid, k)) return 0;
        if (k < key)
            low = mid + 1;
        else
            high = mid;
    }
    const P p = s.list + width * low;
    return low < s.count && peek<U>(p) == key ? p : 0;
}
struct Record {
    U id, parent, n, limit;
    P parts;
    U layer, palette;
    B tint[3], flag;
    U preset;
    B tail[0x30];
};
struct Part {
    U state, flags;
    Q drawable, colour, normal, material, aux;
    P assets;
    W assetCount, assetMax;
    U pad;
    U palette;
    B tail[0x74];
};
static_assert(sizeof(Record) == 88 && offsetof(Record, preset) == 36 && offsetof(Record, parts) == 16);
static_assert(sizeof(Part) == stride && offsetof(Part, palette) == 64 && offsetof(Part, normal) == 24);
struct Kit {
    Record rec{};
    std::array<Part, maxParts> parts{};
};
struct Book {
    P ptr = 0, dense = 0, buckets = 0;
    U count = 0, groups = 0;
    bool refresh(P base) noexcept {
        B head[48]{};
        if (!load(base + catalogs, ptr) || !bytes(ptr, head, sizeof head)) return false;
        count = field<U>(head, 12);
        dense = field<P>(head, 16);
        groups = field<U>(head, 24);
        buckets = field<P>(head, 32);
        return head[40] == 1 && groups && !(groups & (groups - 1)) && groups <= 131072 && count &&
               count < 1000000 && count <= groups * 16 && sensible(dense, 88) && sensible(buckets, 208) &&
               !(dense & 7) && !(buckets & 7);
    }
    bool same(P base) const noexcept {
        Book b{};
        return b.refresh(base) && ptr == b.ptr && dense == b.dense && buckets == b.buckets &&
               count == b.count && groups == b.groups;
    }
    enum Status { bad = -1, missing = 0, found = 1 };
    Status locate(U key, P& slot, W* refs = nullptr) const noexcept {
        slot = 0;
        if (!key || !groups) return bad;
        const U init = (key >> 7) & (groups - 1);
        for (U j = 0; j < groups && j < 512; j++) {
            B buf[208]{};
            const P at = buckets + ((init + j) & (groups - 1)) * sizeof buf;
            if (!load(at, buf)) return bad;
            bool space = false;
            for (unsigned k = 0; k < 16; k++) {
                if (buf[k] & 0x80) {
                    space = true;
                    continue;
                }
                if (buf[k] != (key & 127)) continue;
                const B* e = buf + 16 + 12 * k;
                if (field<U>(e) != key) continue;
                const U idx = field<U>(e, 4);
                if (idx >= count) return bad;
                slot = dense + idx * sizeof(Record);
                if (peek<U>(slot) != key) {
                    slot = 0;
                    return bad;
                }
                if (refs) *refs = field<W>(e, 8);
                return found;
            }
            if (space) return missing;
        }
        return bad;
    }
    bool read(U id, Kit& data) const noexcept {
        P addr = 0;
        if (locate(id, addr) != found || !load(addr, data.rec) || data.rec.id != id || data.rec.n > maxParts)
            return false;
        return !data.rec.n || bytes(data.rec.parts, data.parts.data(), data.rec.n * stride);
    }
};
inline U cash(P base, U id, U index = 0x30) noexcept {
    const P t = peek<P>(base + funds);
    const P cost = t ? row(t + index, 40, id) : 0;
    Span types{}, money{};
    if (!cost || !span(cost + 24, types, 64) || !types.count || !span(types.list + 16, money, 16) ||
        money.count != 1 || peek<U>(money.list) != 0x7c407083u)
        return 0;
    return peek<U>(money.list + 4);
}
inline bool service(const vise_host_api_v1* h) noexcept {
    return h && vise_host_compatible(h) && h->target_image && h->query_capability && h->log &&
           h->register_tick && h->unregister_tick;
}
} // namespace vf::win
