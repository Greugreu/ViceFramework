// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "vise_host.hpp"
#include <vise/mod_package.hpp>
namespace vf::win {
// VISE 1.0 owns package activation, manifest validation, caps and ordering.
// Keep all writable state beside the runner and resolve both sets of packs
// together so installing the same pack twice cannot produce two sales.
inline Library readVisePacks(const Bridge& host, const fs::path& plugins, Dependencies deps = {}) {
    namespace mods = vise::mod_package;
    std::vector<fs::path> roots;
    const auto shared = plugins / "ViceFramework" / "packs";
    if (plainDir(shared)) roots.push_back(shared);
    const auto packages = plugins.parent_path() / "packages";
    if (plainDir(packages)) {
        const auto scan = mods::scan_packages(packages);
        if (!scan.root_error.empty()) host.msg("package scan skipped: %s", scan.root_error.c_str());
        for (const auto& entry : scan.active) {
            const auto directory = mods::package_subdir_if_valid(entry, "ViceFramework");
            if (directory.empty() || !plainDir(directory / "packs")) continue;
            roots.push_back(directory / "packs");
            host.msg("reading clothing in VISE package %s", entry.id.c_str());
        }
    }
    if (roots.empty()) {
        host.msg("No ordinary ViceFramework/packs folder. Nothing loaded.");
        return {};
    }
    return scanRoots(roots, [&](const Item& x) -> std::string {
        if (x.source == Source::modmee && !deps.modmee) return "Modmee is not loaded";
        if (x.source == Source::provider) {
            U flags = 0;
            auto status = agreement(deps.provider, plugins, x, flags);
            // A loaded provider can still be preparing its live kits.
            // The registration tick must recheck consent and readiness.
            if (status.step == Step::fail) return status.why;
        }
        return {};
    });
}
} // namespace vf::win
