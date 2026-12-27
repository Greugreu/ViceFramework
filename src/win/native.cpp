// SPDX-License-Identifier: MPL-2.0
#include "session.hpp"
#include "live/runtime.hpp"
#include "ownership.hpp"
#include "native_api.hpp"
#include "preload_policy.hpp"
#include <vise/inline_hook.hpp>
#include <native_text.hpp>
#include <atomic>
#include <fstream>
#include <mutex>

// Standalone VODKA adapter. All addresses below belong to the single supported
// 1.0.2.1 profile in VISE v1.0.0. No pattern searching or fallback to another
// version. Process lifetime only. No plugin loader, worker thread or DllMain.
namespace vf::native {
namespace {
namespace core = vise::core;
constexpr U scriptTick = 0x03de2550u, textLookup = 0x037580d0u, textExists = 0x01cd5270u;
constexpr U sourceList = 0x03e9b220u;
constexpr std::array<B, 19> tickEntry = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
                                         0x55, 0x53, 0x48, 0x81, 0xec, 0xd8, 0x04, 0,    0};
constexpr std::array<B, 16> textEntry = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                         0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x78};
constexpr std::array<B, 10> existsPrefix = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8d, 0x3d};
constexpr std::array<B, 6> existsSuffix = {0x89, 0xce, 0x48, 0x89, 0xf9, 0xe8};
template <size_t N> bool matches(P addr, const std::array<B, N>& expected) noexcept {
    std::array<B, N> actual{};
    return load(addr, actual) && actual == expected;
}
struct App;
std::atomic<App*> instance{nullptr};
std::atomic<bool> started{false}, active{false};
std::atomic<void*> originalTick{nullptr};
thread_local bool onScript = false;
bool ready() noexcept {
    return onScript && active.load(std::memory_order_acquire);
}
void VISE_CALL script(void* thread);
bool ui(vise_gameui_api_v1& table) noexcept;
void serviceLog(bool warn, const char* line) noexcept;

