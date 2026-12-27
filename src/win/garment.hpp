// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "coverage.hpp"
namespace vf::win {
struct Swatch {
    U preset = 0, palette = 0;
    B tint[3] = {255, 255, 255};
    bool valid() const noexcept { return preset && preset != UINT32_MAX; }
    bool operator==(const Swatch& b) const noexcept {
        return preset == b.preset && palette == b.palette && !memcmp(tint, b.tint, 3);
    }
    void apply(Record& r) const noexcept {
        r.preset = preset;
        r.palette = palette;
        memcpy(r.tint, tint, 3);
    }
};
inline Swatch directColour(const Record& r) noexcept {
    return {r.preset, r.palette, {r.tint[0], r.tint[1], r.tint[2]}};
}
struct Family {
    Kit first{};
    Kit fits{};
    Record parents[5]{};
    unsigned depth = 0;
    Q shape = 0;
    Swatch fabric{};
    // Some cuts end in a body-layer record. It can supply coverage for
    // exactly the same geometry. It cannot supply a new fit or finish.
    bool structuralRoot(const Kit& root, U layer) const noexcept {
        const auto& r = root.rec;
        if (!shape || fits.rec.layer != layer || !r.layer || r.layer == UINT32_MAX || r.parent || r.preset ||
            r.palette || r.flag || r.tint[0] != 255 || r.tint[1] != 255 || r.tint[2] != 255 || !r.n ||
            r.n != fits.rec.n || r.limit < r.n || r.n > maxParts)
            return false;
        for (U j = 0; j < r.n; ++j) {
            const auto& a = root.parts[j];
            const auto& b = fits.parts[j];
            if (!a.state || a.state != b.state || !a.drawable || a.drawable != b.drawable || B(a.aux) > 1 ||
                a.assetCount > a.assetMax)
                return false;
        }
        return true;
    }
    bool fill(const Book& store, U id, U layer) noexcept {
        if (!layer || !store.read(id, first) || first.rec.layer != layer) return false;
        U key = id, visited[6]{};
        depth = 0;
        shape = 0;
        fabric = {};
        fits = {};
        for (unsigned j = 0; j < 6 && key; j++) {
            for (unsigned k = 0; k < j; k++)
                if (visited[k] == key) return false;
            visited[j] = key;
            Kit parent{};
            if (j && !store.read(key, parent)) return false;
            const Kit& current = j ? parent : first;
            const Record& r = current.rec;
            if (r.id != key || r.n > maxParts) return false;
            if (j) parents[depth++] = r;
            if (r.layer && r.layer != layer) return structuralRoot(current, layer);
            if (!fabric.preset && r.preset != UINT32_MAX) fabric.preset = r.preset;
            if (!fabric.palette && r.palette != UINT32_MAX) fabric.palette = r.palette;
            for (unsigned k = 0; k < 3; k++)
                if (fabric.tint[k] == 255) fabric.tint[k] = r.tint[k];
            // The nearest drawable wins. Prefer the normal fitting state
            // of that record without replacing a child's shape in a parent.
            if (!shape) {
                for (U k = 0; k < r.n; k++) {
                    const auto& p = current.parts[k];
                    if (p.drawable && (!shape || p.state == baseState)) {
                        shape = p.drawable;
                        if (p.state == baseState) break;
                    }
                }
                if (shape) fits = current;
            }
            key = r.parent;
            if (!key) return true;
        }
        return false;
    }
};

// A runtime garment owns its entire staging area. Only the engine's
// checked, independently allocated copy is ever referenced by a sale.
class Garment {
    using Attachment = TorsoCoverage::Link;
    static constexpr size_t maxMaps = TorsoCoverage::maxLinks;
    Family base_{}, source_{};
    std::array<Part, maxParts> staged_{};
    std::array<std::array<Attachment, maxMaps>, maxParts> maps_{};
    Record entry_{};
    std::unique_ptr<TorsoCoverage> coverage_;
    bool restyle_ = false;
    bool sameOriginals(const Book& b) const noexcept {
        for (auto* family : {&base_, &source_}) {
            if (!family->first.rec.id) continue;
            for (auto* saved : {&family->first, &family->fits}) {
                Kit k{};
                if (!b.read(saved->rec.id, k) || memcmp(&k.rec, &saved->rec, sizeof(Record)) ||
                    memcmp(k.parts.data(), saved->parts.data(), k.rec.n * stride))
                    return false;
            }
            for (U j = 0; j < family->depth; ++j) {
                const auto& parent = family->parents[j];
                if (parent.layer && parent.layer != family->first.rec.layer) {
                    Kit root{};
                    if (!b.read(parent.id, root) || memcmp(&parent, &root.rec, sizeof parent) ||
                        !family->structuralRoot(root, family->first.rec.layer))
                        return false;
                    continue;
                }
                Record current{};
                P p = 0;
                if (b.locate(parent.id, p) != Book::found || !load(p, current) ||
                    memcmp(&parent, &current, sizeof parent))
                    return false;
            }
        }
        const auto& from = cut();
        for (U j = 0; j < from.rec.n; j++) {
            const auto& a = from.parts[j];
            if (!a.assetCount) continue;
            Attachment copy[maxMaps]{};
            const size_t n = a.assetCount * sizeof(Attachment);
            if (a.assetCount > maxMaps || !bytes(a.assets, copy, n) || memcmp(copy, maps_[j].data(), n))
                return false;
        }
        return true;
    }
    const Kit& cut() const noexcept {
        return (restyle_ || !source_.first.rec.id) ? base_.fits : source_.fits;
    }
    static std::vector<Id> states(const Family& f) {
        const auto& k = f.fits;
        need(f.shape && k.rec.n && k.rec.n <= maxParts, "no drawable fitting states");
        std::vector<Id> ids;
        for (U j = 0; j < k.rec.n; j++) {
            const auto& p = k.parts[j];
            need(p.state && p.state != UINT32_MAX && p.drawable && p.drawable != UINT64_MAX &&
                     B(p.aux) <= 1 && p.assetCount <= maxMaps && p.assetCount <= p.assetMax,
                 "invalid fitting state or attachment count");
            need(std::find(ids.begin(), ids.end(), p.state) == ids.end(), "duplicate fitting state");
            ids.push_back(p.state);
        }
        need(std::find(ids.begin(), ids.end(), normalFit) != ids.end(), "no default fit");
        return ids;
    }
    const Part& clothFor(U key) const {
        const auto& k = source_.fits;
        const Part* exact = nullptr;
        const Part* common = nullptr;
        bool uniform = true;
        for (U j = 0; j < k.rec.n; j++) {
            const auto& p = k.parts[j];
            need(p.colour && p.material && p.normal && !p.assetCount,
                 "material source uses unsupported maps");
            if (p.state == key) exact = &p;
            if (p.state == normalFit) common = &p;
            const auto& first = k.parts[0];
            uniform &= p.colour == first.colour && p.material == first.material;
        }
        if (exact) return *exact;
        need(uniform && common && key == 0x3015f998u, "no matching appearance for fit " + code(key));
        return *common;
    }
    void copyMaps(const Part& p, U j) {
        auto& copy = staged_[j];
        copy.assets = 0;
        copy.assetCount = copy.assetMax = p.assetCount;
        if (!p.assetCount) return;
        need(p.assetCount <= maxMaps && bytes(p.assets, maps_[j].data(), sizeof(Attachment) * p.assetCount),
             "attachment list inaccessible");
        for (U k = 0; k < p.assetCount; k++)
            need(sensible(maps_[j][k].object, 8), "invalid attachment");
        copy.assets = P(maps_[j].data());
    }

