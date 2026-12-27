// SPDX-License-Identifier: MPL-2.0
#include "session.hpp"
#include "ownership.hpp"
#include "plugin_paths.hpp"
#include "packages.hpp"
#include "live/runtime.hpp"
namespace {
using namespace vf;
using namespace vf::win;
Bridge bridge{};
Owner owner;

fs::path pluginsDir() {
    HMODULE module = nullptr;
    need(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&bridge), &module) != 0,
         "cannot locate the plugin");
    std::wstring path(32768, L'\0');
    DWORD n = GetModuleFileNameW(module, path.data(), DWORD(path.size()));
    need(n && n < path.size(), "invalid plugin path");
    path.resize(n);
    return dataPlugins(fs::path(path).parent_path());
}
// VISE's shutdown callback owns the session lifetime. No game calls in DllMain.
Session* active = nullptr;
bool stopped = false;
ULONGLONG nextTry = 0;
void VISE_CALL onTick(void*, double) {
    const auto now = GetTickCount64();
    if (now < nextTry) return;
    nextTry = now + 40;
    try {
        if (!bridge.ready()) {
            nextTry = now + 500;
            return;
        }
        if (!live::host.tried) live::host.start(bridge, pluginsDir());
        live::host.tick(bridge, now);
        if (stopped) return;
        if (!active) {
            const auto dir = pluginsDir();
            const auto deps = loadedCompanions(dir);
            active = new Session(bridge, dir, readVisePacks(bridge, dir, deps), deps);
        }
        active->tick(now);
    } catch (const std::exception& e) {
        bridge.msg("disabled: %s", e.what());
        stopped = true;
    } catch (...) {
        bridge.msg("disabled after unexpected error");
        stopped = true;
    }
}
} // namespace
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api, vise_plugin_info_v1* info) {
    if (!info || !service(api) || !api->invoke_native) return VISE_ERR_ABI_MISMATCH;
    if (bridge.api || !owner.claim()) return VISE_ERR_ALREADY_REGISTERED;
    *info = {sizeof *info,          VISE_ABI_MAJOR, VISE_ABI_MINOR,
             view("ViceFramework"), view(version),  view("ViceFramework")};
    bridge.api = api;
    auto r = api->register_tick(api->ctx, onTick, nullptr, &bridge.tick);
    if (r != VISE_OK) {
        owner.release();
        bridge = {};
        return r;
    }
    bridge.msg("%s preview, waiting for build 1.0.2.1 and VISE services", version);
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api) {
    if (!api || api != bridge.api) return;
    if (vise_handle_valid(bridge.tick)) api->unregister_tick(api->ctx, bridge.tick);
    live::host.stop(bridge);
    delete active;
    active = nullptr;
    bridge = {};
    stopped = false;
    nextTry = 0;
    owner.release();
}
