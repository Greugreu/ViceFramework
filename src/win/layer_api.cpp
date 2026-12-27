// SPDX-License-Identifier: MPL-2.0
#include "layer_registry.hpp"

extern "C" __declspec(dllexport) uint32_t vf_layer_plan_v1(const vf_wardrobe_request_v1* in,
                                                           vf_wardrobe_plan_v1* out) noexcept {
    if (!out) return VF_LAYER_REJECT;
    *out = {};
    return in ? vf::planLayers(*in, *out) : VF_LAYER_REJECT;
}
extern "C" __declspec(dllexport) uint32_t vf_layer_lookup_v1(uint32_t item,
                                                             vf_layer_profile_v1* out) noexcept {
    if (!out) return 0;
    *out = {};
    try {
        return vf::win::layers.get(item, *out) ? VF_LAYER_ABI : 0;
    } catch (...) {
        return 0;
    }
}
