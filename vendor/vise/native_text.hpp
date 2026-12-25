#pragma once
// Adapted from letilav0/VISE v0.9.10 core/src/game_ui.cpp.
// Copyright (c) 2026 letilav0. MIT, see LICENSE.
// Only the session text table, its lookup and their supporting declarations.
// Namespaced privately. No page, overlay, or plugin loader functionality.
#include <vise.h>
#include <vise/fault_guard.hpp>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
namespace vf::native::text {
using vise::core::invoke_guarded;
using GameUiTextRedirect = uint32_t (*)(uint32_t) noexcept;
// Text hook: a reserved hash range ("LARP") and a bounded string map.
constexpr uint32_t text_hash_base = 0x4C415250u;
constexpr uint32_t text_hash_first = text_hash_base + 1u;
constexpr std::size_t text_hook_max_entries = 256u;
// Mods' free-text labels: a range ("LABL") and a pool of their own, so labels
// cannot use up the bridge's words.
constexpr uint32_t label_hash_first = 0x4C41424Cu + 1u;
constexpr std::size_t label_max_entries = 1024u;
// Mods' set texts: hashes the caller chooses, whose words can change. A hash
// keeps its slot for the session; the table stays at most half full.
constexpr std::size_t set_text_max = 512u;
constexpr std::size_t set_text_table = 1024u;
constexpr std::size_t page_body_max = 4096u;
constexpr uint64_t text_any_table = 0xFFFFFFFEA5B67FD4ull;
constexpr uint32_t text_fixed_settings_hash = 0x4D214AACu;
constexpr std::size_t text_max = 255u;
// ---------------------------------------------------------------------------
// Text hook: our hashes resolve through a synthetic text entry whose +8
// method writes the string to record +0x18. The hot lookup path reads an
// atomic hash table without a lock; insertion is serialized.
// ---------------------------------------------------------------------------

struct TextEntry {
    const void* const* vtable;
    std::atomic<const char*> text;
};
static_assert(sizeof(TextEntry) == 2u * sizeof(void*),
              "TextEntry must stay pointer-pair sized for the game's text lookup");
static_assert(std::atomic<const char*>::is_always_lock_free,
              "TextEntry::text must be lock-free");

bool VISE_CALL text_entry_get(void* self, int, void* record) noexcept
{
    const auto* entry = static_cast<TextEntry*>(self);
    if (!entry || !record)
        return false;
    const char* const text = entry->text.load(std::memory_order_acquire);
    if (!text)
        return false;
    std::memcpy(static_cast<uint8_t*>(record) + 0x18u, &text, sizeof(text));
    return true;
}

bool VISE_CALL text_entry_other(void*, int, void*) noexcept
{
    return false;
}

const void* const g_text_entry_vtable[6] = {
    reinterpret_cast<const void*>(&text_entry_other),
    reinterpret_cast<const void*>(&text_entry_get),
    reinterpret_cast<const void*>(&text_entry_other),
    reinterpret_cast<const void*>(&text_entry_other),
    reinterpret_cast<const void*>(&text_entry_other),
    reinterpret_cast<const void*>(&text_entry_other),
};

struct TextExistsCall {
    bool (*fn)(uint32_t) = nullptr;
    uint32_t hash = 0u;
    bool exists = false;
};

void text_exists_thunk(void* user)
{
    auto& call = *static_cast<TextExistsCall*>(user);
    call.exists = call.fn(call.hash);
}

enum class AcquireResult { ok, full, fault };
enum class SetResult { ok, refused, full, fault, unavailable };

class TextHook {
public:
    static TextHook& instance() noexcept
    {
        static TextHook hook;
        return hook;
    }

