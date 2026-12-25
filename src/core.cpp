// SPDX-License-Identifier: MPL-2.0
#include "viceframework.hpp"
namespace vf {
FitMap resolveFits(const Item& x, const std::vector<Id>& required,
                   const std::map<std::string, Resource>& models) {
    need(x.source == Source::model && !required.empty() && required.size() <= maxFits,
         "no template fitting states");
    const bool shared = x.fits.size() == 1 && x.fits.count(0);
    need(shared || x.fits.size() == required.size(), "fit count differs from template");
    FitMap out;
    for (auto key : required) {
        need(key && key != UINT32_MAX && !out.count(key), "duplicate or invalid fitting state");
        const auto it = x.fits.find(shared ? 0 : key);
        need(it != x.fits.end(), "model missing for fit " + code(key));
        auto mesh = models.find(it->second);
        need(mesh != models.end() && mesh->second && mesh->second != UINT64_MAX,
             "unavailable model " + it->second);
        out.emplace(key, mesh->second);
    }
    return out;
}
static bool slotValid(Id value) {
    return (value & 0x0fffffffu) != 0x0fffffffu;
}
Resource Models::load(const Model& m, Stream& api) {
    if (auto it = ids_.find(m.stem); it != ids_.end()) return it->second;
    need(!refused_.count(m.stem), "previously refused model " + m.stem);
    refused_.insert(m.stem);
    validateModel(m);
    std::array<Binding, 3> bindings{};
    for (size_t i = 0; i < bindings.size(); ++i) {
        auto& b = bindings[i];
        b = api.bind(m.files[i]);
        need(b.resource && b.token < 0xffffu && b.type < 255 && b.hash32 && b.hash64 &&
                 b.hash64 != UINT64_MAX,
             "model was not bound as a resource: " + m.files[i].stem);
        need(i == 0 || b.type == bindings[0].type, "inconsistent asset types across levels");
        need(tokens_.insert(b.token).second && keys_.insert(b.hash32).second &&
                 names_.insert(b.hash64).second,
             "duplicate resource name or token: " + m.files[i].stem);
        need(!api.lookup(b), "existing resource would be replaced: " + m.files[i].stem);
    }
    for (const auto& b : bindings) {
        need(!api.lookup(b), "asset became occupied during registration");
        const auto slot = api.add(b);
        need(slotValid(slot) && slots_.insert(slot).second, "streamer refused a new unique slot");
        auto seen = api.lookup(b);
        need(seen && *seen == slot, "registered slot did not resolve back to the same asset");
    }
    ids_.emplace(m.stem, bindings[0].hash64);
    return bindings[0].hash64;
}
void Registration::stop(Host& host, const Item& x) noexcept {
    if (!withdrawn_) {
        withdrawn_ = true;
        host.withdraw(x);
    }
    state_.phase = Phase::failed;
}
void Registration::tick(Host& host, const Item& x, unsigned limit) {
    if (state_.phase == Phase::failed) return;
    const auto phase = state_.phase;
    try {
        const auto result = phase == Phase::waiting  ? host.stage(x)
                            : phase == Phase::staged ? host.publish(x)
                                                     : host.check(x);
        state_.reason = result.why;
        if (result.step == Step::fail) {
            stop(host, x);
            return;
        }
        if (result.step == Step::wait) {
            if (phase == Phase::listed || ++state_.attempts >= limit) {
                state_.reason = (phase == Phase::listed ? "withdrawn: " : "timeout: ") + state_.reason;
                stop(host, x);
            }
            return;
        }
        state_.phase = phase == Phase::waiting ? Phase::staged : Phase::listed;
        state_.attempts = 0;
    } catch (const std::exception& e) {
        state_.reason = e.what();
        stop(host, x);
    } catch (...) {
        state_.reason = "unrecognized host failure";
        stop(host, x);
    }
}
} // namespace vf
