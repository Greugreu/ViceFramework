// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "outfit.hpp"

namespace vf::win::fitting {
struct Active {
    Proof original{};
    bool changed{}, masked{};
    bool active() const noexcept { return changed || masked; }
    // A provider can release a previous solo adjustment just after the
    // paired upload. Only the exact same panel may be resubmitted.
    template <class Renderer> geo::Result refresh(const Section& fresh, const Renderer& d) const {
        if (!changed || masked || !fresh.trim.empty() || fresh.positions.empty() ||
            fresh.proof.part != original.part || fresh.proof.source != original.source ||
            fresh.proof.indices != original.indices || !original.intact() || !d.ready())
            return geo::Result::changed;
        return upload(original.part.positions(), original.part.count, fresh.positions, d);
    }
    template <class Renderer> bool restore(const Renderer& d) {
        if (!active()) return true;
        const Parts& a = original.part;
        // Never reuse a previous outfit's buffer after the stream retired.
        if (!original.intact()) {
            changed = masked = false;
            return true;
        }
        if (!d.ready()) return false;
        if (changed) {
            if (!a.same() || !d.sendRange(a.positions(), a.count * 8)) return false;
            changed = false;
        }
        if (masked) {
            if (!a.same() || !d.sendRange(a.indexData, a.triWords * 4)) return false;
            masked = false;
        }
        return true;
    }
    template <class Renderer> geo::Result apply(const Section& section, const Renderer& d) {
        if (active() || !section.proof.intact() || !d.ready()) return geo::Result::changed;
        original = section.proof;
        const Parts& a = original.part;
        if (!section.positions.empty()) {
            const auto sent = upload(a.positions(), a.count, section.positions, d);
            changed = sent == geo::Result::sent || sent == geo::Result::refused;
            if (sent != geo::Result::sent) return sent;
        }
        if (!section.trim.empty()) {
            if (!a.same() || (a.triWords & 1)) return geo::Result::changed;
            const auto sent = upload(a.indexData, a.triWords / 2, section.trim, d);
            masked = sent == geo::Result::sent || sent == geo::Result::refused;
            if (sent != geo::Result::sent) return sent;
        }
        return geo::Result::sent;
    }
};
struct AppliedCut {
    Active sections[maxSections]{}, lining[8]{};
    bool deferred{};
    Parts blocked{};
    bool complete{};
    bool active() const noexcept {
        for (const auto& part : sections)
            if (part.active()) return true;
        for (const auto& part : lining)
            if (part.active()) return true;
        return false;
    }
    // Keep an already verified mask visible until a complete lining can
    // actually be read. An absent, partial or incompatible distant mesh is
    // not a reason to restore and resend the same mask on every recheck.
    bool liningReady(P mesh, U cut) const {
        LiningParts parts{};
        if (!parts.read(mesh, cut)) return false;
        Combination probe{};
        for (const auto& layer : sections)
            if (layer.masked) probe.outer[probe.sections++].original.parts = layer.original.part;
        return probe.collect(parts);
    }
    template <class Renderer> bool restore(const Renderer& d) {
        complete = deferred = false;
        blocked = {};
        bool ok = true;
        for (auto& u : lining)
            if (!u.restore(d)) ok = false;
        for (auto& u : sections)
            if (!u.restore(d)) ok = false;
        return ok;
    }
    template <class Renderer, class Check>
    bool apply(const Combination& job, const Renderer& d, Check stable, bool& paused) {
        if (active() || complete || !job.intact() || !stable()) return false;
        bool ok = true;
        for (U j = 0; j < job.sections; ++j) {
            if (job.outer[j].positions.empty() && job.outer[j].trim.empty()) continue;
            if (!stable()) {
                ok = false;
                break;
            }
            const auto sent = sections[j].apply(job.outer[j], d);
            if (sent == geo::Result::conflict) paused = true;
            if (sent != geo::Result::sent) {
                ok = false;
                break;
            }
        }
        for (U j = 0; ok && j < job.layers; ++j) {
            if (job.lining[j].positions.empty()) continue;
            if (!stable()) {
                ok = false;
                break;
            }
            const auto sent = lining[j].apply(job.lining[j], d);
            if (sent == geo::Result::conflict) paused = true;
            if (sent != geo::Result::sent) ok = false;
        }
        if (!ok || !job.intact() || !stable()) {
            if (!restore(d)) paused = true;
            return false;
        }
        complete = true;
        return true;
    }
};
// A shared render buffer may become available long after the swatch
// was first shown. Keep its retries local to the affected distance.
// Unknown geometry and fit-limit failures wait for a new selection.
struct Availability {
    ULONGLONG due{};
    U tries{};
    bool blocked{};
    void failed(ULONGLONG now, bool waiting, bool trim) noexcept {
        if (tries < 255) ++tries;
        blocked = waiting;
        if (!waiting && tries >= 3) {
            due = ~ULONGLONG(0);
            return;
        }
        const ULONGLONG delay = tries < 2   ? (trim ? 1 : 80)
                                : tries < 4 ? (trim ? 90 : 200)
                                : tries < 7 ? 320
                                            : 1000;
        due = now + delay;
    }
    void wake() noexcept {
        if (blocked) *this = {};
    }
};
struct Handoff {
    ULONGLONG due{};
    bool scheduled{};
    void arm(ULONGLONG now) noexcept {
        if (scheduled) return;
        scheduled = true;
        due = now + 400;
    }
    bool take(ULONGLONG now) noexcept {
        if (!due || now < due) return false;
        due = 0;
        return true;
    }
};
struct Controller {
    Handoff handoff{};
    Choice selected{};
    AppliedCut uploads[std::size(cuts)]{};
    ULONGLONG next{}, recheck{};
    Availability attempts[std::size(cuts)]{};
    U cursor{}, messages{}, nearMessages{};
    bool transient{};
    bool owns{}, paused{}, bottom{};
    explicit Controller(bool lower = false) : bottom(lower) {}
    template <class Renderer> bool retire(const Bridge& h, const Renderer& d) {
        handoff = {};
        bool restored = false, ok = true;
        for (auto& u : uploads) {
            if (u.active()) restored = true;
            if (!u.restore(d)) ok = false;
        }
        if (restored && h.api && messages++ < 96)
            h.msg("fit reset %08X/%08X", selected.outer, selected.inner);
        if (ok) {
            selected = {};
            cursor = 0;
            owns = false;
            recheck = 0;
            for (auto& t : attempts)
                t = {};
        }
        return ok;
    }
    void stop(const Bridge& h, geo::Display& renderer) noexcept {
        try {
            retire(h, renderer);
        } catch (...) {
            paused = true;
        }
    }
    void note(const Bridge& h, const char* status, U detail = 0) {
        if (!attempts[cursor].tries && h.api && messages++ < 160)
            h.msg("fit %08X/%08X lod=%u %s detail=%u", selected.outer, selected.inner, cursor, status,
                  detail);
    }
    template <class Renderer>
    bool inspect(const Bridge& h, const geo::Roster& r, const Renderer& d, ULONGLONG now,
                 bool repeat = false) {
        const auto cut = cuts[cursor];
        const auto before = GetTickCount64();
        Layout layout{};
        // The known layouts can detach bundled details. For every other
        // registered shirt the local draw determines the actual section
        // count, and only its position data can participate in the fit.
        const bool generic = !outerLayer(selected.outer);
        if (generic) {
            if (!selected.inner || !(bottom ? lowerRank(selected.physical) : rank(selected.physical)))
                return false;
        } else if (!layout.select(selected.outer, cursor))
            return false;
        const bool trim = tailoredCut(selected.outer);
        const bool detachOnly =
            trim && (!selected.inner || (!bottom && fixedDrape(selected.outer, selected.inner)));
        LiningParts lining{};
        if (!detachOnly && !lining.read(selected.inside[cut.lod], cursor) && !trim) {
            transient = true;
            if (!cursor) note(h, "waiting for inner stream");
            return false;
        }
        Combination job{};
        job.sections = generic ? 1 : layout.count;
        for (U i = 0; i < job.sections; ++i) {
            auto& stage = job.outer[i];
            const U section = generic ? i : layout.panels[i].section;
            Parts p{};
            if (!p.find(selected.outside[cut.lod], cursor, section)) {
                transient = true;
                if (!cursor) note(h, "waiting for outer stream", section);
                return false;
            }
            if (generic) {
                const U count = peek<W>(p.model + 16);
                if (!count || count > maxSections || (i && count != job.sections)) return false;
                job.sections = count;
            }
            for (U j = 0; j < i; ++j)
                if (job.outer[j].original.parts.overlap(p)) {
                    note(h, "overlapping sections");
                    return false;
                }
            Shared why{};
            if (!exclusive(r, selected, p, &why)) {
                transient = true;
                note(h, "shared or changing model, skipped", U(why));
                return false;
            }
            if (!stage.original.fetch(p) ||
                (generic ? !stage.cloth() : !stage.prepare(selected.outer, cursor, layout.panels[i]))) {
                note(h, "unrecognised section or trim", section);
                return false;
            }
        }
        bool retry = false, mayHandoff = false;
        Parts waitFor{};
        if (detachOnly) {
            if (!job.detach(selected.outer)) {
                note(h, "trim validation failed");
                return false;
            }
        } else {
            const bool available = job.collect(lining);
            // The shirt may be private even if a different actor shares
            // the inner draw. Keep the two upload permissions independent.
            bool flexible = available;
            for (U i = 0; flexible && i < job.layers; ++i) {
                const auto& part = job.lining[i].original.parts;
                if (!exclusive(r, selected, part)) {
                    flexible = false;
                    waitFor = part;
                }
            }
            // A missing model pointer will change the selection itself once
            // streamed. Avoid unmasking and remasking the trim while waiting.
            retry = !flexible && selected.inside[cut.lod];
            // Registered providers can retain a stock cut without exposing
            // their template as a trim recipe. Recognise the actual fabric,
            // never a model name or an unverified provider-supplied ID.
            const auto& panel = job.outer[0].original;
            const bool knownShrug = generic && selected.physical == shirtSlot && job.sections == 1 &&
                                    recognised(panel, shrug[cursor]) && (cursor != 0 || panel.verifyNear());
            mayHandoff = knownShrug && !cursor && !knownLayer(selected.outer, selected.physical);
            const U cutKey = knownShrug ? shrugId : selected.outer;
            if (!available || !job.fitLayers(bottom, selected.inner, cutKey, flexible)) {
                if (!trim || !job.trimOnly(selected.outer)) {
                    transient = !available;
                    if (available || !cursor)
                        note(h, available ? "fit limits exceeded" : "inner layers unavailable");
                    return false;
                }
                if (available || !cursor) note(h, "keeping trim on original cut");
            }
        }
        auto stable = [&] {
            if (!selected.stable() || !r.stable()) return false;
            for (U j = 0; j < job.layers; ++j) {
                if (!job.lining[j].positions.empty() && !exclusive(r, selected, job.lining[j].original.parts))
                    return false;
            }
            for (U j = 0; j < job.sections; ++j) {
                if (job.outer[j].positions.empty() && job.outer[j].trim.empty()) continue;
                if (!exclusive(r, selected, job.outer[j].original.parts)) return false;
            }
            return true;
        };
        if (repeat) {
            // Solve again from the current surfaces. Do not retain vertices
            // or write to the lining a second time during a handoff.
            const auto& original = uploads[0];
            if (!mayHandoff || !original.complete || retry || original.deferred || !job.intact() || !stable())
                return false;
            const auto sent = original.sections[0].refresh(job.outer[0], d);
            if (sent == geo::Result::conflict) paused = true;
            return sent == geo::Result::sent;
        }
        if (!uploads[cursor].apply(job, d, stable, paused)) {
            transient = true;
            note(h, "fit cancelled during upload");
            return false;
        }
        if (mayHandoff && !retry && uploads[0].sections[0].changed) handoff.arm(now);
        uploads[cursor].deferred = retry;
        uploads[cursor].blocked = waitFor;
        if (h.api && cursor == 0 && nearMessages++ < 64)
            h.msg("fit %08X/%08X view=%s trim=%u moved=%u pressed=%u deferred=%u ms=%llu", selected.outer,
                  selected.inner, selected.actor == r.player ? "worn" : "preview", job.removed, job.modified,
                  job.compression.moved, U(retry), GetTickCount64() - before);
        return true;
    }
    // Rebuilding the other half of the outfit can move these rows without
    // changing a single draw. Keep the retry timer in that case.
    void choose(const Choice& target) noexcept {
        if (selected.actor != target.actor) recheck = 0;
        if (selected.outer != target.outer || selected.actor != target.actor)
            for (auto& t : attempts)
                t.wake();
        selected = target;
    }
    // The near level can remain on screen while the optional lower levels
    // stream in and out. Only the distances using a changed row need a fit.
    template <class Renderer> bool changedStreams(const Choice& target, const Renderer& d) {
        if (selected.outside == target.outside && selected.inside == target.inside) return true;
        for (U j = 0; j < std::size(uploads); ++j) {
            const U row = cuts[j].lod;
            if (selected.outside[row] == target.outside[row] && selected.inside[row] == target.inside[row] &&
                selected.drawable(j) == target.drawable(j))
                continue;
            if (!uploads[j].restore(d)) return false;
            attempts[j] = {};
            if (!j) handoff = {};
        }
        return true;
    }
    template <class Renderer, class Own> bool revalidate(const Renderer& d, Own keep) {
        for (U j = 0; j < std::size(uploads); ++j) {
            auto& applied = uploads[j];
            auto invalid = [&](const Active& part) { return part.active() && !keep(part.original.part); };
            // A busy lining should not make otherwise valid trim blink.
            // Retire that fallback only after the actual resource changes
            // or becomes private again.
            const bool released =
                applied.deferred &&
                (applied.blocked.mesh ? !applied.blocked.same() || keep(applied.blocked)
                                      : applied.liningReady(selected.inside[cuts[j].lod], j));
            if (released || std::any_of(std::begin(applied.lining), std::end(applied.lining), invalid) ||
                std::any_of(std::begin(applied.sections), std::end(applied.sections), invalid)) {
                // Another actor sharing the far mesh must not reset a
                // private near draw that is still in use in the mirror.
                if (!applied.restore(d)) {
                    paused = true;
                    return false;
                }
                if (!j) handoff.due = 0;
                attempts[j] = {};
            }
        }
        return true;
    }
    bool readyAt(ULONGLONG now) noexcept {
        for (U j = 0; j < std::size(uploads); ++j)
            if (!uploads[j].complete && now >= attempts[j].due) {
                // Null model rows need no polling. The next selection
                // snapshot includes the pointer as soon as it streams in.
                if (!selected.drawable(j)) continue;
                cursor = j;
                return true;
            }
        return false;
    }

