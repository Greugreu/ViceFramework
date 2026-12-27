// SPDX-License-Identifier: MPL-2.0
#include "viceframework.hpp"
#include <yyjson.h>
#include <memory>
#include <cctype>
#include <sstream>

namespace vf {
void need(bool test, const std::string& why) {
    if (!test) throw Error(why);
}
std::string code(Id id) {
    char b[9]{};
    std::snprintf(b, sizeof b, "%08X", unsigned(id));
    return b;
}
Id parseId(std::string_view s) {
    need(s.size() == 8, "expected an eight-digit hex ID without 0x");
    Id id = 0;
    for (char c : s) {
        int n = c >= '0' && c <= '9'   ? c - '0'
                : c >= 'a' && c <= 'f' ? c - 'a' + 10
                : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                       : -1;
        need(n >= 0, "invalid digit in hex ID");
        id = (id << 4) | Id(n);
    }
    need(id && id != UINT32_MAX, "reserved ID");
    return id;
}
static bool lower(char c) {
    return c >= 'a' && c <= 'z';
}
static bool digit(char c) {
    return c >= '0' && c <= '9';
}
static bool reserved(std::string_view s) {
    return s == "con" || s == "prn" || s == "aux" || s == "nul" ||
           (s.size() == 4 && (s.substr(0, 3) == "lpt" || s.substr(0, 3) == "com") && digit(s[3]));
}
bool safeName(std::string_view s) {
    return !s.empty() && s.size() <= 24 && lower(s.front()) && !reserved(s) &&
           std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '_'; });
}
bool safeEntry(std::string_view s) {
    return s.size() >= 3 && s.size() <= 48 && s[0] != '-' && !reserved(s) &&
           std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '-'; });
}
bool safeNamespace(std::string_view s) {
    const auto dot = s.find('.');
    return dot != s.npos && safeName(s.substr(0, dot)) && safeName(s.substr(dot + 1));
}
std::string stemPrefix(const std::string& id) {
    need(safeNamespace(id), "expected creator.collection");
    auto s = "vf_" + id + "_";
    std::replace(s.begin(), s.end(), '.', '_');
    return s;
}
namespace {
using Value = yyjson_val;
std::string str(Value* v, const std::string& key, size_t cap = 80) {
    need(v && yyjson_is_str(v), key + " must be a string");
    std::string s(yyjson_get_str(v), yyjson_get_len(v));
    need(!s.empty() && s.size() <= cap && s.front() != ' ' && s.back() != ' ',
         key + " is empty, padded or too long");
    for (unsigned char c : s)
        need(c >= 32 && c != 127, key + " has control characters");
    return s;
}
std::string field(Value* v, const char* key, size_t cap = 80) {
    return str(yyjson_obj_get(v, key), key, cap);
}
Id keyOf(Value* v, const char* key) {
    try {
        return parseId(field(v, key, 8));
    } catch (const Error& e) {
        throw Error(std::string(key) + ": " + e.what());
    }
}
Id number(Value* v, const char* key, Id low, Id hi) {
    auto* a = yyjson_obj_get(v, key);
    need(a && yyjson_is_uint(a) && yyjson_get_uint(a) >= low && yyjson_get_uint(a) <= hi,
         std::string(key) + " must be an integer from " + std::to_string(low) + " to " + std::to_string(hi));
    return Id(yyjson_get_uint(a));
}
void members(Value* obj, std::initializer_list<std::string_view> names) {
    need(obj && yyjson_is_obj(obj), "expected an object");
    std::set<std::string> seen;
    auto it = yyjson_obj_iter_with(obj);
    while (auto* key = yyjson_obj_iter_next(&it)) {
        const auto s = str(key, "field name", 46);
        need(std::find(names.begin(), names.end(), s) != names.end(), "unknown field " + s);
        need(seen.insert(s).second, "duplicate field " + s);
    }
}
Item readItem(Value* v, Pack& pack) {
    members(v, {"id", "name", "finish", "actor", "template", "price", "shop", "source", "layer", "coverage"});
    Item x{};
    x.pack = pack.id;
    x.id = field(v, "id", 24);
    need(safeName(x.id), "id must start with a lowercase letter and use only a-z, 0-9 and _");
    x.sku = identity(pack.id, x.id);
    x.name = field(v, "name", 64);
    x.finish = field(v, "finish", 64);
    need(x.name != x.finish, "name and finish must differ");
    const auto actor = field(v, "actor");
    need(actor == "lucia" || actor == "jason", "actor must be lucia or jason");
    x.actor = actor == "lucia" ? Actor::lucia : Actor::jason;
    x.base = keyOf(v, "template");
    x.sale.price = number(v, "price", 1, 10000000);
    auto* shop = yyjson_obj_get(v, "shop");
    members(shop, {"supplier", "rack", "anchor"});
    x.sale.supplier = keyOf(shop, "supplier");
    x.sale.rack = keyOf(shop, "rack");
    x.sale.anchor = keyOf(shop, "anchor");
    if (yyjson_obj_get(v, "layer")) {
        const auto layer = parseLayer(field(v, "layer", 24));
        need(layer.has_value(), "unknown clothing layer");
        x.layer = *layer;
    }
    need(compatibleLayer(x.layer, x.base, x.sale.anchor),
         "clothing layer does not match the template or shop anchor");
    auto* src = yyjson_obj_get(v, "source");
    need(src && yyjson_is_obj(src), "missing source object");
    const auto t = field(src, "type");
    if (t == "model") {
        members(src, {"type", "fits", "material"});
        x.source = Source::model;
        if (yyjson_obj_get(src, "material")) {
            x.donor = keyOf(src, "material");
            need(x.donor != x.base, "omit material to keep the template surface");
        }
        auto* f = yyjson_obj_get(src, "fits");
        need(f && yyjson_is_obj(f) && yyjson_obj_size(f) > 0 && yyjson_obj_size(f) <= maxFits,
             "fits must specify all or 1 to 32 fitting state IDs");
        auto it = yyjson_obj_iter_with(f);
        while (auto* key = yyjson_obj_iter_next(&it)) {
            auto fit = str(key, "fit key", 8);
            auto stem = str(yyjson_obj_iter_get_val(key), "model name", 24);
            need(safeName(stem), "model must be a local lowercase name, without an extension or path");
            Id state = fit == "all" ? 0 : parseId(fit);
            auto full = stemPrefix(pack.id) + stem;
            need(x.fits.emplace(state, full).second, "duplicate fit " + fit);
            pack.models.try_emplace(full, Model{full, {}});
        }
        need(!x.fits.count(0) || x.fits.size() == 1, "all cannot be mixed with individual fits");
    } else if (t == "modmee") {
        members(src, {"type", "entry", "appearance"});
        x.source = Source::modmee;
        x.entry = field(src, "entry", 48);
        need(safeEntry(x.entry), "invalid Modmee library entry ID");
        const auto choice = field(src, "appearance");
        need(choice == "plain" || choice == "picture", "appearance must be plain or picture");
        x.picture = choice == "picture";
    } else if (t == "provider") {
        members(src, {"type", "module", "kit"});
        x.source = Source::provider;
        x.provider = field(src, "module", 24);
        need(safeName(x.provider), "expected provider module stem in lowercase without extension");
        // The adapter must independently verify this existing product against
        // a consenting provider before accepting a non-derived product ID.
        x.sku = keyOf(src, "kit");
    } else if (t == "kit" || t == "restyle") {
        members(src, {"type", "kit"});
        x.source = t == "kit" ? Source::kit : Source::restyle;
        x.donor = keyOf(src, "kit");
        need(x.donor != x.base, "same source and template would duplicate a stock item");
    } else
        throw Error("unknown source type " + t);
    if (yyjson_obj_get(v, "coverage")) {
        const auto choice = field(v, "coverage", 24);
        need(choice == "template" || choice == "preserve_torso", "unknown garment coverage");
        if (choice == "preserve_torso") {
            x.coverage = Coverage::preserveTorso;
            need(coverageAllowed(x),
                 "preserve_torso needs a model or restyle on a top, outerwear or one-piece");
            const auto ids = coverageIds(x);
            for (Id id : ids)
                need(id && id != UINT32_MAX && id != 0xcd85e7ccu && ids[0] != ids[1] && id != x.sku &&
                         id != x.base && id != x.sale.anchor && id != x.donor,
                     "coverage ID conflict, choose a different item key");
        }
    }
    need(x.sku && x.sku != UINT32_MAX && x.sku != 0xcd85e7ccu, "reserved item ID");
    need(x.sku != x.donor && x.sku != x.base && x.sku != x.sale.anchor, "item ID collides with its source");
    return x;
}
} // namespace
void checkModmeeIndex(const fs::path& index, const std::vector<Asset>& assets) {
    auto raw = readText(index, 1024 * 1024);
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read(raw.data(), raw.size(), YYJSON_READ_NOFLAG), yyjson_doc_free);
    need(bool(doc), "unreadable Modmee asset manifest");
    auto* all = yyjson_doc_get_root(doc.get());
    need(yyjson_is_obj(all) && yyjson_obj_size(all) == assets.size(), "Modmee asset count mismatch");
    for (const auto& a : assets) {
        auto* v = yyjson_obj_get(all, a.stem.c_str());
        members(v, {"sha256", "bytes", "header", "joaat_at"});
        const auto digest = field(v, "sha256", 64);
        need(digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == digest.npos,
             "invalid Modmee digest field");
        std::string header;
        const char* hex = "0123456789abcdef";
        for (auto byte : a.header) {
            header += hex[byte >> 4];
            header += hex[byte & 15];
        }
        need(number(v, "bytes", 160, 64u * 1024 * 1024) == a.size && field(v, "header", 32) == header &&
                 number(v, "joaat_at", 16, 64u * 1024 * 1024) == a.nameAt,
             "Modmee asset metadata differs for " + a.stem);
    }
}
Pack parse(std::string_view json, const fs::path& dir) {
    need(json.size() && json.size() <= 65536, "manifest must be 1 to 65536 bytes");
    if (json.starts_with("\xEF\xBB\xBF")) json.remove_prefix(3);
    yyjson_read_err err{};
    const std::string storage(json);
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read_opts(const_cast<char*>(storage.data()), storage.size(), YYJSON_READ_NOFLAG, nullptr,
                         &err),
        yyjson_doc_free);
    if (!doc)
        throw Error("JSON byte " + std::to_string(err.pos) + ": " + (err.msg ? err.msg : "document refused"));
    auto* v = yyjson_doc_get_root(doc.get());
    members(v, {"version", "namespace", "author", "items"});
    number(v, "version", 1, 1);
    Pack pack{};
    pack.id = field(v, "namespace", 49);
    pack.author = field(v, "author");
    pack.dir = dir;
    need(safeNamespace(pack.id), "namespace must be creator.collection using lowercase names");
    auto* items = yyjson_obj_get(v, "items");
    need(items && yyjson_is_arr(items) && yyjson_arr_size(items) > 0 && yyjson_arr_size(items) <= maxPerPack,
         "items must contain 1 to 24 garments");
    std::set<Id> ids;
    std::set<std::string> keys;
    auto it = yyjson_arr_iter_with(items);
    while (auto* item = yyjson_arr_iter_next(&it)) {
        try {
            auto x = readItem(item, pack);
            need(keys.insert(x.id).second && ids.insert(x.sku).second, "duplicate item ID " + x.id);
            pack.items.push_back(std::move(x));
        } catch (const Error& e) {
            throw Error("items[" + std::to_string(pack.items.size()) + "]: " + e.what());
        }
    }
    need(pack.models.size() <= 32, "more than 32 model sets in one pack");
    return pack;
}
Library resolve(std::vector<Pack> in) {
    Library r{};
    if (in.size() > maxPacks) {
        r.errors.push_back("more than 64 packs");
        return r;
    }
    std::sort(in.begin(), in.end(), [](auto& a, auto& b) { return a.id < b.id; });
    std::map<std::string, size_t> namespaces, models;
    std::map<Id, const Item*> items, supports;
    std::set<Id> sources;
    std::set<std::string> badPacks, badModels, badKeys;
    auto reject = [&](const Item& x, const std::string& why) {
        if (badKeys.insert(x.key()).second) r.errors.push_back(x.key() + ": " + why);
    };
    for (size_t i = 0; i < in.size(); ++i) {
        const auto& p = in[i];
        if (!namespaces.emplace(p.id, i).second) badPacks.insert(p.id);
    }
    // A duplicated pack has no definite owner. Do not let its contents
    // shadow a valid product in an unrelated pack.
    for (size_t i = 0; i < in.size(); ++i) {
        const auto& p = in[i];
        if (badPacks.count(p.id)) continue;
        for (const auto& [stem, m] : p.models)
            if (!models.emplace(stem, i).second) badModels.insert(stem);
        for (const auto& x : p.items) {
            sources.insert({x.base, x.sale.anchor, x.donor});
            const auto [prior, newId] = items.emplace(x.sku, &x);
            if (!newId) {
                const auto msg = "duplicate product ID " + code(x.sku);
                reject(x, msg + " (also " + prior->second->key() + ")");
                reject(*prior->second, msg + " (also " + x.key() + ")");
            }
        }
    }
    for (const auto& p : in) {
        if (badPacks.count(p.id)) continue;
        for (const auto& x : p.items) {
            if (x.coverage == Coverage::preserveTorso) {
                for (Id id : coverageIds(x)) {
                    const auto [it, unique] = supports.emplace(id, &x);
                    if (items.count(id) || sources.count(id) || !unique)
                        reject(x, "private coverage ID conflict " + code(id));
                    if (!unique) reject(*it->second, "private coverage ID conflict " + code(id));
                }
            }
            for (const auto& [state, model] : x.fits)
                if (badModels.count(model)) reject(x, "duplicate model stem " + model);
            for (Id dep : {x.base, x.sale.anchor, x.donor}) {
                if (!dep || !items.count(dep)) continue;
                const auto& other = *items.at(dep);
                reject(x, "product shadows source " + code(dep) + " (" + other.key() + ")");
                reject(other, "product shadows source " + code(dep) + " (" + x.key() + ")");
            }
        }
    }
    for (auto& p : in) {
        if (badPacks.count(p.id)) {
            r.errors.push_back(p.id + ": duplicate namespace");
            continue;
        }
        std::erase_if(p.items, [&](const Item& x) { return badKeys.count(x.key()) != 0; });
        if (p.items.empty()) continue;
        std::sort(p.items.begin(), p.items.end(), [](auto& a, auto& b) { return a.id < b.id; });
        r.packs.push_back(std::move(p));
    }
    if (r.count() > maxItems) {
        r.packs.clear();
        r.errors.push_back("more than 64 garments across all packs");
    }
    return r;
}
std::string describe(const Item& x) {
    const auto coverage = x.coverage == Coverage::preserveTorso ? " / preserve_torso" : "";
    return x.key() + " [" + code(x.sku) + "] " + actorName(x.actor) + " / " + x.name + " / " + x.finish +
           " / $" + std::to_string(x.sale.price) + " / " + code(x.sale.supplier) + " / " +
           sourceName(x.source) + coverage + " / layer " +
           std::string(layerName(x.layer == Layer::automatic ? inferLayer(x.base, x.sale.anchor) : x.layer));
}
} // namespace vf
