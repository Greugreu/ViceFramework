// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "viceframework.hpp"
#include <sstream>
#include <charconv>
namespace vf::win {
// VISE owns this file. We never write to it directly. VISE rewrites the
// whole list on add, so decline updates if it could discard unknown rows.
struct Preload {
    std::map<Id, Id> mapped;
    std::set<Id> forced;
    static Id number(std::string_view s) {
        Id n = 0;
        auto r = std::from_chars(s.data(), s.data() + s.size(), n, 16);
        need(n && r.ec == std::errc{} && r.ptr == s.data() + s.size(), "unsupported VISE preload ID");
        return n;
    }
    static Preload read(const fs::path& file) {
        Preload out;
        std::error_code ec;
        auto info = fs::symlink_status(file, ec);
        if (ec == std::errc::no_such_file_or_directory || (!ec && info.type() == fs::file_type::not_found))
            return out;
        need(!ec && plainFile(file), "cannot verify VISE preload file");
        if (fs::file_size(file) == 0) return out;
        std::istringstream input(readText(file, 16384));
        std::string line;
        while (std::getline(input, line)) {
            if (line.ends_with('\r')) line.pop_back();
            if (line.find_first_not_of(" \t") == line.npos) continue;
            need(line.find_first_of("\r\v\f") == line.npos, "unexpected preload separator");
            std::istringstream fields(line);
            std::string a, b, c;
            need((fields >> a >> b) && !(fields >> c), "unexpected preload line");
            if (a == "KIT") {
                need(line.starts_with("KIT " + b) && out.forced.insert(number(b)).second,
                     "unexpected KIT line");
            } else {
                need(out.mapped.emplace(number(a), number(b)).second, "duplicate VISE preload ID");
            }
        }
        need(out.mapped.size() <= 64 && out.forced.size() <= 64, "VISE preload limit exceeded");
        return out;
    }
    bool check(const Item& x, bool ownKit = false) const {
        need(!forced.count(x.sku) || (ownKit && x.source == Source::provider && mapped.count(x.sku)),
             "another mod forces this kit on load");
        if (auto it = mapped.find(x.sku); it != mapped.end()) {
            need(it->second == x.base, "VISE already maps this ID to another template");
            return true;
        }
        need(mapped.size() < 64, "VISE preload capacity is full");
        need(!ownKit || forced.size() < 64, "VISE KIT capacity is full");
        return false;
    }
    bool operator==(const Preload&) const = default;
};
} // namespace vf::win