  public:
    Garment() = default;
    Garment(const Garment&) = delete;
    Garment& operator=(const Garment&) = delete;
    U layer() const noexcept { return entry_.layer; }
    U id() const noexcept { return entry_.id; }
    bool correct(const Book& b) const noexcept {
        if (coverage_) return coverage_->verify(b, entry_, 3, P(this), sizeof *this);
        Kit k{};
        if (!entry_.id || !b.read(entry_.id, k)) return false;
        const auto& r = k.rec;
        if (r.id != entry_.id || r.layer != entry_.layer || r.n != entry_.n || r.parent != entry_.parent ||
            r.flag != entry_.flag || !(directColour(r) == directColour(entry_)) || r.limit < r.n ||
            !r.parts || r.parts == entry_.parts || r.parts == base_.fits.rec.parts ||
            r.parts == source_.fits.rec.parts)
            return false;
        for (U j = 0; j < r.n; j++) {
            const auto& a = staged_[j];
            const auto& p = k.parts[j];
            // Only the first byte of aux is storage state. The rest is padding.
            if (a.state != p.state || a.flags != p.flags || a.drawable != p.drawable ||
                a.colour != p.colour || a.normal != p.normal || a.material != p.material ||
                a.palette != p.palette || B(p.aux) > 1 || a.assetCount != p.assetCount ||
                p.assetCount > p.assetMax || p.assetCount > maxMaps)
                return false;
            if (!p.assetCount) {
                if (p.assets || p.assetMax) return false;
                continue;
            }
            if (!p.assets || p.assets == a.assets || p.assets == cut().parts[j].assets) return false;
            for (U m = 0; m < p.assetCount; m++) {
                Attachment v{};
                if (!load(p.assets + m * sizeof v, v) || !sensible(v.object, 8) ||
                    v.object == maps_[j][m].object || U(v.tag) != U(maps_[j][m].tag))
                    return false;
            }
        }
        return true;
    }
    bool sourceAlive(const Book& b) const noexcept {
        if (!source_.first.rec.id || restyle_) return true;
        Kit k{};
        const auto& ref = source_.fits;
        if (!b.read(ref.rec.id, k) || k.rec.n != ref.rec.n) return false;
        for (U j = 0; j < k.rec.n; j++) {
            auto& p = k.parts[j];
            auto& r = ref.parts[j];
            if (p.state != r.state || p.drawable != r.drawable || p.material != r.material ||
                p.colour != r.colour)
                return false;
        }
        return true;
    }
    template <class Engine>
    void create(Engine& game, const Book& b, const Item& x, U layerId, U external, const Pack& pack,
                Models& models, Stream& stream) {
        P slot = 0;
        need(!entry_.id && b.locate(x.sku, slot) == Book::missing, "kit ID occupied or unreadable");
        need(b.count + 1 < b.groups * 16, "clothing table too close to capacity");
        need(coverageAllowed(x, layerId), "incompatible torso coverage");
        need(base_.fill(b, x.base, layerId), "unsupported template ancestry or layer");
        const auto fits = states(base_);
        restyle_ = x.source == Source::restyle || (x.source == Source::model && x.donor);
        if (x.source != Source::model || restyle_) {
            need(external && external != x.sku && external != x.base && source_.fill(b, external, layerId),
                 "external garment has incompatible ancestry or layer");
            states(source_);
        }
        const auto& f = restyle_ || x.source == Source::model ? base_ : source_;
        entry_ = f.first.rec;
        entry_.id = x.sku;
        need(entry_.parent != x.sku, "recursive parent");
        if (restyle_) {
            need(source_.fabric.valid() && source_.fabric.palette, "no resolved material preset");
            source_.fabric.apply(entry_);
        }
        auto& k = cut();
        entry_.parts = P(staged_.data());
        entry_.limit = entry_.n = k.rec.n;
        for (U j = 0; j < k.rec.n; j++) {
            auto& a = k.parts[j];
            auto& output = staged_[j];
            // A finish changes the surface. Keep the cut's fit, normal,
            // visibility rules and attachments even for an authored mesh.
            output = a;
            if (restyle_) {
                const auto& surface = clothFor(a.state);
                output.colour = surface.colour;
                output.material = surface.material;
            }
            copyMaps(a, j);
        }
        if (x.coverage == Coverage::preserveTorso) {
            // Validate every dependency and coverage map before binding
            // resources. A different ancestry needs its own layout check.
            Kit root{};
            need(base_.depth == 2 && !base_.first.rec.n && base_.first.rec.parent == k.rec.id &&
                     k.rec.id == base_.parents[0].id && k.rec.parent == base_.parents[1].id &&
                     b.read(k.rec.parent, root) && base_.structuralRoot(root, layerId) &&
                     (root.rec.layer == layerId || root.rec.layer == 0xa997270cu),
                 "preserve_torso needs a finish, matching style and structural root");
            coverage_ = std::make_unique<TorsoCoverage>();
            coverage_->prepare(b, x, k, root.rec, entry_);
        }
        if (x.source == Source::model) {
            // Resolve the state table before binding even the first file.
            std::map<std::string, Resource> plan;
            for (auto& [key, model] : x.fits) {
                need(pack.models.count(model) != 0, "model not in this pack");
                plan.emplace(model, 1);
            }
            resolveFits(x, fits, plan);
            for (auto& [name, id] : plan)
                id = models.load(pack.models.at(name), stream);
            auto mapping = resolveFits(x, fits, plan);
            for (U j = 0; j < entry_.n; j++) {
                auto& p = staged_[j];
                need(mapping.at(p.state) != p.drawable, "model would reuse the template drawable");
                p.drawable = mapping.at(p.state);
                if (coverage_) {
                    // The style and structural root describe the same
                    // geometry as this fit, even on a creator's new model.
                    coverage_->root.staged.parts[j].drawable = p.drawable;
                    coverage_->style.staged.parts[j].drawable = p.drawable;
                }
            }
        }
        // Only the leaf is ever offered for sale. A failed support copy
        // stops here before a listing, grant or preload mapping can exist.
        const Record* rows[]{coverage_ ? &coverage_->root.staged.rec : nullptr,
                             coverage_ ? &coverage_->style.staged.rec : nullptr, &entry_};
        Book before = b;
        for (U j = coverage_ ? 0u : 2u; j < 3; ++j) {
            need(before.same(game.base) && sameOriginals(before) &&
                     (!coverage_ || coverage_->unchanged(before)),
                 "clothing table changed before insertion");
            for (U i = j; i < 3; ++i)
                need(before.locate(rows[i]->id, slot) == Book::missing, "kit ID no longer available");
            need(game.insert(*rows[j]), "catalog insertion declined");
            Book now{};
            need(now.refresh(game.base) && now.count == before.count + 1 && sameOriginals(now) &&
                     (coverage_ ? coverage_->verify(now, entry_, j + 1, P(this), sizeof *this)
                                : correct(now)) &&
                     now.same(game.base),
                 "new kit or source failed readback");
            before = now;
        }
    }
};
} // namespace vf::win
