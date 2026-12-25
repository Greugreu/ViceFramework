#pragma once
// Selected add-on routines from letilav0/VISE v0.9.10
// plugins/vise-vfs/src/stream_hook.cpp and stream_index.hpp.
// Copyright (c) 2026 letilav0. MIT, see LICENSE in this directory.
// Adapted to use the current process reader. No hooks or slot replacement.
#include <bit>
#include <array>
namespace vf::win::addon {
inline constexpr uint16_t kInvalidRawEntryIndex = 0xFFFFu;
inline constexpr uint32_t kInvalidFileTypeId    = 0xFFu;
inline constexpr uint32_t kInvalidLocalSlot     = 0x3FFFFFu;
inline constexpr uint32_t kInvalidStrIndex      = 0xFFFFFFFFu;
constexpr uintptr_t kRvaRawStreamerInstancePtr      = 0x07BC7FC0u; // RawStreamer* global
constexpr uintptr_t kRvaRawStreamerVtable           = 0x0631CDD0u; // RawStreamer primary vtable
constexpr uintptr_t kRvaRegisterStreamingFile       = 0x0258E220u; // strPackfileManager::RegisterStreamingFile
constexpr uintptr_t kRvaGetStreamingModuleByTypeId  = 0x055AEC90u;
constexpr uintptr_t kRvaMakeStrIndex                = 0x04D9EDB0u;
// RawStreamer / fiCollection shared virtual table byte offsets.
constexpr std::size_t kVtableOffGetEntryIndex   = 0x2A8u;
constexpr std::size_t kVtableOffGetHash32       = 0x2B0u;
constexpr std::size_t kVtableOffGetHash64       = 0x2B8u;
constexpr std::size_t kVtableOffGetFileTypeId   = 0x2C0u;
constexpr std::size_t kVtableOffIsResource      = 0x308u;
constexpr std::size_t kRawStreamerProbeSlots    = 100u; // 0x320 bytes (covers through +0x318)
// strStreamingModule field & vtable byte offsets.
constexpr std::size_t kModOffBaseIndex          = 0x08u;
constexpr std::size_t kModVtableOffFindSlot     = 0x10u;
constexpr std::size_t kModVtableOffUsesHash64   = 0xC8u;
constexpr uint32_t kLookupKindHash32            = 3u;
constexpr uint32_t kLookupKindHash64            = 4u;
constexpr std::array<uint8_t, 16u> kExpectedRegisterPrologue = {
    0x41u, 0x57u, 0x41u, 0x56u, 0x41u, 0x55u, 0x41u, 0x54u,
    0x56u, 0x57u, 0x55u, 0x53u, 0x48u, 0x83u, 0xECu, 0x48u
};

struct StreamingLookupKey {
    uint32_t kind; // 3 = hash32, 4 = hash64
    uint32_t pad;
    uint64_t hash;
};
static_assert(sizeof(StreamingLookupKey) == 16u, "StreamingLookupKey must be 16 bytes");

using GetEntryIndexFn         = uint16_t (*)(void* self, const char* filename);
using GetHash32Fn             = uint32_t (*)(void* self, uint32_t handle);
using GetHash64Fn             = uint64_t (*)(void* self, uint32_t handle);
using GetFileTypeIdFn         = uint32_t (*)(void* self, uint32_t handle);
using IsResourceFn            = uint8_t  (*)(void* self, uint32_t handle);
using RegisterStreamingFileFn = uint32_t* (*)(uint32_t* out_str_index, uint32_t handle);
using GetStreamingModuleFn    = void*    (*)(uint32_t type_id);
using ModUsesHash64Fn         = uint8_t  (*)(void* mod);
using ModFindSlotFn           = void     (*)(void* mod, uint32_t* out_local_idx, const StreamingLookupKey* key);
using MakeStrIndexFn          = uint32_t* (*)(uint32_t base_index, uint32_t* out_str_index, uint32_t local_idx);

struct StreamAssetMeta {
    uint32_t file_type_id = kInvalidFileTypeId;
    uint32_t hash32 = 0;
    uint64_t hash64 = 0;
    bool is_resource = false;
};
inline bool safe_read_ptr(uintptr_t p,uintptr_t& v) noexcept {return load(p,v);}
inline bool safe_read_u32(uintptr_t p,uint32_t& v) noexcept {return load(p,v);}
inline bool safe_read_bytes(uintptr_t p,void* v,size_t n) noexcept {return bytes(p,v,n);}
template<class Fn> inline Fn vtable_slot_fn(uintptr_t table,size_t offset) noexcept {
    return std::bit_cast<Fn>(peek<uintptr_t>(table+offset));
}
inline bool read_verified_raw_streamer(uintptr_t game_base,
                                void*& out_instance,
                                uintptr_t& out_vtable) noexcept {
    out_instance = nullptr;
    out_vtable = 0u;
    if (game_base == 0u) {
        return false;
    }

    uintptr_t inst_addr = 0u;
    if (!safe_read_ptr(game_base + kRvaRawStreamerInstancePtr, inst_addr) || inst_addr == 0u) {
        return false;
    }

    uintptr_t observed_vt = 0u;
    const uintptr_t expected_vt = game_base + kRvaRawStreamerVtable;
    if (!safe_read_ptr(inst_addr, observed_vt) || observed_vt != expected_vt) {
        return false;
    }

    std::array<uintptr_t, kRawStreamerProbeSlots> vt_probe{};
    if (!safe_read_bytes(expected_vt, vt_probe.data(), sizeof(vt_probe))) {
        return false;
    }

    out_instance = reinterpret_cast<void*>(inst_addr);
    out_vtable = expected_vt;
    return true;
}

// Pure-POD SEH helpers (no C++ objects with destructors so MSVC __try compiles cleanly).

inline bool seh_bind_raw_file(void* raw_streamer,
                       uintptr_t raw_vtable,
                       const char* local_utf8_path,
                       uint16_t* out_raw_idx,
                       StreamAssetMeta* out_meta) noexcept {
    *out_raw_idx = kInvalidRawEntryIndex;
    *out_meta = StreamAssetMeta{};
    if (raw_streamer == nullptr || raw_vtable == 0u || local_utf8_path == nullptr) {
        return false;
    }

    auto fn_get_entry_idx = vtable_slot_fn<GetEntryIndexFn>(raw_vtable, kVtableOffGetEntryIndex);
    auto fn_get_hash32    = vtable_slot_fn<GetHash32Fn>(raw_vtable, kVtableOffGetHash32);
    auto fn_get_hash64    = vtable_slot_fn<GetHash64Fn>(raw_vtable, kVtableOffGetHash64);
    auto fn_get_type_id   = vtable_slot_fn<GetFileTypeIdFn>(raw_vtable, kVtableOffGetFileTypeId);
    auto fn_is_resource   = vtable_slot_fn<IsResourceFn>(raw_vtable, kVtableOffIsResource);

    if (fn_get_entry_idx == nullptr || fn_get_hash32 == nullptr ||
        fn_get_hash64 == nullptr || fn_get_type_id == nullptr || fn_is_resource == nullptr) {
        return false;
    }

#if defined(_MSC_VER)
    __try {
#endif
        const uint16_t raw_idx = fn_get_entry_idx(raw_streamer, local_utf8_path);
        *out_raw_idx = raw_idx;
        if (raw_idx == kInvalidRawEntryIndex) {
            return true;
        }
        const uint32_t raw_handle = static_cast<uint32_t>(raw_idx);
        out_meta->file_type_id = fn_get_type_id(raw_streamer, raw_handle);
        if (out_meta->file_type_id >= kInvalidFileTypeId) {
            return true;
        }
        out_meta->hash32 = fn_get_hash32(raw_streamer, raw_handle);
        out_meta->hash64 = fn_get_hash64(raw_streamer, raw_handle);
        out_meta->is_resource = (fn_is_resource(raw_streamer, raw_handle) != 0u);
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_raw_idx = kInvalidRawEntryIndex;
        *out_meta = StreamAssetMeta{};
        return false;
    }
#endif
}

inline bool seh_find_existing_slot(GetStreamingModuleFn fn_get_module,
                            MakeStrIndexFn fn_make_str_index,
                            uint32_t file_type_id,
                            uint32_t hash32,
                            uint64_t hash64,
                            uint32_t* out_local_idx,
                            uint32_t* out_str_index) noexcept {
    *out_local_idx = kInvalidLocalSlot;
    *out_str_index = kInvalidStrIndex;
    if (fn_get_module == nullptr || fn_make_str_index == nullptr) {
        return false;
    }

#if defined(_MSC_VER)
    __try {
#endif
        void* mod = fn_get_module(file_type_id);
        if (mod == nullptr) {
            return false;
        }
        const uintptr_t mod_addr = reinterpret_cast<uintptr_t>(mod);
        uintptr_t mod_vt = 0u;
        uint32_t base_index = 0u;
        if (!safe_read_ptr(mod_addr, mod_vt) || mod_vt == 0u ||
            !safe_read_u32(mod_addr + kModOffBaseIndex, base_index)) {
            return false;
        }

        auto fn_uses_hash64 = vtable_slot_fn<ModUsesHash64Fn>(mod_vt, kModVtableOffUsesHash64);
        auto fn_find_slot   = vtable_slot_fn<ModFindSlotFn>(mod_vt, kModVtableOffFindSlot);
        if (fn_uses_hash64 == nullptr || fn_find_slot == nullptr) {
            return false;
        }

        const uint8_t uses_hash64 = fn_uses_hash64(mod);
        StreamingLookupKey key{};
        if (uses_hash64 != 0u) {
            key.kind = kLookupKindHash64;
            key.pad = 0u;
            key.hash = hash64;
        } else {
            key.kind = kLookupKindHash32;
            key.pad = 0u;
            key.hash = static_cast<uint64_t>(hash32);
        }

        uint32_t local_idx = kInvalidLocalSlot;
        fn_find_slot(mod, &local_idx, &key);
        *out_local_idx = local_idx;

        if (local_idx != kInvalidLocalSlot) {
            uint32_t str_index = kInvalidStrIndex;
            (void)fn_make_str_index(base_index, &str_index, local_idx);
            *out_str_index = str_index;
        }
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_local_idx = kInvalidLocalSlot;
        *out_str_index = kInvalidStrIndex;
        return false;
    }
#endif
}

inline bool seh_register_addon(RegisterStreamingFileFn fn_original_register,
                        uint32_t raw_handle,
                        uint32_t* out_str_index) noexcept {
    *out_str_index = kInvalidStrIndex;
    if (fn_original_register == nullptr) {
        return false;
    }
#if defined(_MSC_VER)
    __try {
#endif
        uint32_t str_idx = kInvalidStrIndex;
        (void)fn_original_register(&str_idx, raw_handle);
        *out_str_index = str_idx;
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_str_index = kInvalidStrIndex;
        return false;
    }
#endif
}

} // namespace vf::win::addon
