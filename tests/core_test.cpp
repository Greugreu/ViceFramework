// SPDX-License-Identifier: MPL-2.0
#include "fixture.hpp"
using namespace fixture;
namespace {
void manifest() {
    const auto text = pack(product("cape", mesh));
    auto p = parse(text, {});
    CHECK(p.items.size() == 1 && p.models.size() == 1);
    auto& x = p.items.front();
    CHECK(x.sku == 0xb91a826du && x.key() == "sample.dunes.cape");
    CHECK(x.fits.at(0) == "vf_sample_dunes_dune");
    CHECK(parse("\xef\xbb\xbf" + text, {}).items[0].sku == x.sku);
    CHECK(parse(replace(text, "539", "9999"), {}).items[0].sku == x.sku);
    CHECK(parse(replace(text, "Indigo", "Gold"), {}).items[0].sku == x.sku);
    CHECK(identity("sample.dunes", "cape_alt") != x.sku);
    CHECK(!safeName("aux") && !safeName("x ") && !safeName("nul") && !safeName("CON") && !safeName("com1"));
    CHECK(!safeName("9") && !safeName("..") && !safeNamespace("xx.y.z") && !safeNamespace("xx/yy.z") &&
          safeNamespace("aa.bc1"));
    CHECK(!safeEntry("-abc") && !safeEntry("con") && !safeEntry("a/b") && safeEntry("x-8765"));
    CHECK(parseId("FaCe0001") == 0xface0001u);
    for (const char* hex : {"ffffffff", "00000000", "ZZ000000", "123", "0x123456"})
        rejects([&] { parseId(hex); }, "");
    auto bad = [&](const std::string& data, const char* why) { rejects([&] { parse(data, {}); }, why); };
    CHECK(x.layer == Layer::automatic && describe(x).ends_with(" / layer auto"));
    CHECK(x.coverage == Coverage::useTemplate);
    auto cover = [](const std::string& data, const std::string& value = "\"preserve_torso\"") {
        return replace(data, "\"name\"", "\"coverage\":" + value + ",\"name\"");
    };
    CHECK(parse(cover(text, "\"template\""), {}).items[0].coverage == Coverage::useTemplate);
    const auto covered = parse(cover(text), {});
    const auto& sheer = covered.items[0];
    CHECK(sheer.coverage == Coverage::preserveTorso && sheer.sku == x.sku);
    CHECK(coverageIds(sheer) == std::array<Id, 2>{0x26eb0efau, 0xe8ce388eu});
    CHECK(describe(sheer).find("preserve_torso") != std::string::npos);
    CHECK(parse(cover(pack(product("cape", material))), {}).items[0].sku == x.sku);
    for (auto invalid : {"null", "true", "\"Template\"", "{}", "[]", "0", "\"hide_torso\""})
        bad(cover(text, invalid), "coverage");
    bad(cover(cover(text)), "duplicate field");
    for (auto wrong :
         {linked, external, std::string(R"({"type":"provider","module":"atelier","kit":"12345678"})")})
        bad(cover(pack(product("cape", wrong))), "preserve_torso");
    bad(cover(replace(text, "22222222", "DF709AA2")), "preserve_torso");
    bad(cover(replace(text, "\"name\"", "\"layer\":\"accessory\",\"name\"")), "preserve_torso");
    for (auto id : coverageIds(sheer)) {
        auto stock = parse(pack(product("other", external), "sample.other"), {});
        stock.items[0].sku = id;
        const auto conflict = resolve({stock, covered});
        CHECK(conflict.count() == 1 && conflict.packs[0].id == stock.id && conflict.errors.size() == 1);
        stock.items[0].sku = 42;
        stock.items[0].donor = id;
        const auto donor = resolve({covered, stock});
        CHECK(donor.count() == 1 && donor.packs[0].id == stock.id && donor.errors.size() == 1);
        bad(cover(replace(text, "22222222", code(id))), "coverage ID conflict");
    }
    for (auto role : layerNames) {
        const auto named = replace(text, "\"name\"", "\"layer\":\"" + std::string(role) + "\",\"name\"");
        const auto copy = parse(named, {}).items.front();
        CHECK(copy.layer == parseLayer(role) && copy.sku == x.sku);
        CHECK(describe(copy).ends_with(" / layer " + std::string(role)));
    }
    for (auto invalid : {"\"\"", "\"Top\"", "\"__proto__\"", "\"bra\"", "null", "0", "[]", "{}"})
        bad(replace(text, "\"name\"", std::string("\"layer\":") + invalid + ",\"name\""), "layer");
    bad(replace(text, "\"name\"", "\"layer\":\"top\",\"layer\":\"bottom\",\"name\""), "duplicate field");
    const auto crop = replace(text, "\"22222222\"", "\"2EE664F4\"");
    CHECK(describe(parse(crop, {}).items.front()).ends_with(" / layer top"));
    bad(replace(crop, "\"name\"", "\"layer\":\"under_bottom\",\"name\""), "clothing layer");
    bad(replace(crop, "\"22222222\"", "\"6C1C0671\""), "shop anchor");
    bad(std::string(65537, 'x'), "65536");
    bad("", "65536");
    bad("{", "JSON byte");
    bad(text + "{}", "JSON byte");
    bad("[]", "expected an object");
    bad(replace(text, "\"version\":1", "\"version\":2"), "version");
    bad(replace(text, "\"version\":1", "\"version\":1,\"version\":1"), "duplicate field");
    bad(replace(text, "\"actor\"", "\"execute\""), "unknown field");
    bad(replace(text, "\"lucia\"", "\"wrong\""), "actor");
    bad(replace(text, "Indigo", "\\u0000"), "control");
    bad(replace(text, "Indigo", std::string("\xc1\x98", 2)), "JSON byte");
    bad(replace(text, "Indigo", "Dune cape"), "must differ");
    bad(replace(text, "A0000001", "GG000001"), "supplier");
    bad(replace(text, "22222222", "B91A826D"), "collides");
    for (auto invalid : {"-1", "0", "1.5", "null", "1e3", "10000001", "\"4\"", "true"})
        bad(replace(text, "539", invalid), "price");
    for (auto invalid : {"aux", "../x", "..", "x:y", "dir/file", "Dune", "du.ne", "con", "x.zdd"})
        bad(replace(text, "\"dune\"", std::string("\"") + invalid + "\""), "model must");
    bad(replace(text, "\"all\":\"dune\"", "\"all\":\"dune\",\"11111111\":\"dune\""), "mixed");
    bad(replace(text, "\"all\":\"dune\"", "\"abcdefff\":\"dune\",\"ABCDEFFF\":\"dune\""), "duplicate fit");
    bad(replace(text, "\"model\"", "\"file\""), "unknown source");
    bad(replace(text, "\"fits\"", "\"kit\""), "unknown field");
    bad(pack(product("cape", replace(linked, "cape-cafef00d", "../entry"))), "Modmee");
    bad(pack(product("cape", replace(linked, "picture", "wrong"))), "appearance");
    bad(pack(product("cape", mesh) + "," + product("cape", mesh)), "duplicate item");
    std::string many;
    for (int i = 0; i < 25; i++)
        many += (i ? "," : "") + product("s" + std::to_string(i), mesh);
    bad(pack(many), "1 to 24");
    bad(pack(""), "1 to 24");
    CHECK(parse(pack(product("cape", tinted)), {}).items.at(0).donor == 0x11111111);
    for (auto invalid : {"00000000", "notakit", "22222222", "B91A826D"})
        bad(pack(product("cape", replace(tinted, "11111111", invalid))), "");
    auto a = p, b = p;
    b.id = "other.creator";
    CHECK(resolve({p, a}).packs.empty());
    b.models.clear();
    CHECK(resolve({p, b}).packs.empty());
    b.items[0].sku = 42;
    b.items[0].base = x.sku;
    CHECK(resolve({p, b}).packs.empty());
    b.items[0].base = 88;
    b.items[0].donor = x.sku;
    CHECK(resolve({p, b}).packs.empty());
    b.items[0].donor = 0;
    CHECK(resolve({p, b}).count() == 2);
    auto first = parse(pack(product("cape", mesh), "one_two.three"), {});
    auto second = parse(pack(product("cape", mesh), "one.two_three"), {});
    CHECK(resolve({first, second}).count() == 0);
    CHECK(resolve(std::vector<Pack>(65, p)).packs.empty());
    std::vector<Pack> all;
    for (int i = 0; i < 33; i++)
        all.push_back(parse(
            pack(product("a", material) + "," + product("b", material), "example.p" + std::to_string(i)),
            {}));
    CHECK(resolve(all).count() == 0);
    all.pop_back();
    CHECK(resolve(all).count() == 64);
}
void isolation() {
    const std::string provider = R"({"type":"provider","module":"atelier","kit":"BB11CC22"})";
    const auto a = parse(pack(product("a", provider) + "," + product("safe", material), "aa.pack"), {});
    auto b = parse(pack(product("b", provider) + "," + product("safe", material), "bb.pack"), {});
    CHECK(a.items[0].sku == 0xbb11cc22 && a.items[1].sku == identity("aa.pack", "safe"));
    for (auto input : {std::vector<Pack>{a, b}, std::vector<Pack>{b, a}}) {
        auto r = resolve(input);
        CHECK(r.count() == 2 && r.packs.size() == 2 && r.errors.size() == 2);
        for (auto& p : r.packs)
            CHECK(p.items[0].id == "safe");
    }
    b.items[0].sku = 0xdeadbeef;
    b.items[0].base = a.items[0].sku;
    auto mixed = resolve({a, b});
    CHECK(mixed.count() == 2 && mixed.errors.size() == 2);
    for (auto word : {"../atelier", "atelier.asi", "CON", "_invalid", "a/b", "mod mee"})
        rejects([&] { parse(pack(product("a", replace(provider, "atelier", word))), {}); }, "provider");
    rejects([&] { parse(pack(product("a", provider) + "," + product("a", mesh)), {}); }, "duplicate item");
    rejects([&] { parse(pack(product("a", replace(provider, "BB11CC22", "22222222"))), {}); }, "collides");
}
void files() {
    Workspace w;
    const auto packs = w.path / "packs", dir = packs / "sample.dunes";
    write(dir / "wardrobe.json", pack(product("cape", mesh)));
    rejects([&] { readPack(dir); }, "missing");
    auto folder = assets(dir);
    auto p = readPack(dir / "");
    CHECK(p.models.size() == 1 && p.items[0].source == Source::model);
    CHECK(scan(packs).count() == 1);
    auto zip = w.path / "test.zip";
    write(dir / "private.txt", "must not be included");
    CHECK(writeArchive(dir, zip) == 4);
    auto size = fs::file_size(zip);
    CHECK(size > 640);
    rejects([&] { writeArchive(dir, zip); }, "overwritten");
    CHECK(fs::file_size(zip) == size);
    rejects([&] { writeArchive(dir, w.path / "badfile.txt"); }, ".zip");
    write(packs / "other.pack" / "wardrobe.json", pack(product("cape", material)));
    write(packs / "_off" / "wardrobe.json", "invalid");
    write(packs / ".hidden" / "wardrobe.json", "invalid");
    auto lib = scan(packs);
    CHECK(lib.count() == 1 && lib.errors.size() == 1 && lib.errors[0].find("same name") != std::string::npos);
    const auto low = folder / "vf_sample_dunes_dune+lo.zdd";
    auto file = resource();
    for (unsigned i : {0u, 4u, 8u, 12u, 13u}) {
        auto bad = file;
        bad[i] ^= 1;
        write(low, bad);
        rejects([&] { readPack(dir); }, "");
    }
    write(low, resource("other_name"));
    rejects([&] { readPack(dir); }, "re-export");
    auto twice = file;
    twice.replace(60, 4, file.substr(32, 4));
    write(low, twice);
    rejects([&] { readPack(dir); }, "ambiguous");
    for (Id at : {32781u, 32782u, 32783u, 32784u, 32785u, 65546u}) {
        write(low, resource("vf_sample_dunes_dune", 65536, at));
        CHECK(readPack(dir).models.begin()->second.files[2].nameAt == at);
    }
    write(low, file + " ");
    rejects([&] { readPack(dir); }, "sizes");
    write(low, "1234");
    rejects([&] { readPack(dir); }, "size");
    fs::remove(low);
    rejects([&] { readPack(dir); }, "+lo");
    std::error_code ec;
    fs::create_symlink(folder / "vf_sample_dunes_dune.zdd", low, ec);
    if (!ec) {
        rejects([&] { readPack(dir); }, "redirected");
        fs::remove(low);
    }
    write(low, file);
    write(w.path / "null", std::string("abc\0def", 7));
    rejects([&] { readText(w.path / "null"); }, "NUL");
    const auto& m = p.models.begin()->second;
    FakeStream f;
    Models registered;
    const Resource id = registered.load(m, f);
    CHECK(id && registered.load(m, f) == id && f.binds == 3 && f.adds == 3 && f.lookups == 9);
    auto& x = p.items.front();
    CHECK(resolveFits(x, {normalFit, 3, 7}, registered.ids()).at(3) == id);
    rejects([&] { resolveFits(x, {normalFit, normalFit}, registered.ids()); }, "duplicate");
    rejects([&] { resolveFits(x, {normalFit}, {}); }, "unavailable");
    x.fits = {{normalFit, m.stem}, {3, m.stem}};
    rejects([&] { resolveFits(x, {normalFit, 3, 4}, registered.ids()); }, "count");
    rejects([&] { resolveFits(x, {normalFit, 9}, registered.ids()); }, "missing");
    CHECK(resolveFits(x, {3, normalFit}, registered.ids()).at(3) == id);
    using F = FakeStream::Problem;
    for (auto mode : {F::firstTaken, F::lateTaken, F::wrongKey, F::duplicateName, F::duplicateSlot,
                      F::badToken, F::missing, F::wrongType, F::notResource, F::refused}) {
        FakeStream stream;
        stream.problem = mode;
        Models pool;
        rejects([&] { pool.load(m, stream); }, "");
        CHECK(pool.ids().empty());
        auto n = stream.adds;
        if (mode == F::firstTaken || mode == F::lateTaken || mode == F::wrongType || mode == F::duplicateName)
            CHECK(n == 0);
        rejects([&] { pool.load(m, stream); }, "previously refused");
        CHECK(stream.adds == n);
    }
}
void modmee() {
    Workspace w;
    auto x = parse(pack(product("cape", linked)), {}).items[0];
    const auto dir = library(w.path);
    checkModmeeSettings(w.path);
    write(w.path / "modmee.ini", "[garments]\ngame_wardrobe_back=1\nGame_Wardrobe = 1 ; yes\n");
    rejects([&] { checkModmeeSettings(w.path); }, "independently");
    std::string utf16 = "\xff\xfe";
    for (char c : std::string("game_wardrobe=1")) {
        utf16 += c;
        utf16 += '\0';
    }
    write(w.path / "modmee.ini", utf16);
    rejects([&] { checkModmeeSettings(w.path); }, "independently");
    write(w.path / "modmee.ini", "game_wardrobe=0\n");
    checkModmeeSettings(w.path);
    auto original = readText(dir / "entry.txt");
    CHECK(listModmee(w.path).size() == 2);
    const auto pic = readModmee(w.path, x);
    CHECK(pic.kit == "modmee_imp_sand34_f" && pic.key == joaat(pic.kit));
    x.picture = false;
    CHECK(readModmee(w.path, x).kit == "modmee_imp_sand33_f");
    CHECK(readText(dir / "entry.txt") == original);
    x.actor = Actor::jason;
    rejects([&] { readModmee(w.path, x); }, "missing");
    library(w.path, x.actor);
    CHECK(readModmee(w.path, x).kit == "modmee_imp_sand33_m");
    x.actor = Actor::lucia;
    x.picture = true;
    const auto plan = dir / "additem-sand34" / "additem.txt";
    const auto data = readText(plan);
    const auto meta = dir / "additem-sand34" / "manifest.txt";
    const auto originalIndex = readText(meta);
    write(meta, replace(originalIndex, "\"bytes\":160", "\"bytes\":161"));
    rejects([&] { readModmee(w.path, x); }, "metadata");
    write(meta, originalIndex);
    write(plan, replace(data, "+hi.zdd", "-hi.zdd"));
    rejects([&] { readModmee(w.path, x); }, "LOD");
    write(plan, replace(data, "item f", "item m"));
    rejects([&] { readModmee(w.path, x); }, "marker");
    write(plan, replace(data, "sex 2", "sex 1"));
    rejects([&] { readModmee(w.path, x); }, "target");
    write(plan, replace(data, code(pic.key), "FF000003"));
    rejects([&] { readModmee(w.path, x); }, "disagree");
    write(plan, data + "sex 2\n");
    rejects([&] { readModmee(w.path, x); }, "target");
    write(plan, data);
    write(dir / "entry.txt", original + "lead lucia\n");
    rejects([&] { readModmee(w.path, x); }, "trailing");
    write(dir / "entry.txt", replace(original, "lead lucia", "lead jason"));
    rejects([&] { readModmee(w.path, x); }, "mismatch");
    write(dir / "entry.txt", replace(original, "picture_kit", "missing"));
    rejects([&] { readModmee(w.path, x); }, "missing");
    write(dir / "entry.txt", original);
    fs::remove(plan);
    rejects([&] { readModmee(w.path, x); }, "missing");
    x.picture = false;
    CHECK(readModmee(w.path, x).key != pic.key);
}
struct Script : Host {
    int stages = 0, publishes = 0, checksMade = 0, stops = 0;
    bool fault = false;
    Verdict stage(const Item&) override {
        return ++stages == 1 ? Verdict::later("not ready") : Verdict::ok();
    }
    Verdict publish(const Item&) override {
        ++publishes;
        if (fault) throw Error("busy");
        return Verdict::ok();
    }
    Verdict check(const Item&) override {
        return ++checksMade == 1 ? Verdict::ok() : Verdict::later("unloaded");
    }
    void withdraw(const Item&) noexcept override { ++stops; }
};
void lifecycle() {
    Item x{};
    Registration reg;
    Script h;
    reg.tick(h, x);
    CHECK(reg.state().phase == Phase::waiting && reg.state().attempts == 1);
    reg.tick(h, x);
    CHECK(reg.state().phase == Phase::staged && reg.state().attempts == 0);
    reg.tick(h, x);
    CHECK(reg.state().phase == Phase::listed && h.stops == 0);
    reg.tick(h, x);
    reg.tick(h, x);
    CHECK(reg.state().phase == Phase::failed && h.stops == 1 && h.publishes == 1);
    reg.tick(h, x);
    reg.stop(h, x);
    CHECK(h.stops == 1 && h.checksMade == 2);
    Registration timeout;
    Script cold;
    timeout.tick(cold, x, 1);
    CHECK(cold.stops == 1 && cold.publishes == 0);
    Registration fault;
    Script errors;
    errors.fault = true;
    for (int i = 0; i < 4; i++)
        fault.tick(errors, x);
    CHECK(errors.stops == 1 && fault.state().reason == "busy");
}
} // namespace
int main() {
    try {
        manifest();
        isolation();
        files();
        modmee();
        lifecycle();
        std::cout << "core: " << checks << " checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