struct App {
    live::Host wardrobe;
    Owner owner;
    std::mutex logLock;
    fs::path directory;
    fs::path logFile;
    vise_host_api_v1 api{};
    Bridge bridge{};
    core::NativeRegistry services;
    core::InlineHook tickHook, textHook;
    RestorePolicy restore;
    std::unique_ptr<Session> session;
    bool paused{};
    std::atomic<ULONGLONG> due{0};
    std::atomic_flag busy{};
    explicit App(P base, fs::path location)
        : directory(std::move(location)), logFile(directory / "ViceFramework.log") {
        bridge.base = base;
        bridge.api = &api;
        api.ctx = this;
        api.log = [](void* context, vise_log_level_t, vise_str_view_t msg) {
            if (msg.data) static_cast<App*>(context)->log({msg.data, msg.len});
        };
        api.invoke_native = [](void* context, Q key, vise_native_ctx_v1* in) {
            if (!ready()) return VISE_ERR_UNAVAILABLE;
            auto& app = *static_cast<App*>(context);
            return route(app.services, app, key, in);
        };
    }
    void log(std::string_view message) noexcept {
        try {
            std::lock_guard guard(logLock);
            if (fs::exists(logFile) && !plainFile(logFile)) return;
            std::ofstream out(logFile, std::ios::app);
            out << GetTickCount64() << " " << message << "\n";
        } catch (...) {
        }
    }
    bool layer(U key, U& out) const noexcept {
        Book book{};
        Kit data{};
        if (!book.refresh(bridge.base) || !book.read(key, data) || !book.same(bridge.base)) return false;
        out = data.rec.layer;
        return true;
    }
    // register_native_store verifies this exact supplier query on startup.
    bool listed(U item, U supplier, U node, U& result) const noexcept {
        using Query = B (*)(U, U, U, U, U);
        __try {
            result = reinterpret_cast<Query>(bridge.base + sourceList)(item, 0, supplier, node, 0);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool prepare() {
        const auto root = directory.parent_path();
        const auto plugins = root / "plugins";
        bridge.msg("standalone %s preview", version);
        if (GetModuleHandleW(L"vise_core.dll") || GetModuleHandleW(L"ViceFramework.asi") ||
            (fs::exists(root / "vise_core.dll") && fs::exists(root / "xinput1_4.dll"))) {
            bridge.msg("VISE detected, standalone idle. Use plugins/ViceFramework.asi.");
            return false;
        }
        if (!owner.claim()) {
            bridge.msg("another adapter owns the catalog or the marker is unavailable");
            return false;
        }
        auto library = readPacks(bridge, plugins, RestorePolicy::unsupported);
        if (library.count()) restore.select(library, Preload::read(root / "vise_item_preload.txt"));
        if (!library.count()) {
            for (const auto& e : library.errors)
                bridge.msg("skipped: %s", e.c_str());
            bridge.msg("no eligible products, checking the stock wardrobe");
        }
        P base = bridge.base;
        if (!supported(base) || !compatible(base, &bridge) || !matches(base + scriptTick, tickEntry) ||
            (library.count() &&
             (!matches(base + textLookup, textEntry) || !matches(base + textExists, existsPrefix) ||
              !matches(base + textExists + 14, existsSuffix)))) {
            bridge.msg("unsupported image or modified service. Expected game 1.0.2.1.");
            return false;
        }
        if (library.count())
            session = std::make_unique<Session>(bridge, plugins, std::move(library), Dependencies{}, &ui);
        return true;
    }
    void connect() {
        const auto base = bridge.base;
        std::string err;
        if (session) {
            need(core::register_native_store(services, base, imageSize, ready, serviceLog) == VISE_OK,
                 "retail service unavailable");
            need(core::register_native_items(services, base, imageSize, ready, serviceLog) == VISE_OK,
                 "item service unavailable");
            for (Q key : {kitLoaded, preload, itemAdd, priceSet, priceClear, setLike})
                need(services.contains(key), "required item operation unavailable");
            if (!textHook.install(reinterpret_cast<void*>(base + textLookup),
                                  reinterpret_cast<void*>(&text::game_ui_text_lookup), textEntry,
                                  textEntry.size(), &err, &text::g_text_original))
                throw Error("cannot reserve text lookup: " + err);
        }
        if (!tickHook.install(reinterpret_cast<void*>(base + scriptTick), reinterpret_cast<void*>(&script),
                              tickEntry, tickEntry.size(), &err, &originalTick))
            throw Error("cannot reserve script tick: " + err);
        active.store(true, std::memory_order_release);
        bridge.msg("standalone ready, waiting for the game catalog");
    }
    void stopStartup() noexcept {
        active.store(false, std::memory_order_release);
        tickHook.uninstall_keep_trampoline();
        textHook.uninstall_keep_trampoline();
        core::shutdown_native_items();
        core::shutdown_native_store();
        owner.release();
    }
    void dispatch(void* thread) noexcept {
        auto now = GetTickCount64();
        if (now < due.load(std::memory_order_relaxed) || busy.test_and_set(std::memory_order_acquire)) return;
        if (now >= due.load(std::memory_order_relaxed) && frameReady(reinterpret_cast<P>(thread))) {
            due.store(now + 40, std::memory_order_relaxed);
            onScript = true;
            try {
                if (!wardrobe.tried) wardrobe.start(bridge, directory.parent_path() / "plugins");
                wardrobe.tick(bridge, now);
                if (session && !paused) {
                    session->tick(now);
                    core::keep_native_items();
                    core::keep_native_store();
                }
            } catch (...) {
                paused = true;
                bridge.msg("registration paused after unexpected error");
            }
            onScript = false;
        }
        busy.clear(std::memory_order_release);
    }
};
void VISE_CALL script(void* thread) {
    using Tick = void (*)(void*);
    auto call = reinterpret_cast<Tick>(originalTick.load(std::memory_order_acquire));
    if (thread && !onScript && active.load(std::memory_order_acquire)) {
        auto app = instance.load(std::memory_order_acquire);
        if (app) app->dispatch(thread);
    }
    if (call) call(thread);
}
bool ui(vise_gameui_api_v1& table) noexcept {
    if (!ready()) return false;
    table = {};
    table.size = sizeof table;
    table.version = VISE_GAMEUI_API_VERSION;
    table.available = 1;
    table.ctx = instance.load(std::memory_order_acquire);
    table.text_key = [](void* context, const char* words, U* key) {
        if (!ready() || !context || !words || !*words || !key) return VISE_ERR_INVALID_ARG;
        std::string_view label(words);
        if (label.size() > text::text_max) return VISE_ERR_INVALID_ARG;
        auto present = reinterpret_cast<bool (*)(U)>(static_cast<App*>(context)->bridge.base + textExists);
        auto result = text::TextHook::instance().acquire(label, present, *key);
        return result == text::AcquireResult::ok ? VISE_OK : VISE_ERR_UNAVAILABLE;
    };
    table.text_key_release = [](void*, U key) {
        return text::TextHook::instance().release(key) ? VISE_OK : VISE_ERR_NOT_FOUND;
    };
    return table.ctx != nullptr;
}
void serviceLog(bool warn, const char* line) noexcept {
    if (auto app = instance.load(std::memory_order_acquire); app && line)
        app->bridge.msg("%s%s", warn ? "warning: " : "", line);
}
fs::path modDirectory() {
    HMODULE self = nullptr;
    auto here = reinterpret_cast<LPCWSTR>(&started);
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            here, &self))
        return {};
    std::wstring path(32768, L'\0');
    DWORD n = GetModuleFileNameW(self, path.data(), DWORD(path.size()));
    if (!n || n >= path.size()) return {};
    path.resize(n);
    auto dir = fs::path(path).parent_path();
    if (_wcsicmp(dir.filename().c_str(), L"mods") || !plainDir(dir)) return {};
    return dir;
}
} // namespace
std::wstring preloadPath() {
    auto app = instance.load(std::memory_order_acquire);
    return app ? (app->directory.parent_path() / "vise_item_preload.txt").wstring() : std::wstring{};
}
bool mayRestore(U sku, U base) noexcept {
    auto app = instance.load(std::memory_order_acquire);
    return app && app->restore.allowed(sku, base);
}
extern "C" __declspec(dllexport) int bbc_mod_init(uintptr_t base, uint32_t) noexcept {
    if (started.exchange(true)) return 0;
    std::unique_ptr<App> local;
    try {
        auto dir = modDirectory();
        if (dir.empty()) return 0;
        local = std::make_unique<App>(base, std::move(dir));
        if (!local->prepare()) return 0;
        // The native loader has no mid-session unload protocol. Retain the
        // callbacks and all objects they reference until the process exits.
        HMODULE self = nullptr;
        need(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&started), &self) != 0,
             "cannot retain module for session");
        auto app = local.release();
        instance.store(app, std::memory_order_release);
        live::resident.store(&app->wardrobe, std::memory_order_release);
        app->connect();
    } catch (const std::exception& e) {
        if (auto app = instance.load(std::memory_order_acquire)) {
            app->stopStartup();
            app->bridge.msg("standalone disabled: %s", e.what());
        } else if (local)
            local->bridge.msg("standalone skipped: %s", e.what());
    } catch (...) {
        if (auto app = instance.load(std::memory_order_acquire)) app->stopStartup();
    }
    return 0;
}
} // namespace vf::native
