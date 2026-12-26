// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "retail_fixture.hpp"
#include "plugin_paths.hpp"
#include "packages.hpp"
namespace providers {
using namespace mock;
constexpr U readyId = 0xbb11cc22;
inline vf_provider_table_v1 table{};
inline bool read(const fs::path&, const std::string& module, vf_provider_table_v1& out) {
    if (module != "sarongmaxi") return false;
    out = table;
    return true;
}
inline Pack catalog() {
    auto p = parse(pack(product("long", R"({"type":"provider","kit":"BB11CC22","module":"sarongmaxi"})") +
                        "," + product("regular", material)),
                   {});
    for (auto& x : p.items)
        x.sale.supplier = swimwear;
    return p;
}
inline void reset() {
    table = {
        VF_PROVIDER_MAGIC,
        sizeof(table),
        VF_PROVIDER_READY,
        1,
        swimwear,
        {{"sample.dunes.long", readyId, VF_ACTOR_LUCIA, cut, swimwear, rackKey, cut, VF_PROVIDER_EARLY_KIT}}};
}
inline void supply(Sim& s) {
    s.rules[0].key = swimwear;
    s.add(readyId, cut, 82, 1003);
    reset();
}
inline void isolation() {
    Workspace w;
    Sim s(w.path / "plugins");
    reset();
    Dependencies deps{false, false, false, nullptr, &read};
    auto shared = s.plugins / "ViceFramework/packs";
    auto package = w.path / "packages/atelier";
    write(package / "vise.mod.json", R"({"schema":"vise.mod.v1","id":"atelier"})");
    auto bundled = package / "ViceFramework/packs";
    write(shared / "other.pack/wardrobe.json", pack(product("regular", material), "other.pack"));
    const auto sku = identity("other.pack", "regular");
    const auto provider = R"({"type":"provider","kit":"BB11CC22","module":"sarongmaxi"})";
    const auto manifest = pack(replace(product("long", provider), "A0000001", code(swimwear)));
    auto file = bundled / "sample.dunes/wardrobe.json";
    write(file, replace(manifest, "BB11CC22", code(sku)));
    // Neither a missing module nor a nonconsenting module may shadow a sale.
    for (auto d : {Dependencies{}, deps}) {
        auto lib = readVisePacks(s.h, s.plugins, d);
        CHECK(lib.count() == 1 && lib.errors.size() == 1 && lib.packs.front().items.front().sku == sku);
    }
    write(file, manifest);
    for (auto state : {VF_PROVIDER_WAITING, VF_PROVIDER_READY}) {
        table.state = state;
        auto lib = readVisePacks(s.h, s.plugins, deps);
        CHECK(lib.count() == 2 && lib.errors.empty());
    }
    // A wholly ineligible duplicate pack still makes the namespace ambiguous.
    write(bundled / "other.pack/wardrobe.json", pack(product("imported", linked), "other.pack"));
    auto lib = readVisePacks(s.h, s.plugins, deps);
    CHECK(lib.count() == 1 && lib.packs.front().items.front().sku == readyId);
}
inline void attachments() {
    Workspace w;
    const auto p = catalog();
    Dependencies deps{false, false, false, nullptr, &read};
    for (int test = 0; test < 4; ++test) {
        Sim s(w.path / std::to_string(test) / "plugins");
        supply(s);
        auto& fit = s.states[s.count - 1][1];
        Tag tags[2]{{0x11, P(&s.objects[0][0])}, {0x22, P(&s.objects[0][1])}};
        fit.assets = P(tags);
        fit.assetCount = fit.assetMax = 2;
        // The beginning of the simulated image is reserved but inaccessible.
        if (test == 0) fit.assets = s.base;
        if (test == 1) tags[1].object = s.base;
        Product a(s, p, 0, deps);
        if (test < 2) {
            a.run();
            CHECK(!s.registers() && !s.preloads());
        } else {
            a.listed();
            a.tick();
            CHECK(a.phase() == Phase::listed);
            if (test == 2) tags[1].key++;
            if (test == 3) tags[1].object = P(&s.objects[0][2]);
            a.tick();
        }
        CHECK(a.phase() == Phase::failed && s.find(readyId));
        s.absent(readyId);
        s.verifyOriginals();
    }
}
inline void sales() {
    isolation();
    attachments();
    Workspace w;
    const auto p = catalog();
    Dependencies deps{true, true, false, nullptr, &read};
    CHECK(p.items[0].sku == readyId && p.items[0].source == Source::provider);
    constexpr auto legacy = "DEADBEEF 11111111\nBB11CC22 22222222\nKIT DEADBEEF\nKIT BB11CC22\n";
    {
        Sim s(w.path / "plugins");
        supply(s);
        write(s.recordPath(), legacy);
        Product a(s, p, 0, deps), b(s, p, 1, deps);
        table.state = VF_PROVIDER_WAITING;
        a.tick();
        b.tick();
        CHECK(a.phase() == Phase::waiting && b.phase() == Phase::waiting && !s.registers());
        table.state = VF_PROVIDER_READY;
        a.listed();
        s.verify(a.x);
        // The player has never bought this garment. A startup row does
        // not mean that loading a save looked up this product.
        CHECK(s.liveKit(readyId) && s.kitBindings() == 1);
        CHECK(!s.inserts() && !s.preloads() && readText(s.recordPath()) == legacy);
        b.listed();
        s.verify(b.x);
        a.tick();
        s.verify(a.x);
        CHECK(!s.liveKit(b.x.sku) && s.kitBindings() == 1);
        CHECK(s.inserts() == 1 && s.registers() == 2 && s.preloads() == 1);
        // A provider can disappear first. Never remove the other product,
        // its linked wardrobe, a foreign mapping or the source kit.
        table.state = VF_PROVIDER_STOPPED;
        a.tick();
        CHECK(a.phase() == Phase::failed && s.find(readyId));
        s.absent(readyId);
        s.verify(b.x);
        b.stop();
        CHECK(!s.labels() && s.rules[0].yes.count == 3 && s.retail.list.count == 2);
    }
    {
        Sim s(w.path / "first" / "plugins");
        supply(s);
        Product a(s, p, 0, deps);
        a.listed();
        s.verify(a.x);
        CHECK(s.preloads() == 1 && Preload::read(s.recordPath()).forced.count(readyId));
        CHECK(s.liveKit(readyId) && s.kitBindings() == 1);
        s.find(readyId)->preset++;
        a.tick();
        CHECK(a.phase() == Phase::failed);
        s.absent(readyId);
    }
    for (const U flag : {VF_PROVIDER_KEEP_TITLE, VF_PROVIDER_KEEP_TITLE | VF_PROVIDER_EARLY_KIT}) {
        Sim s(w.path / (flag == VF_PROVIDER_KEEP_TITLE ? "title" : "both") / "plugins");
        supply(s);
        table.garments[0].flags = flag;
        Product a(s, p, 0, deps);
        a.listed();
        s.verify(a.x, true);
        CHECK(s.labels() == 1 && s.liveKit(readyId) == ((flag & VF_PROVIDER_EARLY_KIT) != 0));
        s.clearUi(readyId);
        a.tick();
        s.verify(a.x, true);
        a.stop();
        s.absent(readyId);
        s.verifyOriginals();
        CHECK(!s.labels());
    }
    for (auto fault : {Fault::noLiveKit, Fault::noKitMapping}) {
        Sim s(w.path / (fault == Fault::noLiveKit ? "binding" : "missing") / "plugins");
        supply(s);
        s.fault = fault;
        const std::string old = fault == Fault::noLiveKit ? legacy : "BB11CC22 22222222\n";
        write(s.recordPath(), old);
        Product a(s, p, 0, deps);
        a.run();
        CHECK(a.phase() == Phase::failed && s.kitBindings() == 1);
        s.absent(readyId);
        s.verifyOriginals();
        CHECK(!s.preloads() && readText(s.recordPath()) == old);
    }
    for (auto fault : {Fault::noLiveKit, Fault::noKitMapping, Fault::changedPreload}) {
        Sim s(w.path / ("new" + std::to_string(int(fault))) / "plugins");
        supply(s);
        s.fault = fault;
        if (fault != Fault::noLiveKit) write(s.recordPath(), "DEADBEEF 11111111\nKIT DEADBEEF\n");
        auto before = Preload::read(s.recordPath());
        Product a(s, p, 0, deps);
        a.run();
        CHECK(a.phase() == Phase::failed && s.kitBindings() == 1);
        s.absent(readyId);
        s.verifyOriginals();
        if (fault == Fault::changedPreload) {
            // Refuse to rewrite another mod's newer snapshot.
            before.mapped.emplace(readyId, cut);
            before.mapped.emplace(0xabcd0012, 0x12345678);
            CHECK(s.preloads() == 1 && s.logs.find("incomplete preload rollback") != s.logs.npos);
        } else {
            CHECK(s.preloads() == 2);
        }
        CHECK(Preload::read(s.recordPath()) == before);
    }
    for (int test = 0; test < 22; ++test) {
        Sim s(w.path / "bad" / "plugins");
        supply(s);
        std::string data = legacy;
        auto d = deps;
        auto& row = table.garments[0];
        switch (test) {
        case 0:
            d.provider = nullptr;
            break;
        case 1:
            table.magic++;
            break;
        case 2:
            table.size--;
            break;
        case 3:
            table.state = VF_PROVIDER_STOPPED;
            break;
        case 4:
            table.count = VF_PROVIDER_CAPACITY + 1;
            break;
        case 5:
            table.shared_supplier++;
            break;
        case 6:
            row.product++;
            break;
        case 7:
            row.key[0] = 'x';
            break;
        case 8:
            memset(row.key, 'a', sizeof row.key);
            break;
        case 9:
            row.actor = VF_ACTOR_JASON;
            break;
        case 10:
            row.template_id++;
            break;
        case 11:
            row.supplier++;
            break;
        case 12:
            row.rack++;
            break;
        case 13:
            row.anchor++;
            break;
        case 14:
            row.flags = 4;
            break;
        case 15:
            table.garments[1] = row;
            table.count++;
            break;
        case 16:
            row.flags = 0;
            break;
        case 17:
            s.find(readyId)->layer++;
            break;
        case 18:
            s.find(readyId)->n = 0;
            break;
        case 19:
            s.hide(readyId);
            break;
        case 20:
            data = "BB11CC22 11111111\nKIT BB11CC22\n";
            break;
        case 21:
            data = "KIT BB11CC22\n";
            break;
        }
        write(s.recordPath(), data);
        Product a(s, p, 0, d);
        a.run();
        CHECK(a.phase() == Phase::failed && !s.inserts() && !s.registers() && !s.prices());
        s.absent(readyId);
        s.verifyOriginals();
        CHECK(readText(s.recordPath()) == data);
    }
}
inline void loaded(const fs::path& file) {
    Workspace w;
    auto folder = w.path / "plugins";
    auto hot = folder / ".vise-hot";
    fs::create_directories(hot);
    const auto copy = folder / "SarongMaxi.asi";
    const auto watch = hot / (L"SarongMaxi.2." + std::to_wstring(GetCurrentProcessId()) + L".asi");
    fs::copy_file(file, copy);
    fs::copy_file(file, watch);
    vf_provider_table_v1 value{};
    CHECK(!readProvider(folder, "sarongmaxi", value));
    HMODULE a = LoadLibraryW(copy.c_str());
    CHECK(a && readProvider(folder, "sarongmaxi", value));
    CHECK(value.count == 1 && value.garments[0].product == readyId);
    CHECK(!readProvider(folder, "../sarongmaxi", value));
    const auto p = catalog();
    Sim s(folder);
    supply(s);
    Product offer(s, p, 0, loadedCompanions(folder));
    offer.listed();
    s.verify(offer.x);
    HMODULE b = LoadLibraryW(watch.c_str());
    CHECK(b && !readProvider(folder, "sarongmaxi", value));
    CHECK(FreeLibrary(a));
    CHECK(readProvider(folder, "sarongmaxi", value));
    CHECK(FreeLibrary(b));
    CHECK(!readProvider(folder, "sarongmaxi", value));
    offer.tick();
    CHECK(offer.phase() == Phase::failed);
    s.absent(readyId);
}
} // namespace providers
