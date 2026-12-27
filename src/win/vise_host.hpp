// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "engine.hpp"
#include "changes.hpp"
#include "garment.hpp"
#include "preload.hpp"
#include "provider.hpp"
#include <initializer_list>
namespace vf::win {
constexpr Q itemAdd = 0x5649534549494144ull, priceSet = 0x5649534549435354ull;
constexpr Q setLike = 0x564953455341444cull, preload = 0x5649534549505245ull;
constexpr Q itemOwnKit = 0x56495345494b4954ull;
// Use the existing VISE Game UI service, which also owns ShopStock's text.
// The bridge issues a session-specific key that cannot replace game text.
struct Finish {
    vise_gameui_api_v1 ui{};
    U key = 0;
    template <class Engine> bool acquire(Engine& game, const std::string& text) noexcept {
        if (key) return true;
        if (!game.gameUI(ui) ||
            ui.size < offsetof(vise_gameui_api_v1, text_key_release) + sizeof(ui.text_key_release) ||
            ui.version != VISE_GAMEUI_API_VERSION || !ui.available || !ui.ctx || !ui.text_key ||
            !ui.text_key_release)
            return false;
        U k = 0;
        if (ui.text_key(ui.ctx, text.c_str(), &k) != VISE_OK || !k) return false;
        key = k;
        return true;
    }
    void release() noexcept {
        if (key) {
            ui.text_key_release(ui.ctx, key);
            key = 0;
        }
    }
};
constexpr Q kitLoaded = 0x56495345534b4954ull, kitLayer = 0xdd880d8f2b9452e2ull,
            sourceCheck = 0xd790c2f4b1f419c5ull;
constexpr int failure = -999;
inline int answer(const Bridge& h, Q key, std::initializer_list<Q> args) noexcept {
    vise_native_ctx_v1 call{};
    if (!h.api || !h.api->invoke_native || args.size() > VISE_NATIVE_MAX_ARGS) return failure;
    call.size = sizeof call;
    for (const Q v : args)
        call.args[call.arg_count++] = v;
    if (h.api->invoke_native(h.api->ctx, key, &call) != VISE_OK || !call.return_count) return failure;
    return static_cast<int32_t>(U(call.returns[0]));
}
inline int source(const Bridge& h, U key, U rule, U node = 0) noexcept {
    const int v = answer(h, sourceCheck, {key, 0, rule, node, 0});
    return v == failure ? failure : (v != 0 ? 1 : 0);
}

constexpr Q priceClear = 0x564953454943434cull;
constexpr U swimwear = 0x0059fb7f;
inline U stockPrice(P base, U id) noexcept {
    if (U primary = cash(base, id)) return primary;
    return cash(base, id, 0x48);
}
inline bool bound(P m, U id) noexcept {
    auto p = row(m + 0x58, 104, id);
    return p && peek<U>(p + 48) == id;
}
inline U layerOf(const Bridge& h, U key) noexcept {
    if (!key || answer(h, kitLoaded, {key}) != 1) return 0;
    int v = answer(h, kitLayer, {key});
    return v == failure || v == -1 ? 0 : U(v);
}
struct Dependencies {
    bool waitForStock = false, standaloneSwimwear = false, modmee = false;
    const std::set<U>* productIds = nullptr;
    ReadProvider provider = nullptr;
};
template <class Engine> class StoreHost final : public Host {
    const Bridge& h_;
    Engine& game_;
    const Pack& pack_;
    const fs::path& plugins_;
    Models& models_;
    Stream& stream_;
    Dependencies deps_;
    U external_ = 0;
    bool externalRead_ = false, priced_ = false, listed_ = false;
    Garment garment_;
    Resident resident_;
    U providerFlags_ = 0;
    bool ownKit() const noexcept { return (providerFlags_ & VF_PROVIDER_EARLY_KIT) != 0; }
    bool keepTitle() const noexcept { return (providerFlags_ & VF_PROVIDER_KEEP_TITLE) != 0; }
    Change<8> supplier_;
    Change<24> shop_, home_;
    Finish title_, finish_;
    Labels labels_;
    P db_ = 0, manager_ = 0;
    U originalPrice_ = 0, anchorPrice_ = 0;
    int unfiltered_ = failure;
    unsigned confirmations_ = 0;
    fs::path mapping() const { return plugins_.parent_path() / "vise_item_preload.txt"; }
    bool sameDb() const noexcept {
        return db_ && manager_ && db_ == peek<P>(h_.base + shopRva) && manager_ == peek<P>(h_.base + items);
    }
    bool bindings(const Item& x) const noexcept {
        return bound(manager_, x.base) && bound(manager_, x.sale.anchor) && !row(manager_ + 0x58, 104, x.sku);
    }
    bool originalPrices(const Item& x) const noexcept {
        return originalPrice_ && anchorPrice_ && stockPrice(h_.base, x.base) == originalPrice_ &&
               stockPrice(h_.base, x.sale.anchor) == anchorPrice_;
    }
    bool garmentOk(const Item& x) const {
        Book b{};
        if (x.source == Source::provider) {
            U flags = 0;
            return agreement(deps_.provider, plugins_, x, flags).step == Step::ok &&
                   flags == providerFlags_ && b.refresh(h_.base) && resident_.unchanged(b, x.sku) &&
                   b.same(h_.base) && layerOf(h_, x.sku) == resident_.layer();
        }
        return garment_.id() == x.sku && b.refresh(h_.base) && garment_.correct(b) &&
               garment_.sourceAlive(b) && b.same(h_.base) && layerOf(h_, x.sku) == garment_.layer() &&
               (!external_ || layerOf(h_, external_) == garment_.layer());
    }
    bool route(const Item& x) const noexcept {
        return source(h_, x.sku, x.sale.supplier) == 1 && source(h_, x.sale.anchor, x.sale.supplier) == 1 &&
               source(h_, x.sku, 0) == unfiltered_ && cash(h_.base, x.sku) == x.sale.price;
    }
    bool stockReady() const noexcept {
        if (!deps_.waitForStock) return true;
        // ShopStock replaces its store lists as a group. Wait for one of
        // its known swimwear additions before taking any shop snapshot.
        Span rules{};
        if (!span(db_ + 0x30, rules, 4096)) return false;
        // A stock mod may have rebuilt this list without preserving key order.
        for (U i = 0; i < rules.count; ++i) {
            P record = rules.list + 40 * i;
            if (peek<U>(record) != swimwear) continue;
            Span s{};
            if (!span(record + 8, s, 4096)) return false;
            std::array<Pair, 128> rows{};
            for (U pos = 0; pos < s.count; pos += 128) {
                const U n = std::min(128u, U(s.count) - pos);
                if (!bytes(s.list + pos * sizeof(Pair), rows.data(), n * sizeof(Pair))) return false;
                for (U j = 0; j < n; ++j) {
                    U id = rows[j].key;
                    if (id == 0xaa0bc8d2 || id == 0xcc8f05f5 || id == 0xb5f9e088) return true;
                }
            }
        }
        return false;
    }
    void resolveExternal(const Item& x) {
        if (externalRead_) return;
        if (x.source == Source::modmee) {
            need(deps_.modmee, "Modmee is not loaded");
            checkModmeeSettings(plugins_);
            external_ = readModmee(plugins_, x).key;
            if (deps_.productIds)
                need(!deps_.productIds->count(external_), "Modmee key overlaps another product");
            for (const auto& item : pack_.items)
                need(item.sku != external_, "Modmee key overlaps this pack");
        } else
            external_ = x.donor;
        externalRead_ = true;
    }
    void undoNewMapping(const fs::path& path, const Item& x, Preload& staged) const noexcept {
        // Only undo our own uncommitted mapping. VISE rewrites the global
        // file, so leave a changed or unreadable snapshot alone.
        try {
            if (Preload::read(path) == staged && answer(h_, preload, {x.sku, 0}) == 1) {
                staged.mapped.erase(x.sku);
                if (Preload::read(path) == staged) return;
            }
        } catch (...) {
        }
        h_.msg("%08X incomplete preload rollback, check the shared mapping", x.sku);
    }
    void preloadVerified(const Item& x) {
        auto path = mapping();
        auto before = Preload::read(path);
        const bool created = !before.check(x, ownKit());
        if (created) {
            before.mapped.emplace(x.sku, x.base);
            need(answer(h_, preload, {x.sku, x.base}) == 1, "VISE could not persist the item mapping");
            need(Preload::read(path) == before, "VISE preload readback mismatch");
        }
        if (ownKit()) {
            // A KIT line describes a future lookup. An unowned product may
            // have been registered by ITEM_INFO_ADD without any such lookup.
            // Bind the live copy once, then verify every retained file entry.
            const bool listed = before.forced.count(x.sku) != 0;
            try {
                need((listed || before.forced.size() < 64) && answer(h_, itemOwnKit, {x.sku}) == 1,
                     "VISE could not bind the provider's own kit");
                auto expected = before;
                expected.forced.insert(x.sku);
                need(Preload::read(path) == expected, "VISE own kit readback mismatch");
            } catch (...) {
                if (created) undoNewMapping(path, x, before);
                throw;
            }
            h_.msg("bound live provider kit %08X, startup mapping %s, title %s", x.sku,
                   listed ? "confirmed" : "added", keepTitle() ? "template" : "custom");
        }
    }

  public:
    StoreHost(const Bridge& h, Engine& game, const Pack& pack, const fs::path& plugins, Models& models,
              Stream& stream, Dependencies deps)
        : h_(h), game_(game), pack_(pack), plugins_(plugins), models_(models), stream_(stream), deps_(deps) {}
    U physicalSlot() const noexcept { return garment_.id() ? garment_.layer() : resident_.layer(); }
    Verdict stage(const Item& x) override {
        need(h_.base && game_.base == h_.base && x.pack == pack_.id, "unexpected host or pack identity");
        if (deps_.standaloneSwimwear && x.sale.supplier == swimwear) {
            bool pending = false;
            if (!sharedStock(deps_.provider, plugins_, "sarongmaxi", swimwear, pending))
                return pending ? Verdict::later("waiting for De'Luge stock owner")
                               : Verdict::fail("standalone SarongMaxi owns this supplier in this session");
        }
        need(coverageAllowed(x), "unsupported garment coverage request");
        const bool provided = x.source == Source::provider;
        if (provided) {
            auto result = agreement(deps_.provider, plugins_, x, providerFlags_);
            if (result.step != Step::ok) return result;
        }
        resolveExternal(x);
        const auto m = peek<P>(h_.base + items);
        if (!m || !bound(m, x.base) || !bound(m, x.sale.anchor))
            return Verdict::later("waiting for template and shop anchor");
        need(!row(m + 0x58, 104, x.sku), "item ID already belongs to the game");
        U layer = 0;
        if (!garment_.id()) {
            layer = layerOf(h_, x.base);
            if (!layer || !layerOf(h_, x.sale.anchor)) return Verdict::later("waiting for clothing layers");
            need(layerOf(h_, x.sale.anchor) == layer,
                 "template and shop anchor use different clothing layers");
            need(compatibleLayer(x.layer, x.base, x.sale.anchor, layer),
                 "clothing layer conflicts with the live template slot");
            if (external_) {
                auto extLayer = layerOf(h_, external_);
                if (!extLayer) return Verdict::later("waiting for resident kit " + code(external_));
                need(layer == extLayer, "source and template use different clothing layers");
            }
            const auto saved = Preload::read(mapping());
            const auto mapped = saved.check(x, ownKit());
            if (x.coverage == Coverage::preserveTorso) {
                need(coverageAllowed(x, layer), "template slot does not support torso coverage");
                for (Id id : coverageIds(x)) {
                    const P prices = peek<P>(h_.base + funds);
                    need(!saved.mapped.count(id) && !saved.forced.count(id) &&
                             std::none_of(saved.mapped.begin(), saved.mapped.end(),
                                          [id](const auto& r) { return r.second == id; }) &&
                             !row(m + 0x58, 104, id) && !row(m + 0x110, 48, id) &&
                             !row(prices + 0x30, 40, id) && !row(prices + 0x48, 40, id),
                         "private coverage ID already in use");
                }
            }
            need(mapped || !row(m + 0x110, 48, x.sku), "existing UI record for new ID");
            need(!row(peek<P>(h_.base + funds) + 0x30, 40, x.sku) &&
                     !row(peek<P>(h_.base + funds) + 0x48, 40, x.sku),
                 "existing price for new ID");
            // Previously listed items may be requested while a save loads.
            // New products wait for actor, supplier and wardrobe checks first.
            if (provided) {
                if (!layerOf(h_, x.sku)) return Verdict::later("waiting for provider kit " + code(x.sku));
                need(layerOf(h_, x.sku) == layer, "provider kit and template use different clothing layers");
            } else if (mapped) {
                Book b{};
                if (!b.refresh(h_.base)) return Verdict::later("waiting for the clothing catalog");
                need(game_.verified(), "unsupported game build or modified clothing service");
                garment_.create(game_, b, x, layer, external_, pack_, models_, stream_);
            }
        }
        const P db = peek<P>(h_.base + shopRva);
        if (!db || !row(m + 0x110, 48, x.base) || !row(m + 0x110, 48, x.sale.anchor))
            return Verdict::later("waiting for the shop and labels");
        if (db_ != db || manager_ != m) {
            db_ = db;
            manager_ = m;
            confirmations_ = 0;
        }
        if (!stockReady() || source(h_, x.sale.anchor, x.sale.supplier) != 1)
            return Verdict::later("waiting for the retailer to carry the anchor item");
        if (++confirmations_ < 2) return Verdict::later("confirming the shop catalog");
        Racks original(x);
        Listings existing(x);
        Supply supply(x);
        Words words{};
        need(bindings(x), "binding changed before registration");
        need(original.scan(db_) && original.empty(), "wrong actor, rack, or ambiguous wardrobe placement");
        if (x.donor && row(m + 0x58, 104, x.donor))
            need(original.donorForActor, "stock donor does not belong to this actor");
        need(existing.scan(db_) && existing.exact(0) && supply.check(db_) &&
                 source(h_, x.sku, x.sale.supplier) == 0,
             "existing sale or unsupported supplier rule");
        need(words.fetch(manager_, x.base), "template has no separate title and finish");
        originalPrice_ = stockPrice(h_.base, x.base);
        anchorPrice_ = stockPrice(h_.base, x.sale.anchor);
        if (!originalPrice_ || !anchorPrice_) return Verdict::later("waiting for cash price data");
        const auto costTable = peek<P>(h_.base + funds);
        need(!row(costTable + 0x30, 40, x.sku) && !row(costTable + 0x48, 40, x.sku), "existing cost record");
        if (!garment_.id()) {
            Book b{};
            if (!b.refresh(h_.base)) return Verdict::later("waiting for the clothing catalog");
            need(game_.verified(), "unsupported game build or modified clothing service");
            if (provided) {
                need(resident_.take(b, x.sku, layer) && b.same(h_.base), "invalid or stale provider kit");
                h_.msg("using resident kit %08X from %s.asi for %s", x.sku, x.provider.c_str(),
                       x.key().c_str());
            } else
                garment_.create(game_, b, x, layer, external_, pack_, models_, stream_);
        }
        need(garmentOk(x) && sameDb(), "kit or table changed before registration");
        unfiltered_ = source(h_, x.sku, 0);
        need(unfiltered_ == 0 || (unfiltered_ == 1 && source(h_, x.sale.anchor, 0) == 1),
             "ambiguous unfiltered shop query");
        Preload::read(mapping()).check(x, ownKit());
        need((keepTitle() || title_.acquire(game_, x.name)) && finish_.acquire(game_, x.finish) &&
                 title_.key != finish_.key,
             "VISE Game UI could not reserve garment text");
        need(answer(h_, itemAdd, {x.sku, x.base}) == 1 && bindings(x) && garmentOk(x),
             "VISE item registration declined");
        const int price = answer(h_, priceSet, {x.sku, x.sale.price, x.base});
        priced_ = price == 1 || price == 2;
        need(priced_, "VISE price declined");
        return Verdict::ok();
    }
    Verdict publish(const Item& x) override {
        need(sameDb() && bindings(x), "catalog changed before listing");
        if (!row(manager_ + 0x110, 48, x.sku) || !cash(h_.base, x.sku))
            return Verdict::later("waiting for VISE UI and price flush");
        need(cash(h_.base, x.sku) == x.sale.price && originalPrices(x), "price readback mismatch");
        need(labels_.assign(manager_, x, external_, title_.key, finish_.key, keepTitle()),
             "new labels are shared or changed");
        Racks before(x);
        Supply s(x);
        Listings existing(x);
        need(s.check(db_) && before.scan(db_) && before.empty() && existing.scan(db_) && existing.exact(0) &&
                 garmentOk(x),
             "sale preflight changed");
        need(shop_.remember(before.retail, x.sku) && home_.remember(before.home, x.sku) &&
                 supplier_.remember(s.header, x.sku, s.extra),
             "unable to preserve the existing lists");
        const U count = s.src.count + s.extra;
        auto* prepared = static_cast<Pair*>(game_.allocate(count * sizeof(Pair)));
        need(prepared && s.unchanged(), "shop allocation failed or list changed");
        const int added = answer(h_, setLike, {x.sku, x.sale.anchor});
        const bool atShop = shop_.capture(), atHome = home_.capture();
        Racks after(x);
        need(added == 2 && atShop && atHome && after.scan(db_) && after.placed() &&
                 before.retail == after.retail && before.home == after.home && sameDb(),
             "VISE rack and home placement mismatch");
        Receipt receipt{};
        need(receipt.publish(s, prepared) && supplier_.capture(), "could not publish verified supply");
        Listings visible(x);
        need(route(x) && visible.scan(db_) && visible.exact(s.extra) && visible.checked == existing.checked &&
                 originalPrices(x) && bindings(x),
             "supplier or price readback mismatch");
        preloadVerified(x);
        h_.msg("verified %08X retailer=%08X shelf=%08X home=%08X beside=%08X cash=%u sources=%u other=%u "
               "checked=%u",
               x.sku, x.sale.supplier, after.retailKey, after.homeKey, x.sale.anchor, x.sale.price,
               visible.here, visible.direct + visible.elsewhere, visible.checked);
        listed_ = true;
        return Verdict::ok();
    }
    Verdict check(const Item& x) override {
        need(sameDb() && bindings(x) && garmentOk(x), "clothing catalog changed or external kit unloaded");
        need(originalPrices(x) && route(x), "price or supplier changed");
        need(shop_.present() && home_.present() && supplier_.present(), "lost or duplicate list membership");
        need(labels_.assign(manager_, x, external_, title_.key, finish_.key, keepTitle()),
             "lost private UI labels");
        return Verdict::ok();
    }
    // Never delete a preload record on unload. VISE needs it to read outfits
    // on the next boot. Never unmap an engine resource after exposing its ID.
    void cleanup(const Item& x, bool scriptThread) noexcept {
        if (sameDb()) {
            const bool a = supplier_.remove(game_, scriptThread);
            const bool b = home_.remove(game_, scriptThread);
            const bool c = shop_.remove(game_, scriptThread);
            if (!a || !b || !c) h_.msg("%08X catalog changed, incomplete rollback", x.sku);
            labels_.restore(manager_, x, external_);
            if (priced_ && scriptThread && !listed_) answer(h_, priceClear, {x.sku});
        }
        finish_.release();
        title_.release();
        priced_ = false;
    }
    void withdraw(const Item& x) noexcept override { cleanup(x, true); }
};
} // namespace vf::win
