// SPDX-License-Identifier: MPL-2.0
#include "retail_fixture.hpp"
#include "ownership.hpp"
#include "native_api.hpp"
#include <native_text.hpp>
namespace {
using namespace mock;
using namespace vf::native;
using namespace vise::core;

// The real native dispatcher and service registry talk to a synthetic
// catalog. No game code, executable test pages or real saves are involved.
struct LocalServices {
    Sim& sim;
    NativeRegistry registry;
    vise_host_api_v1 api{};
    struct Slot {
        Sim* sim;
        Q key;
        unsigned used;
    };
    std::array<Slot, 6> slots{};
    static vise_status_t pass(void* user, NativeCallContext& call) noexcept {
        auto& slot = *static_cast<Slot*>(user);
        try {
            vise_native_ctx_v1 ctx{};
            ctx.size = sizeof ctx;
            ctx.arg_count = call.arg_count;
            for (U i = 0; i < ctx.arg_count; ++i)
                ctx.args[i] = call.arg_u64(i);
            auto& host = slot.sim->api;
            ++slot.used;
            auto status = host.invoke_native(host.ctx, slot.key, &ctx);
            if (status == VISE_OK && ctx.return_count) call.set_return_u64(ctx.returns[0]);
            return status;
        } catch (...) {
            return VISE_ERR_INTERNAL;
        }
    }
    explicit LocalServices(Sim& s) : sim(s) {
        unsigned index = 0;
        for (Q hash : {kitLoaded, itemAdd, priceSet, setLike, preload, priceClear}) {
            auto& slot = slots[index++];
            slot = {&s, hash, 0};
            CHECK(registry.register_native(hash, pass, &slot) == VISE_OK);
        }
        api.ctx = this;
        api.log = [](void* context, vise_log_level_t level, vise_str_view_t message) {
            auto& original = static_cast<LocalServices*>(context)->sim.api;
            original.log(original.ctx, level, message);
        };
        api.invoke_native = [](void* context, Q key, vise_native_ctx_v1* in) {
            auto& self = *static_cast<LocalServices*>(context);
            return route(self.registry, self, key, in);
        };
        s.h.api = &api;
    }
    ~LocalServices() { sim.h.api = &sim.api; }
    bool layer(U key, U& value) const {
        Book book{};
        Kit data{};
        if (!book.refresh(sim.base) || !book.read(key, data)) return false;
        value = data.rec.layer;
        return true;
    }
    bool listed(U key, U supplier, U node, U& result) const {
        vise_native_ctx_v1 call{};
        call.size = sizeof call;
        call.arg_count = 5;
        call.args[0] = key;
        call.args[2] = supplier;
        call.args[3] = node;
        if (sim.api.invoke_native(sim.api.ctx, sourceCheck, &call) != VISE_OK) return false;
        result = U(call.returns[0]);
        return true;
    }
};
void registration() {
    Workspace w;
    const auto dir = w.path / "plugins" / "ViceFramework" / "packs" / "sample.dunes";
    assets(dir);
    write(dir / "wardrobe.json", pack(product("dune", mesh) + "," + product("newcut", material) + "," +
                                      product("link", linked) + "," + product("other", external)));
    Preload previous{};
    previous.mapped[0xdeadbeef] = 0x1234;
    previous.forced.insert(0xdeadbeef);
    auto library = scan(dir.parent_path());
    CHECK(library.count() == 4);
    RestorePolicy policy;
    auto handedOff =
        parse(pack(product("supply", R"({"type":"provider","kit":"DEADBEEF","module":"atelier"})")), {});
    Library privateOnly{{handedOff}, {}};
    policy.select(privateOnly, previous);
    CHECK(!privateOnly.count() && !policy.allowed(0xdeadbeef, 0x1234) && privateOnly.errors.size() == 1);
    policy.select(library, previous);
    CHECK(library.count() == 3 && library.errors.size() == 1 && policy.products.empty());
    const auto p = library.packs.at(0);
    CHECK(!policy.allowed(0xdeadbeef, 0x1234));
    for (auto& x : p.items)
        CHECK(x.source != Source::modmee);
    {
        Sim s(w.path / "plugins");
        write(s.recordPath(), "DEADBEEF 00001234\nKIT DEADBEEF\n");
        LocalServices host(s);
        for (size_t i = 0; i < p.items.size(); ++i) {
            mock::Product product(s, p, i, {});
            product.listed();
            product.tick();
            s.verify(product.x);
            product.stop();
            s.absent(product.x.sku);
        }
        CHECK(s.inserts() == 3 && s.registers() == 3 && s.preloads() == 3 && s.stream.adds == 3);
        CHECK(!s.unknown);
        for (size_t i = 0; i < 5; ++i)
            CHECK(host.slots[i].used >= 3);
        CHECK(!host.slots[5].used);
        s.verifyOriginals();
        previous = Preload::read(s.recordPath());
        CHECK(previous.forced.count(0xdeadbeef) && previous.mapped.size() == 4);
        CHECK(previous.mapped.at(0xdeadbeef) == 0x1234);
        CHECK(route(host.registry, host, kitLayer, nullptr) == VISE_ERR_INVALID_ARG);
        vise_native_ctx_v1 malformed{};
        CHECK(route(host.registry, host, kitLoaded, &malformed) == VISE_ERR_INVALID_ARG);
        malformed.size = sizeof malformed;
        malformed.return_count = 1;
        CHECK(route(host.registry, host, 0xf00d, &malformed) == VISE_ERR_NOT_SUPPORTED &&
              !malformed.return_count);
        CHECK(answer(s.h, sourceCheck, {cut, 1, shopKey, 0, 0}) == failure);
        CHECK(answer(s.h, kitLayer, {UINT64_MAX}) == failure);
        CHECK(answer(s.h, kitLayer, {cut, cut}) == failure);
        CHECK(answer(s.h, priceSet, {cut, 10000001, cut}) == failure);
        CHECK(answer(s.h, preload, {cut, 0}) == failure);
        CHECK(answer(s.h, kitLoaded, {0}) == failure);
        CHECK(!s.unknown);
    }
    auto again = scan(dir.parent_path());
    policy.select(again, previous);
    CHECK(again.count() == 3 && policy.products.size() == 3 && !policy.allowed(0xdeadbeef, 0x1234));
    for (auto& x : p.items) {
        CHECK(policy.allowed(x.sku, x.base));
        CHECK(!policy.allowed(x.sku, 0x1234));
    }
    // Same data directory and ID after switching from native to VISE.
    Sim switched(w.path / "plugins");
    for (size_t i = 0; i < p.items.size(); ++i) {
        mock::Product product(switched, p, i);
        product.listed();
        switched.verify(product.x);
        product.stop();
    }
    CHECK(switched.preloads() == 0 && Preload::read(switched.recordPath()) == previous);
    previous.forced.insert(p.items[0].sku);
    previous.mapped[p.items[1].sku] = 0x1234;
    policy.select(again, previous);
    CHECK(again.count() == 1 && policy.products.size() == 1 && again.errors.size() == 3);
    Sim failed(w.path / "bad" / "plugins");
    failed.fault = Fault::menuOnly;
    LocalServices host(failed);
    mock::Product blocked(failed, p, 0, {});
    blocked.run();
    CHECK(blocked.phase() == Phase::failed && host.slots[5].used == 1);
    failed.absent(blocked.x.sku);
    failed.verifyOriginals();
}
void labels() {
    auto& table = text::TextHook::instance();
    auto reserved = [](U key) { return key == text::label_hash_first; };
    U first = 0, second = 0, third = 0;
    CHECK(table.acquire("Test garment", reserved, first) == text::AcquireResult::ok);
    CHECK(first && first != text::label_hash_first);
    CHECK(table.acquire("Test garment", reserved, second) == text::AcquireResult::ok && second == first);
    CHECK(table.acquire("Midnight", reserved, third) == text::AcquireResult::ok && third != first);
    auto* entry = static_cast<text::TextEntry*>(table.lookup(first));
    CHECK(entry && std::string(entry->text.load()) == "Test garment");
    CHECK(table.release(first) && table.lookup(second) == entry);
    CHECK(table.release(second) && !table.lookup(first));
    CHECK(table.release(third) && !table.lookup(third));
}
void gates() {
    Owner a, b;
    CHECK(a.claim() && !a.claim() && !b.claim());
    a.release();
    CHECK(b.claim());
    CHECK(!supported(0) && !supported(0xdeadbeef) && !supported(UINTPTR_MAX));
    alignas(4096) B image[4096]{};
    auto base = P(image);
    CHECK(!supported(base));
    IMAGE_DOS_HEADER dos{};
    dos.e_magic = IMAGE_DOS_SIGNATURE;
    dos.e_lfanew = 128;
    IMAGE_NT_HEADERS64 nt{};
    nt.Signature = IMAGE_NT_SIGNATURE;
    nt.FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    nt.FileHeader.TimeDateStamp = stamp;
    nt.OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt.OptionalHeader.SizeOfImage = imageSize;
    put(image, 0, dos);
    put(image, 128, nt);
    CHECK(supported(base));
    nt.FileHeader.TimeDateStamp++;
    put(image, 128, nt);
    CHECK(!supported(base));
    alignas(8) B frames[112]{}, thread[80]{};
    CHECK(!frameReady(0) && !frameReady(P(thread)));
    put(thread, 0x40, P(frames));
    put(thread, 0x48, P(frames) + 56);
    CHECK(frameReady(P(thread)));
    put(thread, 0x48, P(frames) + 55);
    CHECK(!frameReady(P(thread)));
    put(thread, 0x48, P(frames) - 56);
    CHECK(!frameReady(P(thread)));
}
void loadDll(const fs::path& binary) {
    for (int test = 0; test < 9; ++test) {
        Workspace w;
        auto mods = w.path / "mods";
        fs::create_directory(mods);
        auto copy = mods / "ViceFramework.dll";
        fs::copy_file(binary, copy);
        auto config = w.path / "plugins" / "ViceFramework" / "packs" / "sample.dunes" / "wardrobe.json";
        auto mapping = w.path / "vise_item_preload.txt";
        std::string expected;
        Owner occupied;
        switch (test) {
        case 0:
            expected = "no eligible products";
            break;
        case 1:
            write(config, "{}");
            expected = "skipped";
            break;
        case 2:
            write(config, pack(product("imported", linked)));
            expected = "needs the VISE adapter";
            break;
        case 3:
            write(config, pack(product("indigo", material)));
            expected = "unsupported image";
            break;
        case 4:
            write(w.path / "vise_core.dll", "marker");
            write(w.path / "xinput1_4.dll", "marker");
            expected = "VISE detected";
            break;
        case 5:
            CHECK(occupied.claim());
            expected = "another adapter";
            break;
        case 6:
            write(config, pack(product("indigo", material)));
            write(mapping, "malformed row\n");
            expected = "standalone skipped";
            break;
        case 7: {
            // An unsupported provider cannot reserve the local garment's ID.
            write(config, pack(product("indigo", material)));
            auto provider = replace(R"({"type":"provider","kit":"12345678","module":"atelier"})", "12345678",
                                    code(identity("sample.dunes", "indigo")));
            write(config.parent_path().parent_path() / "atelier.other/wardrobe.json",
                  pack(product("supply", provider), "atelier.other"));
            expected = "unsupported image";
            break;
        }
        case 8:
            // Ineligible Modmee entries must not exhaust the product budget.
            write(config, pack(product("indigo", material)));
            for (int i = 0; i < 3; ++i) {
                const auto space = "atelier.pack" + std::to_string(i);
                std::string products;
                for (int j = 0; j < 22; ++j) {
                    if (j) products += ",";
                    products += product("link" + std::to_string(j), linked);
                }
                write(config.parent_path().parent_path() / space / "wardrobe.json", pack(products, space));
            }
            expected = "unsupported image";
            break;
        }
        auto handle = LoadLibraryW(copy.c_str());
        CHECK(handle);
        if (test == 0) checkLayerExports(handle);
        using Init = int (*)(uintptr_t, uint32_t);
        auto init = std::bit_cast<Init>(GetProcAddress(handle, "bbc_mod_init"));
        CHECK(init && !GetProcAddress(handle, "vise_plugin_init"));
        CHECK(init(0, 0) == 0);
        auto log = readText(mods / "ViceFramework.log");
        CHECK(log.find(expected) != log.npos && log.find("standalone ready") == log.npos);
        CHECK(init(0, 0) == 0 && readText(mods / "ViceFramework.log") == log);
        CHECK(FreeLibrary(handle));
        if (test == 6)
            CHECK(readText(mapping) == "malformed row\n");
        else
            CHECK(!fs::exists(mapping));
    }
}
} // namespace
int wmain(int argc, wchar_t** argv) {
    try {
        CHECK(argc == 2);
        gates();
        labels();
        registration();
        loadDll(argv[1]);
        std::cout << "standalone: " << fixture::checks << " checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
