// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "vise_host.hpp"
#include "fixture.hpp"
#include <memory>
#include <bit>
namespace mock {
using namespace vf;
using namespace vf::win;
// Use the C ABI exactly as a wardrobe host would, in both Windows binaries.
inline void checkLayerExports(HMODULE module) {
    auto lookup = std::bit_cast<vf_layer_lookup_fn_v1>(GetProcAddress(module, "vf_layer_lookup_v1"));
    auto plan = std::bit_cast<vf_layer_plan_fn_v1>(GetProcAddress(module, "vf_layer_plan_v1"));
    CHECK(plan && lookup);
    vf_layer_profile_v1 profile{91, 1, 200};
    CHECK(!lookup(200, &profile) && !profile.abi && !profile.item);
    CHECK(!lookup(200, nullptr));

    vf_wardrobe_request_v1 q{};
    vf_wardrobe_plan_v1 p{};
    q.abi = VF_LAYER_ABI;
    q.before_count = q.incoming_count = 1;
    q.before[0] = {200, 30, 2, 55, VF_LAYER_INNER_TOP, 1, 0, 1};
    q.incoming[0] = {300, 31, 3, 56, VF_LAYER_TOP, 2, 0, 1};
    CHECK(plan(&q, &p) == VF_LAYER_CHANGE && p.abi == VF_LAYER_ABI && p.count == 1);
    CHECK(p.edits[0].add_item == 200 && p.edits[0].add_fit == 30 && p.edits[0].slot == 2);
    // The identical two snapshots represent a different action when the
    // player explicitly deselects the first row and the game sends history.
    q.action = VF_LAYER_REMOVE;
    q.selected = 200;
    CHECK(plan(&q, &p) == VF_LAYER_CHANGE && p.count == 1);
    CHECK(p.edits[0].remove_item == 300 && p.edits[0].remove_fit == 31 && !p.edits[0].add_item);
    CHECK(plan(nullptr, &p) == VF_LAYER_REJECT && !p.abi && !p.count && !p.edits[0].remove_item);
    CHECK(plan(&q, nullptr) == VF_LAYER_REJECT);
    q.abi++;
    CHECK(plan(&q, &p) == VF_LAYER_REJECT && !p.abi && !p.count);
}

using namespace fixture;
struct Menu {
    U key;
    U tag;
    Q one, two;
};
struct Node {
    U key;
    B pad[20];
    Span children, list;
};
struct Set {
    U key, pad;
    Span children, list;
};
struct Rule {
    U key, pad;
    Span yes, no;
};
struct DB {
    B pad[16];
    Span sets, base, rules;
};
struct Heading {
    U kind, pad;
    Span labels;
};
struct UiRow {
    U key;
    B pad[12];
    Span labels, icons;
};
struct ItemMgr {
    B pad[0x58];
    Span known;
    B rest[0xa8];
    Span words;
};
struct Price {
    U item;
    B pad[20];
    Span variants;
};
struct Money {
    U key, amount;
};
struct Option {
    B pad[16];
    Span curr;
    Span flags;
};
struct Budget {
    B pad[48];
    Span costs;
};
template <class T> Span list(T* p, W n) {
    return {P(p), n, n, 0};
}
template <class T> void put(void* data, size_t off, const T& a) {
    memcpy(static_cast<B*>(data) + off, &a, sizeof a);
}
static_assert(offsetof(ItemMgr, words) == 0x110 && sizeof(Option) == 48 && sizeof(Price) == 40);

inline constexpr U cloth = 0x11111111, cut = 0x22222222, artist = 0x33333333, testLayer = 0x84842134;
inline constexpr U shopKey = 0xa0000001, rackKey = 0xcc000001;
inline constexpr U picture = joaat("modmee_imp_sand34_f");
inline constexpr U currency = 0x7c407083u;
enum class Fault {
    ok,
    build,
    insert,
    alias,
    aliasMap,
    aliasObject,
    badCopy,
    aliasUi,
    ui,
    shortUi,
    price,
    noCost,
    noLabels,
    clone,
    offer,
    menuOnly,
    badReadback,
    noPreload,
    noLiveKit,
    noKitMapping,
    changedPreload,
    allocate,
    global,
    duplicate,
    wrongPreset
};
struct Tag {
    Q key;
    P object;
};
struct Label {
    U fieldValues[2]{};
    Heading labels[2]{};
    void set(U a, U b) {
        fieldValues[0] = a;
        fieldValues[1] = b;
        labels[0] = {labelA, 0, list(&fieldValues[0], 1)};
        labels[1] = {labelB, 0, list(&fieldValues[1], 1)};
    }
};
class Sim {
    // All pointers belong to this process. The fixture reserves address
    // space for the table offsets and commits only four data pages.
    B* image_ = nullptr;
    B catalog_[48]{}, group_[208]{};
    std::vector<std::unique_ptr<B[]>> storage_;
    std::vector<UiRow> ui_;
    std::vector<Price> prices_;
    std::map<U, Option> options_;
    std::map<U, Money> money_;
    std::map<U, Label> names_;
    B known_[208]{};
    Node *rptr_ = &retail, *hptr_ = &home;
    Menu stock_[2] = {{cloth, 10, 1, 1}, {cut, 90, 1, 1}}, owned_[2] = {{cloth, 20, 1, 1}, {cut, 210, 1, 1}};
    Pair first_[3] = {{0xaa0bc8d2, 99}, {cut, 12}, {0x77777777, 7}}, other_[2] = {{0x234, 10}, {cloth, 3}};
    ItemMgr mgr_{};
    Budget budget_{};
    std::set<U> unavailable_;
    std::map<U, U> copies_;
    std::set<U> liveKits_;
    U bindings_ = 0;
    std::map<U, std::string> texts_;
    U namesGiven_ = 0, insertions_ = 0, preloads_ = 0, costs_ = 0, clones_ = 0;
    template <class Row> static void order(std::vector<Row>& rows) {
        std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return field<U>(&a) < field<U>(&b); });
    }
    void cost(U id, U amount) {
        if (!money_.count(id)) {
            money_[id] = {currency, amount};
            options_[id].curr = list(&money_[id], 1);
            prices_.push_back({id, {}, list(&options_[id], 1)});
            order(prices_);
            budget_.costs = list(prices_.data(), W(prices_.size()));
        } else
            money_[id].amount = amount;
    }
    void label(U id, U a, U b) {
        if (names_.count(id)) return;
        auto& m = names_[id];
        m.set(a, b);
        if (fault == Fault::aliasUi) m.labels[1].labels = names_[cut].labels[1].labels;
        ui_.push_back({id, {}, list(m.labels, 2), {}});
        order(ui_);
        mgr_.words = list(ui_.data(), W(ui_.size()));
    }
    bool addMenu(Node& node, U sku, U anchor) {
        auto old = reinterpret_cast<Menu*>(node.list.list);
        W n = node.list.count;
        auto* next = static_cast<Menu*>(allocate((size_t(n) + 1) * sizeof(Menu)));
        if (!next) return false;
        U w = 0;
        for (W j = 0; j < n; ++j) {
            next[w++] = old[j];
            if (old[j].key == anchor) next[w++] = {sku, old[j].tag, 0, 0};
        }
        if (w != n + 1u) return false;
        node.list = list(next, W(w));
        return true;
    }
    vise_status_t native(Q hash, vise_native_ctx_v1* c) {
        const U key = U(c->args[0]), arg = U(c->args[1]), last = U(c->args[2]);
        auto ret = [&](U a) {
            c->returns[0] = a;
            c->return_count = 1;
            return VISE_OK;
        };
        if (hash == kitLoaded) return ret(find(key) && !unavailable_.count(key));
        if (hash == kitLayer) return ret(find(key) ? find(key)->layer : 0);
        if (hash == sourceCheck) {
            CHECK(c->arg_count == 5 && arg == 0);
            if (fault == Fault::global && !last && home.list.count > 2) return ret(1);
            if (fault == Fault::offer && key != cut && key != cloth) return ret(0);
            for (const auto& r : rules)
                if (last == r.key && contains(r.yes, key, sizeof(Pair))) return ret(1);
            return ret(0);
        }
        CHECK(key != cut && key != cloth && key != artist && key != picture);
        if (hash == itemAdd) {
            ++clones_;
            CHECK(find(key) && arg == cut);
            if (fault == Fault::clone) return ret(0);
            copies_[key] = arg;
            if (fault != Fault::noLabels) label(key, 0x33, 0x44);
            return ret(1);
        }
        if (hash == priceSet) {
            CHECK(copies_.count(key) && last == cut);
            ++costs_;
            if (fault == Fault::price) return ret(4);
            if (fault != Fault::noCost) cost(key, arg);
            return ret(1);
        }
        if (hash == priceClear) {
            if (money_.count(key)) money_[key].amount = 0;
            return ret(1);
        }
        if (hash == setLike) {
            CHECK(copies_.count(key) && arg == cut && cash(base, key) > 0);
            if (!addMenu(retail, key, cut)) return ret(0);
            if (fault == Fault::menuOnly) return ret(1);
            if (!addMenu(home, key, cut)) return ret(1);
            if (fault == Fault::badReadback) money_[key].amount++;
            return ret(2);
        }
        if (hash == itemOwnKit) {
            CHECK(copies_.count(key) && c->arg_count == 1);
            ++bindings_;
            if (fault == Fault::noLiveKit) return ret(0);
            liveKits_.insert(key);
            const auto file = recordPath();
            const auto rows = Preload::read(file);
            if (fault == Fault::changedPreload) {
                write(file, readText(file) + "ABCD0012 12345678\n");
                return ret(0);
            }
            // A successful binding can still leave the file unchanged if
            // the item is not listed or the VISE write fails.
            if (rows.mapped.count(key) && !rows.forced.count(key) && fault != Fault::noKitMapping)
                write(file, readText(file) + "KIT " + code(key) + "\n");
            return ret(1);
        }
        if (hash == preload) {
            CHECK(copies_.count(key) && (arg == cut || arg == 0));
            ++preloads_;
            if (fault == Fault::noPreload) return ret(0);
            auto f = recordPath();
            auto rows = Preload::read(f);
            if (arg) {
                rows.mapped[key] = arg;
            } else {
                rows.mapped.erase(key);
                rows.forced.erase(key);
            }
            std::string data;
            for (auto& [id, t] : rows.mapped)
                data += code(id) + " " + code(t) + "\n";
            for (U id : rows.forced)
                data += "KIT " + code(id) + "\n";
            write(f, data);
            return ret(1);
        }
        ++unknown;
        return VISE_ERR_NOT_FOUND;
    }

  public:
    fs::path plugins;
    P base = 0;
    U count = 0, unknown = 0;
    Record entries[16]{};
    Part states[16][3]{};
    Tag maps[16][3]{};
    Q objects[16][3]{};
    Node retail{rackKey, {}, {}, list(stock_, 2)}, home{0x1100, {}, {}, list(owned_, 2)};
    Set sets[4] = {{clothM, 0, {}, {}},
                   {clothF, 0, list(&rptr_, 1), {}},
                   {closetM, 0, {}, {}},
                   {closetF, 0, list(&hptr_, 1), {}}};
    Rule rules[2] = {{shopKey, 0, list(first_, 3), {}}, {0xb0000002, 0, list(other_, 2), {}}};
    DB shops{};
    vise_host_api_v1 api{};
    Bridge h{};
    vise_tick_fn turn = nullptr;
    bool validImage = false, script = true;
    Fault fault = Fault::ok;
    std::function<void(U)> afterCopy;
    std::string logs;
    FakeStream stream;
    Models models;
    explicit Sim(fs::path p) : plugins(std::move(p)) {
        image_ = static_cast<B*>(VirtualAlloc(nullptr, imageSize, MEM_RESERVE, PAGE_NOACCESS));
        CHECK(image_);
        for (U addr : {items, shopRva, funds, catalogs})
            CHECK(VirtualAlloc(image_ + (addr & ~4095u), 4096, MEM_COMMIT, PAGE_READWRITE));
        base = P(image_);
        memset(group_, 0x80, 16);
        put(image_, catalogs, P(catalog_));
        put(catalog_, 16, P(entries));
        put(catalog_, 24, U(1));
        put(catalog_, 32, P(group_));
        catalog_[40] = 1;
        add(cloth, 0, 65, 21);
        add(cut, 0x44444444, 77, 0);
        add(0x44444444, 0, 22, 91);
        add(artist, 0, 53, 1001);
        auto& a = states[2][1];
        a.assetCount = a.assetMax = 1;
        a.assets = P(&maps[2][1]);
        maps[2][1] = {0x77, P(&objects[2][1])};
        put(image_, items, P(&mgr_));
        put(image_, shopRva, P(&shops));
        put(image_, funds, P(&budget_));
        put(known_, 0, cloth);
        put(known_, 48, cloth);
        put(known_, 104, cut);
        put(known_, 152, cut);
        shops.sets = list(sets, 4);
        shops.rules = list(rules, 2);
        mgr_.known = list(known_, 2);
        label(cloth, 0x11, 0x22);
        label(cut, 0x33, 0x44);
        cost(cloth, 300);
        cost(cut, 400);
        api.size = sizeof api;
        api.abi_major = VISE_ABI_MAJOR;
        api.abi_minor = VISE_ABI_MINOR;
        api.ctx = this;
        api.log = [](void* context, vise_log_level_t, vise_str_view_t v) {
            auto& text = static_cast<Sim*>(context)->logs;
            text.append(v.data, v.len);
            text += '\n';
        };
        api.invoke_native = [](void* context, Q hash, vise_native_ctx_v1* call) {
            return static_cast<Sim*>(context)->native(hash, call);
        };
        api.register_tick = [](void* c, vise_tick_fn f, void*, vise_handle_t* out) {
            static_cast<Sim*>(c)->turn = f;
            *out = {1, 1};
            return VISE_OK;
        };
        api.unregister_tick = [](void* c, vise_handle_t) {
            static_cast<Sim*>(c)->turn = nullptr;
            return VISE_OK;
        };
        api.query_capability = [](void* c, vise_str_view_t n, int32_t* yes) {
            *yes = static_cast<Sim*>(c)->script && n.len == 11 && !memcmp(n.data, "script_tick", 11);
            return VISE_OK;
        };
        api.target_image = [](void* c, vise_target_image_info_v1* i) {
            auto* s = static_cast<Sim*>(c);
            *i = {sizeof *i, s->validImage ? stamp : 0, s->base, imageSize, view("1.0.2.1")};
            return VISE_OK;
        };
        h.api = &api;
        h.base = base;
    }
    Sim(const Sim&) = delete;
    ~Sim() {
        if (image_) VirtualFree(image_, 0, MEM_RELEASE);
    }
    void add(U id, U parent, U preset, Q model) {
        CHECK(count < 16 && !find(id));
        auto idx = count++;
        auto& e = entries[idx];
        e.id = id;
        e.parent = parent;
        e.preset = preset;
        e.layer = testLayer;
        e.palette = preset + 900;
        e.tint[0] = B(preset & 127);
        if (model) {
            e.n = e.limit = 2;
            e.parts = P(&states[idx][0]);
            for (U k = 0; k < 2; k++) {
                auto& s = states[idx][k];
                s.state = k ? 5 : baseState;
                s.drawable = model + k;
                s.colour = 100 + idx;
                s.normal = 200 + idx;
                s.material = 300 + idx;
            }
        }
        group_[idx] = B(id & 127);
        put(group_, 16 + 12 * idx, id);
        put(group_, 20 + 12 * idx, idx);
        put(group_, 24 + 12 * idx, W(1));
        put(catalog_, 12, count);
    }
    bool verified() const { return fault != Fault::build; }
    Record* find(U id) {
        for (U j = 0; j < count; ++j)
            if (entries[j].id == id) return entries + j;
        return nullptr;
    }
    bool insert(const Record& r) {
        if (fault == Fault::insert) return false;
        ++insertions_;
        const U idx = count;
        add(r.id, r.parent, r.preset, 13);
        entries[idx] = r;
        if (fault != Fault::alias) {
            CHECK(r.n && r.n <= 3);
            entries[idx].parts = P(states[idx]);
            memcpy(states[idx], reinterpret_cast<const void*>(r.parts), r.n * stride);
            for (U j = 0; j < r.n; j++) {
                auto& f = states[idx][j];
                f.aux = f.assetCount ? 0x4ab07200ull : 1ull;
                if (!f.assetCount) continue;
                maps[idx][j] = peek<Tag>(f.assets);
                if (fault != Fault::aliasObject) maps[idx][j].object = P(&objects[idx][j]);
                if (fault != Fault::aliasMap) f.assets = P(&maps[idx][j]);
            }
        }
        if (fault == Fault::badCopy) ++states[idx][0].material;
        if (fault == Fault::wrongPreset) ++entries[idx].preset;
        if (afterCopy) afterCopy(idx);
        return true;
    }
    void* allocate(size_t n) {
        if (fault == Fault::allocate) return nullptr;
        storage_.push_back(std::make_unique<B[]>(n));
        return storage_.back().get();
    }
    bool gameUI(vise_gameui_api_v1& table) {
        if (fault == Fault::ui) return false;
        table.size = fault == Fault::shortUi ? 180 : sizeof table;
        table.available = 1;
        table.version = VISE_GAMEUI_API_VERSION;
        table.ctx = this;
        table.text_key = [](void* c, const char* text, U* k) {
            auto* s = static_cast<Sim*>(c);
            *k = 0xa4000000u + (++s->namesGiven_);
            s->texts_[*k] = text;
            return VISE_OK;
        };
        table.text_key_release = [](void* c, U k) {
            auto* s = static_cast<Sim*>(c);
            s->texts_.erase(k);
            return VISE_OK;
        };
        return true;
    }
    static bool contains(const Span& s, U key, size_t width) {
        for (U n = 0; n < s.count; ++n)
            if (peek<U>(s.list + width * n) == key) return true;
        return false;
    }
    fs::path recordPath() const { return plugins.parent_path() / "vise_item_preload.txt"; }
    bool copiesMadeForExternal() const { return copies_.count(picture) != 0; }
    U inserts() const { return insertions_; }
    U prices() const { return costs_; }
    U registers() const { return clones_; }
    U preloads() const { return preloads_; }
    U kitBindings() const { return bindings_; }
    bool liveKit(U key) const { return liveKits_.count(key) != 0; }
    size_t labels() const { return texts_.size(); }
    void hide(U id) { unavailable_.insert(id); }
    void clearUi(U id) { names_[id].set(0x33, 0x44); }
    void wrongPrice(U id) { ++money_[id].amount; }
    void foreignKey(U id) { put(known_, 104, id); }
    void replaceDb() { put(image_, shopRva, P(0)); }
    void verifyOriginals() {
        CHECK(cash(base, cut) == 400 && cash(base, cloth) == 300);
        CHECK(names_[cut].fieldValues[0] == 0x33 && names_[cut].fieldValues[1] == 0x44);
        CHECK(bound(P(&mgr_), cut) && bound(P(&mgr_), cloth));
        CHECK(!unknown);
    }
    void verify(const Item& x, bool keepTitle = false) {
        verifyOriginals();
        CHECK(contains(retail.list, x.sku, 24) && contains(home.list, x.sku, 24));
        CHECK(contains(rules[0].yes, x.sku, 8) && !contains(rules[1].yes, x.sku, 8));
        CHECK(cash(base, x.sku) == x.sale.price &&
              Preload::read(recordPath()).check(x, x.source == Source::provider));
        CHECK(texts_.at(names_[x.sku].fieldValues[0]) == x.finish);
        if (keepTitle) {
            CHECK(names_[x.sku].fieldValues[1] == names_[cut].fieldValues[1]);
        } else {
            CHECK(texts_.at(names_[x.sku].fieldValues[1]) == x.name);
        }
        CHECK(copies_[x.sku] == x.base);
    }
    void absent(U key) {
        CHECK(!contains(retail.list, key, 24) && !contains(home.list, key, 24) &&
              !contains(rules[0].yes, key, 8));
    }
};
struct Product {
    const Item& x;
    StoreHost<Sim> store;
    Registration reg;
    Product(Sim& s, const Pack& p, size_t which = 0, Dependencies deps = {false, false, true})
        : x(p.items.at(which)), store(s.h, s, p, s.plugins, s.models, s.stream, deps) {}
    void tick(unsigned max = 8) { reg.tick(store, x, max); }
    Phase phase() const { return reg.state().phase; }
    void run() {
        for (int i = 0; i < 20 && phase() != Phase::listed && phase() != Phase::failed; ++i)
            tick();
    }
    void listed() {
        run();
        if (phase() != Phase::listed) throw Error("fixture sale withheld: " + reg.state().reason);
    }
    void stop() { reg.stop(store, x); }
};
} // namespace mock
