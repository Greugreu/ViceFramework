// SPDX-License-Identifier: MPL-2.0
#pragma once
// ViceFramework host-independent authoring and registration API.
// A host owns the runtime handles. A pack never supplies pointers or executable code.
#include "viceframework_layers.hpp"
#include "viceframework_wardrobe.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <stdexcept>
#include <set>
#include <functional>
#include <utility>
#include <algorithm>
#include <limits>
#include <cstdio>

namespace vf {
namespace fs = std::filesystem;
using Id = std::uint32_t;
using Resource = std::uint64_t;
inline constexpr char version[] = "0.4.2";
inline constexpr size_t maxItems = 64, maxPacks = 64, maxPerPack = 24, maxFits = 32;
Id planLayers(const vf_wardrobe_request_v1&, vf_wardrobe_plan_v1&) noexcept;
inline constexpr std::string_view schemaName = "wardrobe.json";
inline constexpr Id normalFit = 0x44e21c90u;
struct Error : std::runtime_error {
    using runtime_error::runtime_error;
};
void need(bool test, const std::string& why);
std::string code(Id id);
std::string utf8(const fs::path& path);
Id parseId(std::string_view s);
constexpr Id joaat(std::string_view s) noexcept {
    Id h = 0;
    for (char c : s) {
        h += static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
static_assert(joaat("garment_s01_skirttube_fr1_004_003") == 0xdf709aa2u);
inline Id identity(std::string_view pack, std::string_view item) {
    return joaat("vf." + std::string(pack) + "." + std::string(item));
}
enum class Actor { lucia, jason };
enum class Source { model, kit, modmee, restyle, provider };
enum class Coverage { useTemplate, preserveTorso };
inline const char* actorName(Actor x) {
    return x == Actor::lucia ? "lucia" : "jason";
}
inline const char* sourceName(Source s) {
    switch (s) {
    case Source::model:
        return "model";
    case Source::kit:
        return "kit";
    case Source::restyle:
        return "restyle";
    case Source::modmee:
        return "modmee";
    case Source::provider:
        return "provider";
    }
    return "unknown";
}
struct Asset {
    fs::path path;
    std::string stem;
    std::uintmax_t size = 0;
    std::array<unsigned char, 16> header{};
    std::uintmax_t nameAt = 0;
};
using Levels = std::array<Asset, 3>;
struct Model {
    std::string stem;
    Levels files{};
};
struct Sale {
    Id supplier = 0, rack = 0, anchor = 0, price = 0;
};
struct Item {
    std::string pack, id, name, finish;
    Actor actor{};
    Id sku = 0, base = 0;
    Sale sale{};
    Layer layer = Layer::automatic;
    Coverage coverage = Coverage::useTemplate;
    Source source{};
    // Only one source kind can be active. A zero fit key means an explicit "all".
    Id donor = 0;
    std::string provider;
    std::string entry;
    bool picture = false;
    std::map<Id, std::string> fits;
    std::string key() const { return pack + "." + id; }
};
inline bool coverageAllowed(const Item& x, Id slot = 0) noexcept {
    if (x.coverage == Coverage::useTemplate) return true;
    if (x.coverage != Coverage::preserveTorso || (x.source != Source::model && x.source != Source::restyle))
        return false;
    const auto supports = [](Layer role) {
        return role == Layer::top || role == Layer::outerwear || role == Layer::onePiece;
    };
    const auto assigned = x.layer == Layer::automatic ? inferLayer(x.base, x.sale.anchor) : x.layer;
    // A hand-entered template can be unknown offline. Its actual slot must
    // be supported before any model is loaded or catalog row is inserted.
    return (assigned == Layer::automatic || supports(assigned)) &&
           (!slot || supports(physicalLayer(slot, x.base)));
}
// Internal dependency IDs are deterministic, distinct from the sale key,
// and never published as products, stock entries or preload mappings.
inline std::array<Id, 2> coverageIds(const Item& x) {
    const auto key = "vf.private." + x.key();
    return {joaat(key + ".torso_root"), joaat(key + ".torso_style")};
}
struct Pack {
    std::string id, author;
    fs::path dir;
    std::vector<Item> items;
    std::map<std::string, Model> models;
};
struct Library {
    std::vector<Pack> packs;
    std::vector<std::string> errors;
    size_t count() const {
        size_t n = 0;
        for (auto& p : packs)
            n += p.items.size();
        return n;
    }
};
struct ModmeeRef {
    std::string entry, label, kit;
    Id key = 0;
    Actor actor{};
    bool picture = false;
};
std::string readText(const fs::path&, size_t limit = 65536);
bool plainFile(const fs::path&);
bool plainDir(const fs::path&);
bool safeName(std::string_view);
bool safeEntry(std::string_view);
bool safeNamespace(std::string_view);
std::string stemPrefix(const std::string&);
Pack parse(std::string_view json, const fs::path& dir);
Pack readPack(const fs::path& dir);
Library scan(const fs::path& root);
// Return an empty reason to keep a candidate, including a pending dependency.
using SkipReason = std::function<std::string(const Item&)>;
Library scanRoots(const std::vector<fs::path>& roots, const SkipReason& skip = {});
size_t writeArchive(const fs::path& dir, const fs::path& target);
Library resolve(std::vector<Pack> candidates);
void checkModmeeSettings(const fs::path& plugins);
void checkModmeeIndex(const fs::path&, const std::vector<Asset>&);
ModmeeRef readModmee(const fs::path& plugins, const Item&);
std::vector<std::string> listModmee(const fs::path& plugins);
void validateAssets(Pack&);
void validateModel(const Model&);
std::string describe(const Item&);
using FitMap = std::map<Id, Resource>;
FitMap resolveFits(const Item&, const std::vector<Id>& required,
                   const std::map<std::string, Resource>& models);

// The stream interface only allows new assets. No operation replaces a slot.
struct Binding {
    Id token = 0, type = 0, hash32 = 0;
    Resource hash64 = 0;
    bool resource = false;
};
struct Stream {
    virtual ~Stream() = default;
    virtual Binding bind(const Asset&) = 0;
    virtual std::optional<Id> lookup(const Binding&) = 0;
    virtual Id add(const Binding&) = 0;
};
class Models {
    std::map<std::string, Resource> ids_;
    std::set<std::string> refused_;
    std::set<Id> slots_, keys_, tokens_;
    std::set<Resource> names_;

  public:
    Resource load(const Model&, Stream&);
    const auto& ids() const { return ids_; }
};

enum class Phase { waiting, staged, listed, failed };
enum class Step { wait, ok, fail };
struct Verdict {
    Step step;
    std::string why;
    static Verdict ok() { return {Step::ok, {}}; }
    static Verdict later(std::string msg) { return {Step::wait, std::move(msg)}; }
    static Verdict fail(std::string msg) { return {Step::fail, std::move(msg)}; }
};
struct Status {
    Phase phase = Phase::waiting;
    std::string reason;
    unsigned attempts = 0;
};
class Host {
  public:
    virtual ~Host() = default;
    virtual Verdict stage(const Item&) = 0;   // validate identity, kit, UI and price
    virtual Verdict publish(const Item&) = 0; // verify placement and preload before sale
    virtual Verdict check(const Item&) = 0;
    virtual void withdraw(const Item&) noexcept = 0;
};
class Registration {
    Status state_{};
    bool withdrawn_ = false;

  public:
    const Status& state() const { return state_; }
    void tick(Host&, const Item&, unsigned limit = 900);
    void stop(Host&, const Item&) noexcept;
};
} // namespace vf
