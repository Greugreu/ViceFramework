// SPDX-License-Identifier: MPL-2.0
#include "viceframework.hpp"
#include <iostream>

namespace {
int help(int status) {
    std::cout << "ViceFramework " << vf::version
              << "\n"
                 "  ViceFramework check <packs-folder> [plugins-folder]\n"
                 "  ViceFramework inspect <pack-folder> [plugins-folder]\n"
                 "  ViceFramework id <creator.collection> <item>\n"
                 "  ViceFramework modmee <plugins-folder>\n"
                 "  ViceFramework pack <pack-folder> <new-archive.zip>\n"
                 "Only pack creates a file. A file check cannot prove the garment fits in game.\n";
    return status;
}
} // namespace
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        using namespace vf;
        if (argc < 2) return help(0);
        const auto cmd = utf8(fs::path(argv[1]));
        if (cmd == "--help" || cmd == "-h") return help(0);
        if (cmd == "id" && argc == 4) {
            auto p = utf8(fs::path(argv[2])), s = utf8(fs::path(argv[3]));
            need(safeNamespace(p) && safeName(s), "invalid pack or item name");
            std::cout << code(identity(p, s)) << "\n";
            return 0;
        }
        if (cmd == "pack" && argc == 4) {
            const auto count = writeArchive(argv[2], argv[3]);
            std::cout << count << " file(s) packed. External kit and Modmee dependencies stay external.\n";
            return 0;
        }
        if (cmd == "modmee" && argc == 3) {
            auto r = listModmee(fs::absolute(argv[2]).lexically_normal());
            need(!r.empty(), "no Modmee entries found");
            for (auto& line : r)
                std::cout << line << "\n";
            return 0;
        }
        if ((cmd != "check" && cmd != "inspect") || (argc != 3 && argc != 4)) return help(2);
        fs::path dir = fs::absolute(argv[2]).lexically_normal();
        auto lib = cmd == "check" ? scan(dir) : resolve({readPack(dir)});
        int issues = int(lib.errors.size());
        for (const auto& e : lib.errors)
            std::cerr << "ERROR " << e << "\n";
        for (const auto& pack : lib.packs) {
            std::cout << pack.id << " by " << pack.author << "\n";
            for (const auto& x : pack.items) {
                std::cout << "  " << describe(x) << "\n";
                if (x.source == Source::model) {
                    if (x.donor) std::cout << "    Material from kit " << code(x.donor) << "\n";
                    for (auto& [key, model] : x.fits)
                        std::cout << "    " << (key ? code(key) : "all") << " -> " << model << " (3 files)\n";
                } else if (x.source == Source::provider) {
                    std::cout << "    Requires VISE and " << x.provider << ".asi to publish kit "
                              << code(x.sku) << " in game. Provider consent unchecked offline.\n";
                } else if (x.source == Source::modmee) {
                    if (argc < 4)
                        std::cout << "    External dependency unchecked. Pass the plugins folder to verify "
                                  << x.entry << ".\n";
                    else
                        try {
                            auto plugins = fs::absolute(argv[3]).lexically_normal();
                            checkModmeeSettings(plugins);
                            auto ref = readModmee(plugins, x);
                            std::cout << "    " << ref.kit << " " << code(ref.key)
                                      << ", must be resident in game\n";
                        } catch (const Error& e) {
                            std::cerr << "ERROR " << x.key() << ": " << e.what() << "\n";
                            ++issues;
                        }
                } else
                    std::cout << "    Needs kit " << code(x.donor) << " in game\n";
            }
        }
        std::cout << lib.packs.size() << " pack(s), " << lib.count() << " product(s), " << issues
                  << " error(s). Files only.\n";
        return issues || !lib.count() ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR " << e.what() << "\n";
        return 1;
    }
}
