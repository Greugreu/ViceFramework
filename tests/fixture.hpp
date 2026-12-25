// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "viceframework.hpp"
#include <iostream>
#include <chrono>
#include <fstream>
#include <set>
#include <sstream>
namespace fixture {
using namespace vf;
inline unsigned checks = 0;
inline void check(bool result, const char* expr, int line) {
    ++checks;
    if (!result) throw std::runtime_error(std::string("failed line ") + std::to_string(line) + " " + expr);
}
#define CHECK(...) fixture::check(bool(__VA_ARGS__), #__VA_ARGS__, __LINE__)
template <class Fn> void rejects(Fn&& f, std::string_view expected) {
    try {
        f();
    } catch (const Error& e) {
        if (std::string_view(e.what()).find(expected) == expected.npos)
            throw std::runtime_error("expected '" + std::string(expected) + "', got '" + e.what() + "'");
        ++checks;
        return;
    }
    throw std::runtime_error("expected rejection: " + std::string(expected));
}
struct Workspace {
    fs::path path;
    Workspace() {
        auto base = fs::temp_directory_path();
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = base / ("vf-test-" + std::to_string(stamp));
        need(fs::create_directory(path), "cannot create private test directory");
    }
    Workspace(const Workspace&) = delete;
    ~Workspace() {
        std::error_code ec;
        if (!path.empty() && path.parent_path() == fs::temp_directory_path(ec) &&
            utf8(path.filename()).starts_with("vf-test-") && plainDir(path))
            fs::remove_all(path, ec);
    }
};
inline void write(const fs::path& path, const std::string& data) {
    fs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    file.close();
    need(!file.fail(), "fixture write failed");
}
inline std::string replace(std::string s, std::string_view needle, std::string_view replacement) {
    const auto at = s.find(needle);
    need(at != s.npos, "broken fixture search");
    return s.replace(at, needle.size(), replacement);
}
inline const std::string mesh = R"({"type":"model","fits":{"all":"dune"}})";
inline const std::string tinted = R"({"type":"model","material":"11111111","fits":{"all":"dune"}})";
inline const std::string material = R"({"type":"restyle","kit":"11111111"})";
inline const std::string external = R"({"type":"kit","kit":"33333333"})";
inline const std::string linked = R"({"type":"modmee","entry":"cape-cafef00d","appearance":"picture"})";
inline std::string product(const std::string& id, const std::string& source) {
    return R"({"id":")" + id +
           R"(","name":"Dune cape","finish":"Indigo","actor":"lucia","template":"22222222","price":539,)"
           R"("shop":{"supplier":"A0000001","rack":"CC000001","anchor":"22222222"},"source":)" +
           source + "}";
}
inline std::string pack(const std::string& contents, const std::string& name = "sample.dunes") {
    return R"({"version":1,"namespace":")" + name + R"(","author":"Example","items":[)" + contents + "]}";
}
// Deliberately fake. This is a header and filler for the fake streamer only.
// The test never passes a fixture to any title or writes into a game directory.
inline std::string resource(std::string stem = "vf_sample_dunes_dune", Id system = 128, Id at = 32) {
    std::string data(32 + system, '\0');
    data.replace(0, 4, "RSC8");
    data[4] = '\xb1';
    data[5] = 0x1f;
    data[12] = 0x11;
    auto put32 = [&](size_t pos, Id v) {
        for (int i = 0; i < 4; i++)
            data.at(pos + i) = char((v >> (i * 8)) & 255);
    };
    put32(8, system | 11u);
    put32(at, joaat(stem));
    return data;
}
inline fs::path assets(const fs::path& dir) {
    const auto base = dir / "models";
    for (auto suffix : {"", "+hi", "+lo"})
        write(base / (std::string("vf_sample_dunes_dune") + suffix + ".zdd"), resource());
    return base;
}
inline fs::path library(const fs::path& plugins, Actor actor = Actor::lucia) {
    const std::string lead = actorName(actor), digest(64, 'a');
    auto dir = plugins / "modmee_garments" / "library" / lead / "cape-cafef00d";
    write(dir / "entry.txt", "Modmee garment entry 1\r\nid cape-cafef00d\r\nlabel Cape\r\nlead " + lead +
                                 "\r\nkind vest\r\nplan_sha256 " + digest + "\r\nfit_sha256 " + digest +
                                 "\r\nkit sand33 " + digest + "\r\npicture_kit sand34 " + digest +
                                 "\r\ncreated 1\r\nend\r\n");
    for (std::string key : {"sand33", "sand34"}) {
        std::string name = "modmee_imp_" + key + (actor == Actor::lucia ? "_f" : "_m");
        auto kit = dir / ("additem-" + key);
        std::string base = name + "_full", fileList, index = "{";
        for (auto level : {"+hi", "", "+lo"}) {
            auto stem = base + level;
            write(kit / (stem + ".zdd"), resource(base));
            fileList += "file " + stem + ".zdd 160\n";
            if (index.size() > 1) index += ",";
            index += "\"" + stem + "\":{\"sha256\":\"" + digest +
                     "\",\"bytes\":160,"
                     "\"header\":\"52534338b11f00008b00000011000000\",\"joaat_at\":32}";
        }
        write(kit / "manifest.txt", index + "}");
        write(kit / "additem.txt", std::string(actor == Actor::lucia ? "item f\n" : "item m\n") +
                                       "label Cape\nkit " + code(joaat(name)) + " " + name +
                                       "\ndonor 33333333\nsex " +
                                       std::string(actor == Actor::lucia ? "2" : "1") + "\n" + fileList +
                                       "map 1234012340123401 " + base + " 2345023450234502\nend\n");
    }
    return dir;
}
struct FakeStream : Stream {
    enum class Problem {
        none,
        firstTaken,
        lateTaken,
        wrongKey,
        duplicateName,
        duplicateSlot,
        badToken,
        missing,
        wrongType,
        notResource,
        refused
    };
    Problem problem = Problem::none;
    Id binds = 0, adds = 0, lookups = 0;
    std::map<Id, Id> slots;
    Binding bind(const Asset& a) override {
        ++binds;
        const auto key = problem == Problem::duplicateName ? 22u : joaat(a.stem);
        return {problem == Problem::badToken ? 65535u : binds,
                (problem == Problem::wrongType && binds == 2) ? 3u : 4u, key, 0x100000000ull + key,
                problem != Problem::notResource};
    }
    std::optional<Id> lookup(const Binding& b) override {
        ++lookups;
        if (problem == Problem::firstTaken || (problem == Problem::lateTaken && lookups >= 4)) return 193u;
        if (problem == Problem::missing || !slots.count(b.token)) return std::nullopt;
        return problem == Problem::wrongKey ? 900u : slots.at(b.token);
    }
    Id add(const Binding& b) override {
        ++adds;
        if (problem == Problem::refused) return 0xffffffffu;
        return slots[b.token] = problem == Problem::duplicateSlot ? 2u : 22u + adds;
    }
};
} // namespace fixture
