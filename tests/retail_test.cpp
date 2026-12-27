// SPDX-License-Identifier: MPL-2.0
#include "retail_fixture.hpp"
#include "ownership.hpp"
#include "plugin_paths.hpp"
#include "session.hpp"
#include "providers.hpp"
#include "coverage.hpp"
#include "packages.hpp"
using namespace mock;
namespace {
void pairs() {
    Workspace w;
    auto p = parse(
        pack(product("indigo", material) + "," + replace(product("plum", external), "Indigo", "Plum")), {});
    Sim s(w.path / "plugins");
    s.states[2][0].tail[0x34] = 0x37;
    s.states[0][0].tail[0x34] = 0x71;
    s.states[2][0].flags = 0x94;
    s.states[2][0].palette = 0x65;
    write(s.recordPath(), "DEADBEEF 11111111\nKIT DEADBEEF\n");
    Product a(s, p), b(s, p, 1);
    a.listed();
    s.verify(a.x);
    b.listed();
    s.verify(b.x);
    a.tick();
    s.verify(a.x);
    CHECK(s.inserts() == 2 && s.preloads() == 2 && s.prices() == 2 && s.labels() == 4);
    CHECK(s.retail.list.count == 4 && s.home.list.count == 4 && s.rules[0].yes.count == 5);
    CHECK(Preload::read(s.recordPath()).forced.count(0xdeadbeef));
    auto* materialParts = reinterpret_cast<Part*>(s.find(a.x.sku)->parts);
    auto* kitParts = reinterpret_cast<Part*>(s.find(b.x.sku)->parts);
    CHECK(s.find(a.x.sku)->preset == s.find(cloth)->preset);
    CHECK(materialParts[0].drawable == 91 && materialParts[0].material == 300 &&
          materialParts[0].normal == 202);
    CHECK(s.find(a.x.sku)->parent == s.find(cut)->parent);
    CHECK(materialParts[0].flags == 0x94 && materialParts[0].palette == 0x65 &&
          materialParts[0].tail[0x34] == 0x37 && s.states[0][0].tail[0x34] == 0x71);
    CHECK(materialParts[1].assets && materialParts[1].assets != s.states[2][1].assets);
    CHECK(kitParts[0].drawable == 1001 && kitParts[0].material == 303);
    s.clearUi(a.x.sku);
    a.tick();
    s.verify(a.x);
    s.wrongPrice(a.x.sku);
    a.tick();
    CHECK(a.phase() == Phase::failed);
    s.absent(a.x.sku);
    s.verify(b.x);
    b.tick();
    CHECK(b.phase() == Phase::listed);
    CHECK(s.labels() == 2);
    b.stop();
    s.absent(b.x.sku);
    s.verifyOriginals();
    CHECK(s.retail.list.count == 2 && s.home.list.count == 2 && s.rules[0].yes.count == 3);
    CHECK(s.labels() == 0 && s.preloads() == 2);
    CHECK(Preload::read(s.recordPath()).mapped.size() == 3);
    // Cold start with a previously persisted reference. Neither stock
    // garment nor the other mod's mapping may be edited.
    const std::string snapshot = readText(s.recordPath());
    Sim restarted(w.path / "plugins");
    Product same(restarted, p);
    same.listed();
    restarted.verify(same.x);
    for (int i = 0; i < 8; i++)
        same.tick();
    CHECK(restarted.preloads() == 0 && restarted.registers() == 1 && restarted.inserts() == 1);
    same.stop();
    CHECK(readText(s.recordPath()) == snapshot);
}
void models() {
    Workspace w;
    auto dir = w.path / "sample.dunes";
    assets(dir);
    write(dir / "wardrobe.json",
          pack(product("dune", mesh) + "," + replace(product("dusk", tinted), "539", "615")));
    const auto p = readPack(dir);
    Sim s(w.path / "plugins");
    s.states[2][1].tail[0x12] = 0x39;
    s.states[0][1].tail[0x12] = 0x54;
    Product a(s, p), b(s, p, 1);
    a.listed();
    b.listed();
    s.verify(a.x);
    s.verify(b.x);
    CHECK(s.stream.adds == 3);
    const auto* part = reinterpret_cast<Part*>(s.find(a.x.sku)->parts);
    CHECK(part[0].drawable == s.models.ids().at("vf_sample_dunes_dune"));
    CHECK(part[0].drawable == part[1].drawable && part[0].material == 302);
    const auto* variant = reinterpret_cast<Part*>(s.find(b.x.sku)->parts);
    CHECK(variant[0].drawable == part[0].drawable && variant[0].material == 300 &&
          variant[0].normal == part[0].normal);
    CHECK(part[1].tail[0x12] == 0x39 && variant[1].tail[0x12] == 0x39);
    CHECK(s.find(b.x.sku)->preset == s.find(cloth)->preset);
    CHECK(a.x.sku != b.x.sku && s.preloads() == 2 && s.stream.adds == 3);
    CHECK(cash(s.base, a.x.sku) == 539 && cash(s.base, b.x.sku) == 615);
    b.stop();
    s.verify(a.x);
    a.stop();
    Sim blocked(w.path / "second" / "plugins");
    blocked.stream.problem = FakeStream::Problem::firstTaken;
    Product c(blocked, p);
    c.run();
    CHECK(c.phase() == Phase::failed && !blocked.inserts() && !blocked.preloads() && !blocked.stream.adds);
    auto q = p;
    q.items[0].fits = {{normalFit, "vf_sample_dunes_dune"}};
    Sim mismatch(w.path / "third" / "plugins");
    Product d(mismatch, q);
    d.run();
    CHECK(d.phase() == Phase::failed && !mismatch.inserts() && !mismatch.stream.binds);
}
void structuralParent() {
    Workspace w;
    const auto dir = w.path / "sample.dunes";
    assets(dir);
    write(dir / "wardrobe.json", pack(product("dune", mesh)));
    const auto p = readPack(dir);
    // A shirt may have a finish and fit in its own slot, then a terminal
    // body-layer record with matching drawables and its own visibility data.
    for (unsigned scenario = 0; scenario < 10; ++scenario) {
        Sim s(w.path / std::to_string(scenario) / "plugins");
        constexpr U root = 0x55555555;
        s.add(root, 0, 0, 91);
        s.entries[2].parent = root;
        auto& foundation = s.entries[4];
        foundation.layer = 3;
        foundation.palette = 0;
        std::fill_n(foundation.tint, 3, B(255));
        s.states[4][0].tail[0x34] = 0x29;
        switch (scenario) {
        case 1:
            foundation.parent = artist;
            break;
        case 2:
            ++s.states[4][0].drawable;
            break;
        case 3:
            ++s.states[4][1].state;
            break;
        case 4:
            foundation.n = 1;
            break;
        case 5:
            foundation.preset = 44;
            break;
        case 6:
            s.entries[1].parent = root;
            break;
        case 7:
            foundation.layer = UINT32_MAX;
            break;
        case 8:
            foundation.tint[2] = 1;
            break;
        case 9:
            foundation.palette = 55;
            break;
        }
        Product a(s, p);
        if (scenario) {
            a.run();
            CHECK(a.phase() == Phase::failed && !s.inserts() && !s.preloads() && !s.stream.binds);
            s.absent(a.x.sku);
        } else {
            a.listed();
            s.verify(a.x);
            const auto* fresh = s.find(a.x.sku);
            CHECK(fresh && fresh->parent == s.entries[1].parent && fresh->layer == testLayer);
            CHECK(s.states[4][0].tail[0x34] == 0x29 && s.states[4][0].drawable == 91);
            CHECK(peek<Part>(fresh->parts).drawable == s.models.ids().at("vf_sample_dunes_dune"));
        }
        a.stop();
        s.verifyOriginals();
    }
}
void independentModels() {
    Workspace w;
    const auto dir = w.path / "plugins/ViceFramework/packs/sample.dunes";
    const auto models = assets(dir);
    for (auto level : {"", "+hi", "+lo"})
        write(models / (std::string("vf_sample_dunes_cape") + level + ".zdd"),
              resource("vf_sample_dunes_cape"));
    write(dir / "wardrobe.json",
          pack(product("dune", mesh) + "," +
               replace(product("cape", replace(mesh, "dune", "cape")), "Dune cape", "Storm cape")));
    const auto p = readPack(dir);
    const auto plugins = w.path / "plugins";
    // Both garments use one stock template. Neither depends on a material donor,
    // a resident kit or Modmee. Repeat with the first run's preload file.
    for (int run = 0; run < 2; ++run) {
        Sim s(plugins);
        const auto* base = s.find(cut);
        CHECK(base);
        const auto* shape = s.find(base->parent);
        CHECK(shape && shape->parts && shape->n == 2);
        const auto* stock = reinterpret_cast<const Part*>(shape->parts);
        const auto original = std::array{stock[0].drawable, stock[1].drawable};
        Product first(s, p, 0, {}), second(s, p, 1, {});
        first.listed();
        second.listed();
        s.verify(first.x);
        s.verify(second.x);
        CHECK(first.x.sku != second.x.sku && first.x.base == cut && second.x.base == cut);
        CHECK(s.stream.adds == 6 && s.preloads() == (run ? 0u : 2u));
        const auto* one = s.find(first.x.sku);
        const auto* two = s.find(second.x.sku);
        CHECK(one && two && one->parts && two->parts && one->n == 2 && two->n == 2);
        const auto* a = reinterpret_cast<const Part*>(one->parts);
        const auto* b = reinterpret_cast<const Part*>(two->parts);
        for (size_t i = 0; i < original.size(); ++i) {
            CHECK(a[i].drawable == s.models.ids().at("vf_sample_dunes_dune"));
            CHECK(b[i].drawable == s.models.ids().at("vf_sample_dunes_cape"));
            CHECK(a[i].drawable != b[i].drawable && stock[i].drawable == original[i]);
            CHECK(a[i].drawable != original[i] && b[i].drawable != original[i]);
        }
        second.stop();
        s.verify(first.x);
        first.stop();
        s.verifyOriginals();
    }
}
void modmee() {
    Workspace w;
    auto plugins = w.path / "plugins";
    auto entry = library(plugins);
    auto src = readText(entry / "entry.txt");
    auto p = parse(pack(product("linked", linked)), {});
    Sim s(plugins);
    Product a(s, p);
    a.tick();
    CHECK(a.phase() == Phase::waiting && !s.inserts());
    s.add(picture, 0, 66, 79);
    a.listed();
    s.verify(a.x);
    CHECK(!s.copiesMadeForExternal());
    s.hide(picture);
    a.tick();
    CHECK(a.phase() == Phase::failed);
    s.absent(a.x.sku);
    CHECK(s.labels() == 0 && readText(entry / "entry.txt") == src);
    Sim absent(plugins);
    Product no(absent, p, 0, {false, false, false});
    no.run();
    CHECK(no.phase() == Phase::failed && !absent.inserts());
}
void faults() {
    Workspace w;
    auto p = parse(pack(product("indigo", material)), {});
    using F = Fault;
    for (auto reason :
         {F::build,    F::insert,      F::alias,     F::aliasMap, F::aliasObject, F::badCopy,    F::aliasUi,
          F::ui,       F::shortUi,     F::price,     F::noCost,   F::noLabels,    F::clone,      F::offer,
          F::menuOnly, F::badReadback, F::noPreload, F::allocate, F::global,      F::wrongPreset}) {
        Sim s(w.path / "plugins");
        s.fault = reason;
        Product a(s, p);
        a.run();
        CHECK(a.phase() == Phase::failed);
        CHECK(!fs::exists(s.recordPath()) && !s.labels());
        s.verifyOriginals();
        s.absent(a.x.sku);
        a.tick();
        a.stop();
        CHECK(!s.unknown);
    }
    const auto sku = p.items[0].sku;
    for (unsigned i = 0; i < 11; ++i) {
        auto bad = p;
        Sim s(w.path / "plugins");
        switch (i) {
        case 0:
            bad.items[0].actor = Actor::jason;
            break;
        case 1:
            s.entries[0].layer = 3;
            break;
        case 2:
            s.entries[2].parent = cut;
            break;
        case 3:
            s.states[2][1].state = normalFit;
            break;
        case 4:
            s.add(sku, 0, 33, 1);
            break;
        case 5:
            bad.items[0].sale.rack = 0x44;
            break;
        case 6:
            s.rules[1].key = shopKey;
            break;
        case 7:
            s.states[2][1].assetCount = 6;
            break;
        case 8:
            s.sets[0].list = s.retail.list;
            break;
        case 9:
            s.states[2][1].assets = 0;
            break;
        case 10:
            s.foreignKey(sku);
            break;
        }
        Product a(s, bad);
        a.run();
        CHECK(a.phase() == Phase::failed && !s.preloads() && !s.registers());
        s.absent(sku);
    }
    for (auto text : {code(sku) + " 12345678\n", code(sku) + " 22222222\nKIT " + code(sku) + "\n",
                      std::string("BAD METADATA\n"), std::string("11111111 22222222\n11111111 33333333\n")}) {
        Sim s(w.path / "plugins");
        write(s.recordPath(), text);
        Product a(s, p);
        a.run();
        CHECK(a.phase() == Phase::failed && !s.inserts() && !s.preloads() &&
              readText(s.recordPath()) == text);
    }
    std::string full;
    for (Id i = 1; i <= 64; ++i)
        full += code(i) + " 22222222\n";
    Sim s(w.path / "plugins");
    write(s.recordPath(), full);
    Product a(s, p);
    a.run();
    CHECK(!s.inserts() && !s.preloads() && a.phase() == Phase::failed && readText(s.recordPath()) == full);
}
void schedule() {
    Workspace w;
    fs::path plugins = w.path / "plugins";
    auto folder = plugins / "ViceFramework" / "packs" / "sample.dunes";
    assets(folder);
    library(plugins);
    write(folder / "wardrobe.json",
          pack(product("a", linked) + "," + product("b", mesh) + "," + product("c", material) + "," +
               product("d", external) + "," + product("e", tinted)));
    Sim s(plugins);
    auto packs = readPacks(s.h, plugins);
    CHECK(packs.count() == 5);
    vf_layer_profile_v1 profile{};
    for (auto& x : packs.packs[0].items) {
        CHECK(!layers.get(x.sku, profile));
        x.layer = Layer::top;
    }
    {
        Catalog<Sim> catalog(s.h, plugins, packs, {false, false, true}, s, s.stream);
        for (ULONGLONG now = 10; now < 2000; now += 50) {
            auto before = s.inserts();
            catalog.tick(now);
            CHECK(s.inserts() - before <= 2);
        }
        CHECK(s.inserts() == 4 && s.preloads() == 4 && s.labels() == 8 && s.stream.adds == 3);
        // A pending dependency does not publish an active profile.
        CHECK(!layers.get(packs.packs[0].items.front().sku, profile));
        s.add(picture, 0, 66, 79);
        for (ULONGLONG now = 2000; now < 9000; now += 50)
            catalog.tick(now);
        CHECK(s.inserts() == 5 && s.preloads() == 5 && s.labels() == 10 && s.stream.adds == 3);
        for (const auto& x : packs.packs[0].items) {
            s.verify(x);
            CHECK(layers.get(x.sku, profile));
            CHECK(profile.abi == VF_LAYER_ABI && profile.actor == 1 && profile.item == x.sku);
            CHECK(profile.base == cut && profile.anchor == cut && profile.slot == testLayer);
            CHECK(profile.layer == VF_LAYER_TOP);
            CHECK(profile.cut == (x.source == Source::restyle ? cut : x.source == Source::kit ? artist : 0));
        }
    }
    for (const auto& x : packs.packs[0].items)
        CHECK(!layers.get(x.sku, profile) && !profile.item);
    CHECK(!s.labels() && s.logs.find("incomplete rollback") == s.logs.npos);
    s.verifyOriginals();
    for (const auto& x : packs.packs[0].items)
        s.absent(x.sku);
    Sim unknown(w.path / "other" / "plugins");
    auto bad = readPack(folder);
    bad.items[1].actor = Actor::jason;
    Product unlisted(unknown, bad, 1);
    unlisted.run();
    CHECK(unlisted.phase() == Phase::failed && !unknown.inserts() && !unknown.stream.adds);
    Sim removed(w.path / "removed" / "plugins");
    Product missing(removed, bad, 2);
    missing.listed();
    removed.home.list.count = 2;
    missing.tick();
    CHECK(missing.phase() == Phase::failed && !removed.labels());
    removed.absent(missing.x.sku);
    Sim collision(plugins);
    std::set<U> ids{picture};
    Product shadowed(collision, bad, 0, {false, false, true, &ids});
    shadowed.run();
    CHECK(shadowed.phase() == Phase::failed && !collision.inserts());
}
void layerLifecycle() {
    Workspace w;
    Sim s(w.path / "plugins");
    const auto path = s.plugins / "ViceFramework/packs/sample.dunes/wardrobe.json";
    write(path, pack(product("sample", material)));
    auto packs = readPacks(s.h, s.plugins);
    CHECK(packs.count() == 1);
    auto& x = packs.packs[0].items.front();
    vf_layer_profile_v1 row{};
    // A custom template can be unknown offline. A concrete slot mismatch
    // must block the attempted listing before it touches the store.
    Sim wrong(w.path / "wrong/plugins");
    auto inner = [](Sim& game) {
        for (auto id : {cut, cloth, game.find(cut)->parent})
            game.find(id)->layer = 0xa997270c;
    };
    inner(wrong);
    x.layer = Layer::bottom;
    Product invalid(wrong, packs.packs[0]);
    invalid.run();
    CHECK(invalid.phase() == Phase::failed && !wrong.preloads() && !wrong.inserts());
    CHECK(!layers.get(x.sku, row));
    // Automatic classification resolves the same physical slot once live.
    x.layer = Layer::automatic;
    inner(s);
    Catalog<Sim> catalog(s.h, s.plugins, packs, {false, false, true}, s, s.stream);
    CHECK(!layers.get(x.sku, row));
    for (ULONGLONG t = 10; t < 2000; t += 50)
        catalog.tick(t);
    if (!layers.get(x.sku, row)) std::cerr << s.logs << "\n";
    CHECK(layers.get(x.sku, row) && row.layer == VF_LAYER_INNER_TOP && row.slot == 0xa997270c);
    s.home.list.count = 2;
    catalog.tick(10000);
    CHECK(!layers.get(x.sku, row) && !row.item && !s.labels());
}
void packages() {
    Workspace w;
    Sim s(w.path / "plugins");
    const auto root = w.path / "packages";
    const auto shared = s.plugins / "ViceFramework/packs";
    const auto install = [&](const fs::path& folder, std::string space, std::string entry) {
        write(folder / "vise.mod.json", entry);
        write(folder / "ViceFramework/packs" / space / "wardrobe.json",
              pack(product("garment", material), space));
    };
    // VISE 1.0 accepts an absent optional native but rejects a missing script entry.
    install(root / "atelier", "test.ready",
            R"({"schema":"vise.mod.v1","id":"atelier","plugins":["plugins/optional.asi"]})");
    install(root / ".disabled/paused", "test.paused", R"({"schema":"vise.mod.v1","id":"paused"})");
    install(root / "absent", "test.missing",
            R"({"schema":"vise.mod.v1","id":"absent","entry":"scripts/missing.luau"})");
    install(root / "unknown", "test.broken", "{");
    auto active = readVisePacks(s.h, s.plugins);
    if (active.count() != 1) {
        const auto report = vise::mod_package::scan_packages(root);
        for (auto& f : report.active)
            std::cerr << "Package: " << f.id << "\n";
        for (auto& f : report.invalid)
            std::cerr << "Invalid package: " << f.id << " " << f.error << "\n";
        for (auto& e : active.errors)
            std::cerr << e << "\n";
        std::cerr << s.logs << "\n";
    }
    CHECK(active.count() == 1 && active.packs.front().id == "test.ready");
    CHECK(!readPacks(s.h, s.plugins).count());
    write(shared / "test.loose/wardrobe.json", pack(product("garment", material), "test.loose"));
    active = readVisePacks(s.h, s.plugins);
    CHECK(active.count() == 2 && active.errors.empty());
    {
        Catalog<Sim> catalog(s.h, s.plugins, active, {}, s, s.stream);
        for (ULONGLONG now = 0; now < 1500; now += 60)
            catalog.tick(now);
        CHECK(s.registers() == 2 && s.preloads() == 2);
        for (const auto& pack : active.packs)
            s.verify(pack.items.front());
        CHECK(!fs::exists(root / "atelier/vise_item_preload.txt"));
    }
    write(shared / "test.ready/wardrobe.json", pack(product("garment", material), "test.ready"));
    active = readVisePacks(s.h, s.plugins);
    CHECK(active.count() == 1 && active.packs.front().id == "test.loose" && !active.errors.empty());
}
void companions(const fs::path& path) {
    Workspace w;
    const auto plugins = w.path / "plugins";
    const auto hot = plugins / ".vise-hot";
    const auto suffix = L"." + std::to_wstring(GetCurrentProcessId()) + L".asi";
    const auto loadCopy = [&](const fs::path& copy) {
        fs::create_directories(copy.parent_path());
        fs::copy_file(path, copy);
        auto module = LoadLibraryW(copy.c_str());
        CHECK(module);
        return module;
    };
    const auto empty = [&]() {
        const auto d = loadedCompanions(plugins);
        CHECK(!d.waitForStock && !d.standaloneSwimwear && !d.modmee);
    };
    empty();
    CHECK(dataPlugins(hot) == plugins && dataPlugins(plugins) == plugins);
    CHECK(dataPlugins(w.path / "addons/.VISE-HOT") == w.path / "addons");
    CHECK(dataPlugins(w.path / "backups/test/plugins") == w.path / "backups/test/plugins");
    CHECK(dataPlugins(w.path / "packages/id/plugins") == plugins);
    // Load only copies of our own inert test binary. Don't call their entry points.
    HMODULE backup = loadCopy(hot / (L"modmee.old" + suffix));
    HMODULE stale = loadCopy(hot / L"ShopStock.52.0.asi");
    HMODULE outside = loadCopy(w.path / "elsewhere" / (L"SarongMaxi.1" + suffix));
    fs::copy_file(path, hot / (L"SarongMaxi.1" + suffix));
    empty();
    HMODULE stock = loadCopy(hot / (L"SHOPSTOCK.12" + suffix));
    HMODULE sarong = loadCopy(hot / (L"SarongMaxi.98" + suffix));
    HMODULE library = loadCopy(plugins / "modmee.asi");
    auto active = loadedCompanions(plugins);
    CHECK(active.waitForStock && active.standaloneSwimwear && active.modmee);
    CHECK(FreeLibrary(stock) && FreeLibrary(sarong) && FreeLibrary(library));
    empty();
    HMODULE watched = loadCopy(hot / (L"Modmee.35" + suffix));
    active = loadedCompanions(plugins);
    CHECK(active.modmee && !active.waitForStock && !active.standaloneSwimwear);
    CHECK(FreeLibrary(watched) && FreeLibrary(outside) && FreeLibrary(stale) && FreeLibrary(backup));
    empty();
}
void pluginLocation(const fs::path& path, const fs::path& relative) {
    Workspace w;
    const auto plugins = w.path / "plugins";
    const auto image = w.path / relative;
    fs::create_directories(image.parent_path());
    fs::copy_file(path, image);
    // An invalid pack exercises real discovery without entering any game service.
    write(plugins / "ViceFramework/packs/sample.dunes/wardrobe.json", "{");
    if (image.parent_path() != plugins)
        write(image.parent_path() / "ViceFramework/packs/sample.decoy/wardrobe.json", "{");
    Sim s(plugins);
    s.validImage = true;
    HMODULE handle = LoadLibraryW(image.c_str());
    CHECK(handle);
    auto init = std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(handle, "vise_plugin_init"));
    auto stop = std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(handle, "vise_plugin_shutdown"));
    vise_plugin_info_v1 info{};
    CHECK(init && stop && init(&s.api, &info) == VISE_OK && s.turn);
    checkLayerExports(handle);
    s.turn(nullptr, 0);
    stop(&s.api);
    CHECK(!s.turn && FreeLibrary(handle));
    CHECK(!s.inserts() && !s.preloads() && !s.unknown);
    if (s.logs.find("skipped: sample.dunes") == s.logs.npos)
        std::cerr << utf8(relative) << " " << s.logs << "\n";
    CHECK(s.logs.find("skipped: sample.dunes") != s.logs.npos);
    CHECK(s.logs.find("sample.decoy") == s.logs.npos);
}
void plugin(const fs::path& path) {
    Workspace w;
    Sim s(w.path / "plugins");
    // Test an empty installation even if the build was unpacked beside real packs.
    const auto copy = s.plugins / "ViceFramework.asi";
    fs::create_directories(s.plugins);
    fs::copy_file(path, copy);
    HMODULE handle = LoadLibraryW(copy.c_str());
    CHECK(handle);
    auto init = std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(handle, "vise_plugin_init"));
    auto stop = std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(handle, "vise_plugin_shutdown"));
    CHECK(init && stop);
    vise_plugin_info_v1 info{};
    CHECK(init(nullptr, &info) == VISE_ERR_ABI_MISMATCH);
    Owner native;
    CHECK(native.claim());
    CHECK(init(&s.api, &info) == VISE_ERR_ALREADY_REGISTERED && !s.turn);
    native.release();
    auto bad = s.api;
    bad.abi_minor = 0;
    CHECK(init(&bad, &info) == VISE_ERR_ABI_MISMATCH);
    CHECK(init(&s.api, &info) == VISE_OK);
    CHECK(info.version.data && std::string_view(info.version.data, info.version.len) == vf::version);
    CHECK(init(&s.api, &info) == VISE_ERR_ALREADY_REGISTERED && s.turn);
    s.turn(nullptr, 0);
    CHECK(s.inserts() == 0 && !s.preloads() && !s.unknown);
    stop(&s.api);
    CHECK(!s.turn);
    // No packs under the test binary. Even a matching image cannot
    // enter any engine service in the absence of an approved pack.
    s.validImage = true;
    CHECK(init(&s.api, &info) == VISE_OK && s.turn);
    s.turn(nullptr, 0);
    CHECK(s.logs.find("Nothing loaded") != std::string::npos && !s.inserts() && !s.unknown);
    stop(&s.api);
    CHECK(!s.turn);
    CHECK(FreeLibrary(handle));
    companions(path);
    pluginLocation(path, "plugins/ViceFramework.asi");
    pluginLocation(path, fs::path("plugins/.vise-hot") /
                             (L"ViceFramework.37." + std::to_wstring(GetCurrentProcessId()) + L".asi"));
    pluginLocation(path, "packages/viceframework/plugins/ViceFramework.asi");
}
} // namespace
int wmain(int argc, wchar_t** argv) {
    try {
        CHECK(argc == 1 || argc == 3);
        pairs();
        models();
        structuralParent();
        coverage::exercise();
        independentModels();
        modmee();
        faults();
        schedule();
        layerLifecycle();
        providers::sales();
        packages();
        if (argc == 3) {
            plugin(argv[1]);
            providers::loaded(argv[2]);
        }
        std::cout << "retail: " << fixture::checks << " checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