    uint32_t add(std::string_view text) noexcept
    {
        if (text.empty() || text.size() > text_max)
            return 0u;
        for (const char c : text) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 0x20u || byte == 0x7Fu)
                return 0u;
        }
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            for (std::size_t i = 0; i < text_hook_max_entries; ++i) {
                const uint32_t hash = hashes_[i].load(std::memory_order_acquire);
                if (hash != 0u && slots_[i].text == text)
                    return hash;
            }
            for (std::size_t i = 0; i < text_hook_max_entries; ++i) {
                if (hashes_[i].load(std::memory_order_acquire) != 0u)
                    continue;
                slots_[i].text.assign(text.begin(), text.end());
                slots_[i].entry.vtable = g_text_entry_vtable;
                slots_[i].entry.text.store(slots_[i].text.c_str(), std::memory_order_release);
                const uint32_t hash = text_hash_first + static_cast<uint32_t>(i);
                hashes_[i].store(hash, std::memory_order_release);
                return hash;
            }
        } catch (...) {
        }
        return 0u;
    }

    // A label's slot is written once and keeps its words for the session: a
    // title thread may still read an entry it looked up, so a slot with no
    // reference left stops being served but is never given other words. A
    // slot whose hash the title has a text under when the slot is first used
    // is skipped for the session, so a label does not hide that text.
    // text must be non-empty and at most text_max bytes, without control
    // characters.
    AcquireResult acquire(
        std::string_view text,
        bool (*title_has)(uint32_t),
        uint32_t& hash_out) noexcept
    {
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            for (std::size_t i = 0; i < label_max_entries; ++i) {
                LabelSlot& slot = labels_[i];
                if (slot.length != text.size() ||
                    std::memcmp(slot.text.data(), text.data(), text.size()) != 0)
                    continue;
                ++slot.refs;
                hash_out = label_hash_first + static_cast<uint32_t>(i);
                label_hashes_[i].store(hash_out, std::memory_order_release);
                return AcquireResult::ok;
            }
            for (std::size_t i = 0; i < label_max_entries; ++i) {
                LabelSlot& slot = labels_[i];
                if (slot.length != 0u || slot.title_owned)
                    continue;
                const uint32_t hash = label_hash_first + static_cast<uint32_t>(i);
                TextExistsCall call{title_has, hash};
                if (invoke_guarded(text_exists_thunk, &call).faulted)
                    return AcquireResult::fault;
                if (call.exists) {
                    slot.title_owned = true;
                    continue;
                }
                std::memcpy(slot.text.data(), text.data(), text.size());
                slot.text[text.size()] = '\0';
                slot.length = text.size();
                slot.refs = 1u;
                slot.entry.vtable = g_text_entry_vtable;
                slot.entry.text.store(slot.text.data(), std::memory_order_release);
                label_hashes_[i].store(hash, std::memory_order_release);
                hash_out = hash;
                return AcquireResult::ok;
            }
        } catch (...) {
        }
        return AcquireResult::full;
    }

    // A set text is served under the caller's hash. The first set of a hash
    // claims a slot for the session, which needs the title's check and so
    // may_claim; a later set swaps in the slot's other buffer, so a title
    // thread still reading the words before keeps them until the set after.
    // A hash the title or VISE already serves is refused, unless over_title:
    // then the words are served in place of the title's own until clear().
    SetResult set(
        uint32_t hash,
        std::string_view text,
        bool (*title_has)(uint32_t),
        bool may_claim,
        bool over_title = false) noexcept
    {
        if (hash == 0u || reserved(hash))
            return SetResult::refused;
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            std::size_t index = set_text_index(hash);
            for (std::size_t probes = 0; probes < set_text_table; ++probes) {
                const uint32_t held = set_hashes_[index].load(std::memory_order_acquire);
                if (held == hash) {
                    SetSlot& slot = set_slots_[index];
                    const std::size_t next = slot.active ^ 1u;
                    write_text(slot.buffers[next], text);
                    slot.active = next;
                    slot.entry.text.store(slot.buffers[next].data(), std::memory_order_release);
                    slot.served.store(true, std::memory_order_release);
                    return SetResult::ok;
                }
                if (held == 0u)
                    break;
                index = (index + 1u) & (set_text_table - 1u);
            }
            if (!may_claim)
                return SetResult::unavailable;
            if (set_used_.load(std::memory_order_acquire) >= set_text_max)
                return SetResult::full;
            if (set_hashes_[index].load(std::memory_order_acquire) != 0u)
                return SetResult::full;
            if (!over_title) {
                TextExistsCall call{title_has, hash};
                if (invoke_guarded(text_exists_thunk, &call).faulted)
                    return SetResult::fault;
                if (call.exists)
                    return SetResult::refused;
            }
            SetSlot& slot = set_slots_[index];
            slot.active = 0u;
            write_text(slot.buffers[0], text);
            slot.entry.vtable = g_text_entry_vtable;
            slot.entry.text.store(slot.buffers[0].data(), std::memory_order_release);
            slot.served.store(true, std::memory_order_release);
            set_hashes_[index].store(hash, std::memory_order_release);
            set_used_.fetch_add(1u, std::memory_order_acq_rel);
            return SetResult::ok;
        } catch (...) {
        }
        return SetResult::full;
    }

    // Stops serving a set text. Its slot and words stay for the session.
    bool clear(uint32_t hash) noexcept
    {
        if (hash == 0u)
            return false;
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            SetSlot* const slot = find_set(hash);
            if (!slot || !slot->served.load(std::memory_order_acquire))
                return false;
            slot->served.store(false, std::memory_order_release);
            return true;
        } catch (...) {
        }
        return false;
    }

    bool add_ref(uint32_t hash) noexcept
    {
        if (hash < label_hash_first || hash >= label_hash_first + label_max_entries)
            return false;
        const std::size_t index = hash - label_hash_first;
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            if (label_hashes_[index].load(std::memory_order_acquire) != hash)
                return false;
            ++labels_[index].refs;
            return true;
        } catch (...) {
        }
        return false;
    }

    bool release(uint32_t hash) noexcept
    {
        if (hash < label_hash_first || hash >= label_hash_first + label_max_entries)
            return false;
        const std::size_t index = hash - label_hash_first;
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            if (label_hashes_[index].load(std::memory_order_acquire) != hash)
                return false;
            if (--labels_[index].refs == 0u)
                label_hashes_[index].store(0u, std::memory_order_release);
            return true;
        } catch (...) {
        }
        return false;
    }

    void* lookup(uint32_t hash) noexcept
    {
        if (hash == text_fixed_settings_hash) {
            for (std::size_t i = 0; i < fixed_max; ++i) {
                if (fixed_hashes_[i].load(std::memory_order_acquire) == hash)
                    return &fixed_slots_[i].entry;
            }
        }
        if (hash >= label_hash_first && hash < label_hash_first + label_max_entries) {
            const std::size_t index = hash - label_hash_first;
            if (label_hashes_[index].load(std::memory_order_acquire) != hash)
                return nullptr;
            return &labels_[index].entry;
        }
        if (hash >= text_hash_first && hash < text_hash_first + text_hook_max_entries) {
            const std::size_t index = hash - text_hash_first;
            if (hashes_[index].load(std::memory_order_acquire) != hash)
                return nullptr;
            return &slots_[index].entry;
        }
        if (hash == 0u || set_used_.load(std::memory_order_acquire) == 0u)
            return nullptr;
        SetSlot* const slot = find_set(hash);
        if (!slot || !slot->served.load(std::memory_order_acquire))
            return nullptr;
        return &slot->entry;
    }

    bool add_fixed(uint32_t hash, std::string_view text) noexcept
    {
        // Only the one fixed hash the bridge owns is served; title hashes are
        // never intercepted.
        if (hash != text_fixed_settings_hash || text.empty() || text.size() > text_max)
            return false;
        for (const char c : text) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 0x20u || byte == 0x7Fu)
                return false;
        }
        try {
            std::lock_guard<std::mutex> guard(mutex_);
            for (std::size_t i = 0; i < fixed_max; ++i) {
                if (fixed_hashes_[i].load(std::memory_order_acquire) == hash) {
                    // Double-buffer fixed text updates so a concurrent reader never sees
                    // a partially overwritten string while the section is drawn.
                    const std::size_t next = fixed_slots_[i].active ^ 1u;
                    auto& buf = fixed_slots_[i].buffers[next];
                    std::memcpy(buf.data(), text.data(), text.size());
                    buf[text.size()] = '\0';
                    fixed_slots_[i].active = next;
                    fixed_slots_[i].entry.text.store(buf.data(), std::memory_order_release);
                    return true;
                }
            }
            for (std::size_t i = 0; i < fixed_max; ++i) {
                if (fixed_hashes_[i].load(std::memory_order_acquire) != 0u)
                    continue;
                fixed_slots_[i].active = 0u;
                auto& buf = fixed_slots_[i].buffers[0];
                std::memcpy(buf.data(), text.data(), text.size());
                buf[text.size()] = '\0';
                fixed_slots_[i].entry.vtable = g_text_entry_vtable;
                fixed_slots_[i].entry.text.store(buf.data(), std::memory_order_release);
                fixed_hashes_[i].store(hash, std::memory_order_release);
                return true;
            }
        } catch (...) {
        }
        return false;
    }

    bool is_ours(uint32_t hash) noexcept
    {
        return lookup(hash) != nullptr;
    }

    void reset(bool keep_labels = false) noexcept
    {
        std::lock_guard<std::mutex> guard(mutex_);
        for (std::size_t i = 0; i < text_hook_max_entries; ++i) {
            hashes_[i].store(0u, std::memory_order_release);
            slots_[i].entry.text.store(nullptr, std::memory_order_release);
            slots_[i].entry.vtable = nullptr;
            slots_[i].text.clear();
        }
        for (std::size_t i = 0; i < fixed_max; ++i) {
            fixed_hashes_[i].store(0u, std::memory_order_release);
            fixed_slots_[i].entry.text.store(nullptr, std::memory_order_release);
            fixed_slots_[i].entry.vtable = nullptr;
            fixed_slots_[i].active = 0u;
            fixed_slots_[i].buffers[0].fill('\0');
            fixed_slots_[i].buffers[1].fill('\0');
        }
        for (std::size_t i = 0; i < set_text_table; ++i) {
            auto& slot = set_slots_[i];
            slot.served.store(false, std::memory_order_release);
            if (!keep_labels) {
                set_hashes_[i].store(0u, std::memory_order_release);
                slot.entry.text.store(nullptr, std::memory_order_release);
                slot.entry.vtable = nullptr;
                slot.active = 0u;
                slot.buffers[0].fill('\0');
                slot.buffers[1].fill('\0');
            }
        }
        if (!keep_labels)
            set_used_.store(0u, std::memory_order_release);
        for (std::size_t i = 0; i < label_max_entries; ++i) {
            label_hashes_[i].store(0u, std::memory_order_release);
            auto& slot = labels_[i];
            slot.refs = 0u;
            if (!keep_labels) {
                slot.entry.text.store(nullptr, std::memory_order_release);
                slot.entry.vtable = nullptr;
                slot.text.fill('\0');
                slot.length = 0u;
                slot.title_owned = false;
            }
        }
    }

