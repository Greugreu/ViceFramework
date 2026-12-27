// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "../routing.hpp"
#include <bcrypt.h>
#include <bit>
#include <cmath>

namespace vf::win::fitting::geo {
// The renderer reads a single interleaved position stream and its packed
// connectivity. No skin weights, normals, textures or animation are edited.
constexpr U headerBytes = 128;
constexpr char original[] = "297728da8396260d30834ca0b21496107aebf07ff080482c3a26253649acf0c0";
struct Point {
    double x, y, z;
};
struct Packed {
    U x, y, z;
};
constexpr Packed decode(Q w) noexcept {
    return {U(((w >> 24) & 0xffff00) | ((w >> 8) & 255)), U(w >> 48), U(((w >> 8) & 0xffff00) | (w & 255))};
}
constexpr Q encode(Packed p) noexcept {
    return Q(p.z & 255) | (Q(p.x & 255) << 8) | (Q(p.z & 0xffff00) << 8) | (Q(p.x & 0xffff00) << 24) |
           (Q(p.y) << 48);
}
static_assert(encode(decode(0xfedcba9876543210ull)) == 0xfedcba9876543210ull);
inline bool digest(const B* p, U n, const char* expected) noexcept {
    B hash[32]{};
    if (!p || !n || !expected || strlen(expected) != 64 ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<B*>(p), n, hash, 32) < 0)
        return false;
    constexpr char digits[] = "0123456789abcdef";
    for (unsigned i = 0; i < 32; i++)
        if (expected[i * 2] != digits[hash[i] >> 4] || expected[i * 2 + 1] != digits[hash[i] & 15])
            return false;
    return true;
}
struct Quant {
    Point base{}, step{};
    static bool valid(double value, double bound) noexcept {
        return std::isfinite(value) && std::abs(value) < bound;
    }
    bool init(const B* h) noexcept {
        if (field<U>(h) != 0x4042 || field<U>(h, 108) != 1) return false;
        base = {field<float>(h, 100), field<float>(h, 104), field<float>(h, 96)};
        step = {field<float>(h, 116), field<float>(h, 120), field<float>(h, 112)};
        return valid(base.x, 1.5) && valid(base.y, 1.5) && valid(base.z, 1.5) && step.x > 1e-10 &&
               step.x < 1e-6 && step.y > 1e-9 && step.y < 1e-4 && step.z > 1e-10 && step.z < 1e-6;
    }
    Point unpack(Q word) const noexcept {
        const Packed p = decode(word);
        return {base.x + step.x * p.x, base.y + step.y * p.y, base.z + step.z * p.z};
    }
};
struct Delta {
    U index;
    Q before, after;
};
enum class Result { sent, changed, refused, conflict, invalid };
inline bool exchange(P p, Q expected, Q next) noexcept {
    if (!sensible(p, 8) || (p & 7)) return false;
    __try {
        return Q(InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(p), LONG64(next),
                                              LONG64(expected))) == expected;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// The host owns the GPU copy. Choose one immutable renderer profile by its
// exact file digest, then check the complete loaded routines before use.
// A new release needs a reviewed profile. No code search or host patching.
struct Windows {
    P cpu, size, gpu;
};
static_assert(sizeof(Windows) == 24);
struct RendererProfile {
    const char* name;
    U fileBytes;
    const char* fileHash;
    P upload, caller, globals;
    U uploadBytes, callerBytes;
    const char *uploadHash, *callerHash;
};
inline constexpr RendererProfile renderers[] = {
    {"Vodka 0.9.2", 44504576, "286fd48de30c2ee1638cfd88cf37002e3e44a0b69317090cfb2f46845283426d", 0x011bcfe0,
     0x087020, 0x029d2820, 927, 145, "6f9118a77bca7b05ccd5997af7659326211a12e18b2c2f7417975a4dec023322",
     "43083649d3a2c82f1fe8f6a80be5ac66f103820b0f71d3a989586098bfd414cc"},
    {"Vodka Continued 1.1.1", 40763392, "6f61e79bbba9353613f206ed05c78e200d4d56f3ad1a351ea3d859d420bea131",
     0x009dd020, 0x0cf400, 0x02649da0, 2079, 146,
     "7b86657a05e32278b13c4efa4d645f834d95a9f94d2831cac2a073c3a5316ef1",
     "f53607ae42ee11b01ce12d0f0eb5dad5d0d1b2c76a49b97ff1fa1a92a084a836"},
    {"Vodka Continued 1.1.3", 41789952, "ac3d36b67a41988170afa00452b36c09badc64d01a2bb0816cd497492b492c01",
     0x00f7cf30, 0xaa15f0, 0x027361a0, 1438, 145,
     "d4926eb3d87759611a4f20d5484070c15bd86ba004cde0b5b265f9a2e8491602",
     "c50c21ad5d74a05c82be945ccc83bd817f5842188169c89a29e4790f047e8f9f"},
};
inline constexpr U maxRoutine = 2079;
static_assert([] {
    for (const auto& r : renderers)
        if (!r.callerBytes || !r.uploadBytes || r.uploadBytes > maxRoutine || r.callerBytes > maxRoutine ||
            r.caller + r.callerBytes > r.fileBytes || r.upload + r.uploadBytes > r.fileBytes)
            return false;
    return true;
}());
inline const RendererProfile* matchFile(const wchar_t* file) noexcept {
    if (!file || !*file) return nullptr;
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return nullptr;
    LARGE_INTEGER size{};
    const RendererProfile* result = nullptr;
    if (GetFileSizeEx(h, &size)) {
        for (const auto& r : renderers) {
            if (size.QuadPart != r.fileBytes) continue;
            HANDLE m = CreateFileMappingW(h, nullptr, PAGE_READONLY, 0, 0, nullptr);
            if (!m) break;
            auto* p = static_cast<const B*>(MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0));
            if (p) {
                if (digest(p, r.fileBytes, r.fileHash)) result = &r;
                UnmapViewOfFile(p);
            }
            CloseHandle(m);
            if (result) break;
        }
    }
    CloseHandle(h);
    return result;
}
inline const RendererProfile* fileMatch(HMODULE host) noexcept {
    wchar_t file[1024]{};
    const DWORD n = GetModuleFileNameW(host, file, DWORD(std::size(file)));
    return n && n < std::size(file) ? matchFile(file) : nullptr;
}
struct Display {
    static constexpr P window = 0x09e1dac0;
    using Refresh = void(WINAPI*)(const Windows*, P, P);
    P host{}, image{};
    const RendererProfile* profile{};
    bool tried{};
    static bool executable(P h, P addr, U len) noexcept {
        MEMORY_BASIC_INFORMATION q{};
        if (!sensible(addr, len) ||
            VirtualQuery(reinterpret_cast<const void*>(addr), &q, sizeof q) != sizeof q ||
            q.State != MEM_COMMIT || q.Type != MEM_IMAGE || P(q.AllocationBase) != h ||
            (q.Protect & PAGE_GUARD) || P(q.BaseAddress) + q.RegionSize < addr + len)
            return false;
        U p = q.Protect & 0xff;
        return p == PAGE_EXECUTE_READ || p == PAGE_EXECUTE_WRITECOPY || p == PAGE_EXECUTE_READWRITE;
    }
    static bool routine(P module, P offset, U len, const char* hash) noexcept {
        B copy[maxRoutine];
        return sensible(module, 1) && offset < UINTPTR_MAX - module && len <= sizeof copy &&
               executable(module, module + offset, len) && bytes(module + offset, copy, len) &&
               digest(copy, len, hash);
    }
    static bool textMatches(P module, const RendererProfile* r) noexcept {
        return r && routine(module, r->upload, r->uploadBytes, r->uploadHash) &&
               routine(module, r->caller, r->callerBytes, r->callerHash);
    }
    bool open(P game) noexcept {
        if (!tried) {
            tried = true;
            const auto mod = GetModuleHandleW(nullptr);
            const auto* matched = mod && game ? fileMatch(mod) : nullptr;
            if (matched && textMatches(P(mod), matched)) {
                host = P(mod);
                image = game;
                profile = matched;
            }
        }
        return profile && host && image == game;
    }
    bool readWindow(Windows& w) const noexcept {
        if (!host || !image || !profile) return false;
        P ptrs[3]{};
        const P p = image + window;
        return load(host + profile->globals, ptrs) && ptrs[0] == p && ptrs[1] == p + 8 && ptrs[2] == p + 16 &&
               load(p, w) && sensible(w.cpu, 1) && sensible(w.gpu, 1) && w.size >= 390224 &&
               w.size <= (1ull << 40) && w.cpu + w.size < 0x800000000000ull &&
               w.gpu + w.size < 0x800000000000ull;
    }
    bool ready() const noexcept {
        Windows w{};
        return readWindow(w) && textMatches(host, profile);
    }
    bool sendRange(P positions, U length) const noexcept {
        Windows w{};
        if (!readWindow(w) || !length || length > 256 * 1024 || (length & 3) ||
            !sensible(positions, length) || (positions & 3) || !textMatches(host, profile))
            return false;
        const auto fn = std::bit_cast<Refresh>(host + profile->upload);
        __try {
            fn(&w, positions, length);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};
} // namespace vf::win::fitting::geo