    template <class Renderer> void update(const Bridge& h, ULONGLONG now, Renderer& d, geo::Roster& roster) {
        if (now < next) return;
        next = now + 32;
        Choice target{};
        const bool found = !paused && pick(roster, target, bottom);
        if (owns) {
            if (!found || !selected.sameGarments(target)) {
                if (!retire(h, d)) return;
            } else if (!changedStreams(target, d))
                return;
        }
        if (!found) return;
        if (!owns) {
            owns = true;
            cursor = 0;
        }
        choose(target);
        if (!d.open(h.base)) {
            note(h, "unsupported renderer");
            next = now + 5000;
            return;
        }
        if (now >= recheck) {
            recheck = now + 500;
            if (!revalidate(d, [&](const Parts& p) { return p.same() && exclusive(roster, selected, p); }))
                return;
        }
        if (handoff.take(now)) {
            cursor = 0;
            inspect(h, roster, d, now, true);
            return;
        }
        if (readyAt(now)) {
            const bool trim = tailoredCut(selected.outer);
            transient = false;
            if (inspect(h, roster, d, now))
                attempts[cursor] = {};
            else
                attempts[cursor].failed(now, transient, trim);
            next = now + (trim ? 1 : 40);
        }
    }
};
struct Runtime {
    Controller upper{}, lower{true};
    geo::Display renderer{};
    ULONGLONG next{};
    void release(const Bridge& h) noexcept {
        next = 0;
        geo::presentation.refresh(geo::View::unknown);
        for (auto* c : {&upper, &lower}) {
            if (c->owns) c->stop(h, renderer);
            c->next = 0;
        }
    }
    void sample(const Bridge& h, ULONGLONG now, U view) noexcept {
        const auto visibility = geo::decodeView(view);
        if (!h.base || visibility == geo::View::unknown) {
            if (upper.owns || lower.owns || geo::presentation.view != geo::View::unknown) release(h);
            return;
        }
        if (now < next) return;
        if (geo::presentation.view != visibility) {
            geo::presentation.refresh(visibility);
            upper.next = lower.next = next = 0;
        }
        if (now < upper.next && now < lower.next) return;
        geo::Roster roster{};
        if (!roster.init(peek<P>(h.base + Costume::player), peek<P>(h.base + Costume::actors), h.base)) {
            release(h);
            next = now + 200;
            return;
        }
        // Keep the two controllers independent. The upper controller owns
        // position changes to a one-piece. The lower one only tucks its lining.
        const bool identifying = !renderer.tried;
        for (auto* c : {&upper, &lower}) {
            try {
                c->update(h, now, renderer, roster);
            } catch (...) {
                c->paused = true;
                c->stop(h, renderer);
                if (h.api) h.msg("fit suspended after allocation failure");
            }
        }
        if (identifying && renderer.profile && h.api)
            h.msg("fit renderer=%s", renderer.profile->name);
    }
};
// The adapter owns one script thread. No worker can publish a delayed fit
// after an outfit has changed or after the adapter has stopped.
inline Runtime runtime;
inline void tick(const Bridge& bridge, unsigned long long now, uint32_t view) noexcept {
    runtime.sample(bridge, now, view);
}
inline void stop(const Bridge& bridge) noexcept {
    runtime.release(bridge);
}
} // namespace vf::win::fitting