private:
    static constexpr std::size_t fixed_max = 2u;
    struct Slot {
        std::string text;
        TextEntry entry{};
    };
    struct FixedSlot {
        std::array<std::array<char, text_max + 1u>, 2> buffers{};
        std::size_t active = 0u;
        TextEntry entry{};
    };
    struct LabelSlot {
        std::array<char, text_max + 1u> text{};
        std::size_t length = 0u;
        uint32_t refs = 0u;
        bool title_owned = false;
        TextEntry entry{};
    };
    std::array<std::atomic<uint32_t>, text_hook_max_entries> hashes_{};
    std::array<Slot, text_hook_max_entries> slots_{};
    std::array<std::atomic<uint32_t>, fixed_max> fixed_hashes_{};
    std::array<FixedSlot, fixed_max> fixed_slots_{};
    struct SetSlot {
        std::array<std::array<char, text_max + 1u>, 2> buffers{};
        std::size_t active = 0u;
        std::atomic<bool> served{false};
        TextEntry entry{};
    };

    static bool reserved(uint32_t hash) noexcept
    {
        return hash == text_fixed_settings_hash ||
               (hash >= text_hash_first && hash < text_hash_first + text_hook_max_entries) ||
               (hash >= label_hash_first && hash < label_hash_first + label_max_entries);
    }

    static std::size_t set_text_index(uint32_t hash) noexcept
    {
        return static_cast<std::size_t>((hash * 0x9E3779B1u) >> 22u) & (set_text_table - 1u);
    }

    static void write_text(std::array<char, text_max + 1u>& buffer, std::string_view text) noexcept
    {
        std::memcpy(buffer.data(), text.data(), text.size());
        buffer[text.size()] = '\0';
    }

    SetSlot* find_set(uint32_t hash) noexcept
    {
        std::size_t index = set_text_index(hash);
        for (std::size_t probes = 0; probes < set_text_table; ++probes) {
            const uint32_t held = set_hashes_[index].load(std::memory_order_acquire);
            if (held == hash)
                return &set_slots_[index];
            if (held == 0u)
                return nullptr;
            index = (index + 1u) & (set_text_table - 1u);
        }
        return nullptr;
    }

    std::array<std::atomic<uint32_t>, label_max_entries> label_hashes_{};
    std::array<LabelSlot, label_max_entries> labels_{};
    std::array<std::atomic<uint32_t>, set_text_table> set_hashes_{};
    std::array<SetSlot, set_text_table> set_slots_{};
    std::atomic<std::size_t> set_used_{0u};
    std::mutex mutex_;
};
std::atomic<void*> g_text_original{nullptr};
using TextLookupFn = void* (*)(void*, uint32_t, uint8_t, void*);
std::atomic<GameUiTextRedirect> g_text_redirect{nullptr};
extern "C" void* VISE_CALL game_ui_text_lookup(
    void* table,
    uint32_t hash,
    uint8_t exact,
    void* table_found) noexcept
{
    void* entry = nullptr;
    if (const GameUiTextRedirect redirect = g_text_redirect.load(std::memory_order_acquire)) {
        if (const uint32_t other = redirect(hash))
            entry = TextHook::instance().lookup(other);
    }
    if (!entry)
        entry = TextHook::instance().lookup(hash);
    if (entry) {
        struct TextTableWrite {
            void* table = nullptr;
            void* table_found = nullptr;
        } write{table, table_found};
        const bool faulted = invoke_guarded(
                                 [](void* user) {
                                     auto& pending = *static_cast<TextTableWrite*>(user);
                                     if (pending.table)
                                         *static_cast<uint64_t*>(pending.table) = text_any_table;
                                     if (pending.table_found)
                                         *static_cast<uint64_t*>(pending.table_found) = text_any_table;
                                 },
                                 &write)
                                 .faulted;
        if (!faulted)
            return entry;
    }
    const auto original = reinterpret_cast<TextLookupFn>(
        g_text_original.load(std::memory_order_acquire));
    return original ? original(table, hash, exact, table_found) : nullptr;
}
} // namespace vf::native::text
