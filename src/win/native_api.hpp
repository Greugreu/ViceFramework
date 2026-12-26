// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "vise_host.hpp"
#include <vise/native_registry.hpp>
#include <vise/native_items.hpp>
#include <vise/native_store.hpp>

namespace vf::native {
using namespace vf::win;

// This bridge is private to the DLL. It accepts a fixed list of calls and no
// addresses, user-supplied script functions, grants or equip commands.
template <class Read>
vise_status_t route(vise::core::NativeRegistry& services, Read& game, Q key,
                    vise_native_ctx_v1* in) noexcept {
    if (!in || in->size != sizeof *in) return VISE_ERR_INVALID_ARG;
    in->return_count = 0;
    unsigned required = 0;
    switch (key) {
    case kitLayer:
    case kitLoaded:
    case priceClear:
        required = 1;
        break;
    case itemAdd:
    case setLike:
    case preload:
        required = 2;
        break;
    case priceSet:
        required = 3;
        break;
    case sourceCheck:
        required = 5;
        break;
    default:
        return VISE_ERR_NOT_SUPPORTED;
    }
    if (in->arg_count != required || !in->args[0]) return VISE_ERR_INVALID_ARG;
    for (unsigned i = 0; i < required; ++i)
        if (in->args[i] > UINT32_MAX) return VISE_ERR_INVALID_ARG;
    if (key == kitLayer || key == sourceCheck) {
        if (key == sourceCheck && (in->args[1] || in->args[4])) return VISE_ERR_INVALID_ARG;
        U result = 0;
        bool ok = key == kitLayer ? game.layer(U(in->args[0]), result)
                                  : game.listed(U(in->args[0]), U(in->args[2]), U(in->args[3]), result);
        if (!ok) return VISE_ERR_UNAVAILABLE;
        in->returns[0] = result;
        in->return_count = 1;
        return VISE_OK;
    }
    for (unsigned i = 1; i < required; ++i)
        if (!in->args[i]) return VISE_ERR_INVALID_ARG;
    if (key == priceSet && in->args[1] > 10000000) return VISE_ERR_INVALID_ARG;
    vise::core::NativeCallContext ctx{};
    for (unsigned i = 0; i < required; ++i)
        if (!ctx.push_u64(in->args[i])) return VISE_ERR_INVALID_ARG;
    auto status = services.invoke(key, ctx);
    if (status != VISE_OK) return status;
    if (ctx.return_count != 1) return VISE_ERR_UNAVAILABLE;
    in->returns[0] = ctx.return_u64();
    in->return_count = 1;
    return VISE_OK;
}

inline bool supported(P base) noexcept {
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    return base >= 65536 && base <= UINTPTR_MAX - imageSize && !(base & 4095) && load(base, dos) &&
           dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew >= 64 && dos.e_lfanew <= 4096 &&
           load(base + static_cast<U>(dos.e_lfanew), nt) && nt.Signature == IMAGE_NT_SIGNATURE &&
           nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 && nt.FileHeader.TimeDateStamp == stamp &&
           nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt.OptionalHeader.SizeOfImage == imageSize;
}
inline bool frameReady(P thread) noexcept {
    if (!sensible(thread, 0x50)) return false;
    P stack[2]{};
    if (!load(thread + 0x40, stack) || stack[1] < stack[0] || (stack[0] & 7)) return false;
    P n = stack[1] - stack[0];
    B entry[0x38]{};
    return n <= 64 * 4096 && !(n % sizeof entry) && load(stack[0], entry) && load(stack[1], entry);
}
struct RestorePolicy {
    std::map<U, U> products;
    static std::string unsupported(const Item& item) {
        if (item.source == Source::modmee) return "a Modmee library entry needs the VISE adapter and Modmee";
        if (item.source == Source::provider) return "a native VISE provider needs the VISE adapter";
        return {};
    }
    void select(Library& library, const Preload& previous) {
        products.clear();
        for (auto& pack : library.packs) {
            std::erase_if(pack.items, [&](const Item& item) {
                try {
                    if (auto reason = unsupported(item); !reason.empty()) throw Error(reason);
                    if (previous.check(item)) products.emplace(item.sku, item.base);
                    return false;
                } catch (const Error& e) {
                    library.errors.push_back(item.key() + ": " + e.what());
                    return true;
                }
            });
        }
        std::erase_if(library.packs, [](const Pack& pack) { return pack.items.empty(); });
    }
    bool allowed(U sku, U base) const noexcept {
        auto it = products.find(sku);
        return it != products.end() && it->second == base;
    }
};
} // namespace vf::native
