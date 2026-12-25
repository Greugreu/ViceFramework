// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "store.hpp"
#include "build_check.hpp"
#include <bcrypt.h>
#include <title_tls_decode.hpp>
#include <vise/game_ui.hpp>
#include <bit>
namespace vf::win {
// Use the catalog manager's own operations only with a matched game image.
// VISE's own decoder handles the two instructions Vodka relocates to the
// title's Windows TLS slot. The verifier works only on temporary read buffers.
// Check every other byte as before, and require the same scheme and slot at
// both sites. It never writes to the image or invokes a redirect.
inline bool compatible(P base, const Bridge* h = nullptr) noexcept {
    if (!base || base > UINTPTR_MAX - imageSize) return false;
    namespace tls = vise_menu::tls_decode;
    int observed = -2;
    unsigned seen = 0;
    constexpr const char* names[] = {"catalog synchronization", "catalog insert", "kit lookup", "allocation"};
    static_assert(std::size(checks) == std::size(names));
    for (const Check& c : checks) {
        const char* name = names[&c - checks];
        auto stop = [&](const char* reason) {
            if (h) h->msg("build check failed at %s (%s)", name, reason);
            return false;
        };
        B code[128]{}, digest[32]{};
        if (c.rva >= imageSize || c.extent > sizeof code || c.extent > imageSize - c.rva ||
            !bytes(base + c.rva, code, c.extent))
            return stop("read");
        const U offset = c.rva == 0x4b40u ? 18 : c.rva == 0x65fb0u ? 42 : 0;
        if (offset) {
            if (offset + tls::kTitleTlsLoadSize > c.extent) return stop("TLS bounds");
            P target = 0;
            const int kind = tls::decode_title_tls_load(code + offset, base + c.rva + offset, target);
            int slot = -1;
            if (kind == 1) {
                B shim[tls::kTitleTlsThunkSize]{};
                if (!bytes(target, shim, sizeof shim)) return stop("TLS target");
                slot = tls::decode_title_tls_thunk(shim);
                if (slot < 0) return stop("unrecognized TLS mapping");
                memcpy(code + offset, shim, tls::kTitleTlsLoadSize);
            } else if (kind != 0)
                return stop("unknown TLS access");
            if (seen && slot != observed) return stop("inconsistent TLS slots");
            observed = slot;
            ++seen;
        }
        if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, code, c.extent, digest, 32) < 0)
            return stop("digest unavailable");
        const char* digits = "0123456789abcdef";
        for (U k = 0; k < 32; k++) {
            if (c.sha[k * 2] != digits[digest[k] >> 4] || c.sha[k * 2 + 1] != digits[digest[k] & 15])
                return stop("digest mismatch");
        }
    }
    if (h) h->msg("checked 4 clothing functions, TLS accesses=%u slot=%d", seen, observed);
    return seen == 2;
}
struct Runtime {
    using Provider = bool (*)(vise_gameui_api_v1&) noexcept;
    P base;
    const Bridge* log = nullptr;
    Provider provider = nullptr;
    bool verified() const noexcept { return compatible(base, log); }
    bool gameUI(vise_gameui_api_v1& table) const noexcept {
        if (provider) return provider(table);
        using Get = int(VISE_CALL*)(void*, uint32_t);
        auto* core = GetModuleHandleW(L"vise_core.dll");
        if (!core) return false;
        auto get = std::bit_cast<Get>(GetProcAddress(core, "vise_core_get_gameui_api"));
        return get && get(&table, sizeof table) != 0;
    }
    bool insert(const Record& rec) const noexcept {
        using F = void (*)(B, const Record*);
        if (!rec.id || !rec.n || rec.n > maxParts || rec.limit != rec.n || !rec.parts || !rec.layer)
            return false;
        static_assert(checks[1].rva == 0x03e4a090u);
        __try {
            reinterpret_cast<F>(base + checks[1].rva)(0, &rec);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    void* allocate(size_t n) const noexcept {
        using F = void* (*)(Q, Q);
        if (!n || n > 0x20000) return nullptr;
        static_assert(checks[3].rva == 0x04d9c140u);
        __try {
            return reinterpret_cast<F>(base + checks[3].rva)(16, n);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return nullptr;
        }
    }
};
} // namespace vf::win
