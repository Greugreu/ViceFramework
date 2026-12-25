// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "vise_host.hpp"
#include <cwchar>

namespace vf::win {
// VISE runs watched ASIs from a temporary subdirectory. Native package
// plugins live in a read-only tree. Neither owns the shared packs or save map.
inline fs::path dataPlugins(fs::path dir) {
    if (!_wcsicmp(dir.filename().c_str(), L".vise-hot")) return dir.parent_path();
    const auto packages = dir.parent_path().parent_path();
    if (!_wcsicmp(dir.filename().c_str(), L"plugins") &&
        !_wcsicmp(packages.filename().c_str(), L"packages"))
        return packages.parent_path() / "plugins";
    return dir;
}

// Only VISE's <stem>.<generation>.<current pid>.asi naming convention counts.
// Ignore stale files, backups and similarly named plugins.
inline bool watchedGeneration(std::wstring_view value, std::wstring_view pidSuffix) {
    if (!value.ends_with(pidSuffix)) return false;
    value.remove_suffix(pidSuffix.size());
    return !value.empty() && value.size() <= 20 && value.front() != L'0' &&
           value.find_first_not_of(L"0123456789") == value.npos;
}

inline Dependencies loadedCompanions(const fs::path& plugins) {
    Dependencies result{GetModuleHandleW(L"ShopStock.asi") != nullptr,
                        GetModuleHandleW(L"SarongMaxi.asi") != nullptr,
                        GetModuleHandleW(L"modmee.asi") != nullptr};
    const auto hot = plugins / ".vise-hot";
    if (!plainDir(hot)) return result;
    const auto suffix = L"." + std::to_wstring(GetCurrentProcessId());
    for (const auto& entry : fs::directory_iterator(hot)) {
        if (result.waitForStock && result.standaloneSwimwear && result.modmee) break;
        const auto& file = entry.path();
        if (_wcsicmp(file.extension().c_str(), L".asi")) continue;
        const auto name = file.stem().wstring();
        const auto dot = name.find(L'.');
        if (dot == name.npos || !watchedGeneration(std::wstring_view(name).substr(dot + 1), suffix))
            continue;
        const auto stem = name.substr(0, dot);
        bool* flag = nullptr;
        if (!_wcsicmp(stem.c_str(), L"ShopStock")) flag = &result.waitForStock;
        if (!_wcsicmp(stem.c_str(), L"SarongMaxi")) flag = &result.standaloneSwimwear;
        if (!_wcsicmp(stem.c_str(), L"modmee")) flag = &result.modmee;
        // Check the exact file already loaded in this process. Never load a candidate.
        if (flag && !*flag && GetModuleHandleW(file.c_str())) *flag = true;
    }
    return result;
}
} // namespace vf::win
