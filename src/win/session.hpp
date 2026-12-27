// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "vise_host.hpp"
#include "stream.hpp"
#include "layer_registry.hpp"
#include <memory>
namespace vf::win {
inline Library readPacks(const Bridge& host, const fs::path& plugins, const SkipReason& skip = {}) {
    auto folder = plugins / "ViceFramework" / "packs";
    if (!plainDir(folder)) {
        host.msg("No ordinary ViceFramework/packs folder. Nothing loaded.");
        return {};
    }
    return scanRoots({folder}, skip);
}
template <class Engine> struct LiveProduct {
    const Bridge& bridge;
    const Item& item;
    StoreHost<Engine> store;
    Registration registration;
    ULONGLONG due = 0;
    explicit LiveProduct(const Bridge& serviceHost, const Item& x, Engine& game, const Pack& pack,
                         const fs::path& dir, Models& library, Stream& stream, Dependencies deps)
        : bridge(serviceHost), item(x), store(serviceHost, game, pack, dir, library, stream, deps) {}
    ~LiveProduct() { layers.erase(this); }
    void tick(ULONGLONG now) {
        auto& current = registration.state();
        if (current.phase == Phase::failed || now < due) return;
        auto old = current.phase;
        registration.tick(store, item,
                          item.source == Source::modmee || item.source == Source::kit ? 3600 : 900);
        switch (current.phase) {
        case Phase::listed:
            if (old != Phase::listed) {
                if (!layers.put(this, item, store.physicalSlot()))
                    bridge.msg("No layer profile for %08X, using native wardrobe rules", item.sku);
                bridge.msg("listed %s", describe(item).c_str());
            }
            due = now + 5000 + item.sku % 500;
            break;
        case Phase::failed:
            layers.erase(this);
            bridge.msg("%s [%08X] withheld: %s", item.key().c_str(), item.sku, current.reason.c_str());
            break;
        case Phase::staged:
        case Phase::waiting:
            if (current.attempts == 10 || current.attempts == 120 || current.attempts == 600)
                bridge.msg("%s [%08X] %s", item.key().c_str(), item.sku, current.reason.c_str());
            due = now + (current.attempts < 40 ? 50 : 250);
            break;
        }
    }
};
template <class Engine> class Catalog {
    using Product = LiveProduct<Engine>;
    const Bridge& bridge;
    const fs::path plugins_;
    Library library_;
    Engine& game_;
    Models models_;
    Stream& stream_;
    std::set<U> productIds_;
    std::vector<Product*> order_;
    size_t cursor_ = 0;
    std::vector<std::unique_ptr<Product>> products_;

  public:
    Catalog(const Bridge& serviceHost, fs::path location, Library packs, Dependencies deps, Engine& engine,
            Stream& stream)
        : bridge(serviceHost), plugins_(std::move(location)), library_(std::move(packs)), game_(engine),
          stream_(stream) {
        order_.reserve(library_.count());
        for (const auto& pack : library_.packs)
            for (const auto& x : pack.items) {
                productIds_.insert(x.sku);
                if (x.coverage == Coverage::preserveTorso)
                    for (Id id : coverageIds(x))
                        productIds_.insert(id);
            }
        deps.productIds = &productIds_;
        for (const auto& e : library_.errors)
            bridge.msg("skipped: %s", e.c_str());
        for (auto& pack : library_.packs)
            for (auto& x : pack.items)
                products_.push_back(
                    std::make_unique<Product>(bridge, x, game_, pack, plugins_, models_, stream_, deps));
        bridge.msg("loaded %zu packs, %zu products, %zu validation errors", library_.packs.size(),
                   products_.size(), library_.errors.size());
    }
    void tick(ULONGLONG now) {
        if (game_.base != bridge.base) throw Error("target image changed");
        // A shop scan visits the complete item tree. Bound the number of
        // products touched in one callback, even when many packs arrive together.
        size_t budget = 2;
        for (size_t left = products_.size(); left && budget; --left) {
            auto& p = *products_[cursor_];
            cursor_ = (cursor_ + 1) % products_.size();
            const auto prior = p.registration.state().phase;
            if (prior == Phase::failed || p.due > now) continue;
            --budget;
            p.tick(now);
            if (prior != Phase::listed && p.registration.state().phase == Phase::listed) order_.push_back(&p);
        }
    }
    ~Catalog() {
        // A linked provider can become ready late. Publication order can
        // differ from pack order even when the directory scan is deterministic.
        for (const auto& ptr : products_) layers.erase(ptr.get());
        for (auto it = order_.rbegin(); it != order_.rend(); ++it) {
            auto& p = **it;
            if (p.registration.state().phase == Phase::listed) p.store.cleanup(p.item, false);
        }
        for (const auto& ptr : products_) {
            auto& p = *ptr;
            const auto phase = p.registration.state().phase;
            if (phase == Phase::waiting || phase == Phase::staged) p.store.cleanup(p.item, false);
        }
    }
};
class Session {
    Runtime game_;
    LooseStream stream_;
    Catalog<Runtime> catalog_;

  public:
    Session(const Bridge& host, fs::path plugins, Library packs, Dependencies deps,
            Runtime::Provider ui = nullptr)
        : game_{host.base, &host, ui}, stream_(host.base),
          catalog_(host, std::move(plugins), std::move(packs), deps, game_, stream_) {}
    void tick(ULONGLONG now) { catalog_.tick(now); }
};
} // namespace vf::win
