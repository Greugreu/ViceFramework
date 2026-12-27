// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "viceframework_layers.hpp"
#include "viceframework_wardrobe.h"

namespace vf::win::live {
using Key = std::uint32_t;
using Row = vf_clothing_row_v1;
inline constexpr Key bottomDefault = 0x41102f7bu;
inline constexpr Key standard = 0x44e21c90u;
inline constexpr Key lucia = 0xd058819fu;
inline constexpr Key jason = 0x072b3ff4u;

// The game stores the physical slot, inventory category and replacement
// family separately. Two products in the same slot cannot coexist.
struct Department {
    Key family{}, category{};
};
constexpr Key matchingBand(Key product) noexcept {
    switch (product) {
    case 0x0fc8e536:
        return 0x28d00594;
    case 0x32682a74:
        return 0x244dfc90;
    case 0x821f49e1:
        return 0x0c774cdf;
    case 0x93dded5e:
        return 0x1e997123;
    default:
        return 0;
    }
}
constexpr Key stockLayer(Key item, Key slot) noexcept {
    if (!item || !slot || (matchingBand(item) && slot != 0x34596ce1) ||
        (item == bottomDefault && slot != 0x768bc00a))
        return VF_LAYER_AUTO;
    return Key(physicalLayer(slot, item));
}
constexpr Key accessory(Key slot, Key id) noexcept {
    switch (slot) {
    case 0xd7c6badd:
    case 0x777ec6ef:
        return 0xce9d7306;
    case 0x7b420f92:
        return 0xeb0a5f65;
    case 0xd49a5421:
    case 0xaa762282:
    case 0x7a4cdfc3:
        return 0x3d13303b;
    case 0x9925c067:
        return 0x851ebbd3;
    case 0x119f1244:
        return 0x47d7c9da;
    case 0x7505ef42:
    case 0xbf718b3a:
        return 0x04d4c7f4;
    case 0x284f1925:
        return 0xd6f7c02e;
    case 0x7939aa29:
        return 0x1385e609;
    case 0x1b2ae76c:
    case 0xcc2298f7:
        return 0x0c1e65ee;
    case 0xe42fa6f7:
        return 0x2fc8935f;
    case 0x7fe84e9e:
    case 0x192e2c0b:
        return 0x4a82d6bd;
    case 0xbcc9a791:
    case 0x45a97776:
    case 0xb2adc02d:
        return 0x84c9a47f;
    case 0xeabe0032:
        return 0x9989398b;
    case 0xf8bb65be:
        return 0x1d2c5001;
    case 0xb8f8d0ae:
        switch (id) {
        case 0x2837bb8e:
        case 0x2c8cc438:
        case 0x3aea60f3:
        case 0x5f5ca9d3:
            return 0x04d4c7f4;
        default:
            return 0x851ebbd3;
        }
    default:
        return 0;
    }
}
constexpr Department department(Key id, Key slot) noexcept {
    constexpr Department tee{0x025dd593, 0xe1452659}, blouse{0xf3c4b861, 0x290b0496},
        sweater{0x106d71ba, 0xdba10e76}, dress{0x7b3af719, 0x983d1002};
    const auto kind = stockLayer(id, slot);
    if (kind == VF_LAYER_INNER_TOP) return {0x3edc3c10, 0x341eab3c};
    if (kind == VF_LAYER_INNER_BOTTOM) return {0x75eb6957, 0xf49ea382};
    if (kind == VF_LAYER_ACCESSORY) {
        auto rack = accessory(slot, id);
        return {rack, rack};
    }
    if (!kind) return {};
    switch (slot) {
    case 0xb7174333:
        switch (id) {
        case 0x051239f9:
        case 0x16d3dd7c:
        case 0x1d93b99c:
        case 0x1ddbb195:
        case 0x250779e3:
        case 0x2cbdc5d9:
        case 0x45d40b48:
        case 0x45e381a0:
        case 0x4949086f:
        case 0x6cac4f35:
        case 0x6e2948af:
        case 0x7a6deab8:
        case 0x84627521:
        case 0x91928f85:
        case 0x97e3270f:
        case 0x9fd42c08:
        case 0xabefd234:
        case 0xb1bf5ac7:
        case 0xcf6e4eb2:
        case 0xe044705e:
        case 0xf40317db:
        case 0xf45ee009:
        case 0xfb4e2551:
            return blouse;
        case 0x0bb17d98:
        case 0x996c190f:
        case 0xb96f5915:
            return sweater;
        default:
            return tee;
        }
    case 0x34596ce1:
    case 0x3f50f104:
    case 0x96b79275:
        return tee;
    case 0x1b3e549c:
        return blouse;
    case 0x690ffee0:
        return sweater;
    case 0x70d4be6a:
        return {0x106d71ba, 0x5e5f46bd};
    case 0xb82d0dba:
        return {0x022bd537, 0x6f58734f};
    case 0xac641c9a:
        return {0x022bd537, 0x74f87004};
    case 0x917311a8:
    case 0x4e347dc1:
        return {0x7b3af719, 0x192cc69e};
    case 0x1d4c528a:
        if (id == 0x31605944 || id == 0xe1881f42) return {0x69705384, 0xd6d02f82};
        return {0x7b3af719, 0x53215604};
    case 0xa0e3ab7f:
        return {0x7b3af719, 0x782a5093};
    case 0xe067789f:
        return dress;
    case 0x1fa32872:
        return {0x2d09b655, 0x918a2899};
    case 0xac82ad6b:
    case 0xb26e035d:
        switch (id) {
        case 0x13774e5e:
        case 0x34ec2ff7:
        case 0x3c1b1f99:
        case 0x4226ca6c:
        case 0x5046e6ac:
        case 0x7b81bd21:
        case 0x7ddfa321:
        case 0x88485706:
        case 0x89ca59b2:
        case 0x8fa946b4:
        case 0xfb963d4c:
            return dress;
        case 0x5eb877b8:
        case 0x60740e83:
        case 0x6ab9230d:
        case 0x8d5de856:
        case 0xa6779a8d:
        case 0xb86a3e72:
        case 0xdb670846:
        case 0xdb6ffe03:
        case 0xec27a5ec:
        case 0xec90aa99:
        case 0xff3bcc08:
        case 0x6452d4d5:
        case 0xfe635241:
            return {0, 0xcbd6dce3};
        default:
            return {};
        }
    default:
        return {};
    }
}

struct Piece {
    Row row{};
    Key category{};
};
constexpr Piece classify(Key actor, Key item, Key fit, Key slot,
                         const vf_layer_profile_v1* pack = nullptr) noexcept {
    if (!item || !fit || (actor != 1 && actor != 2)) return {};
    if (pack && (pack->abi != VF_LAYER_ABI || pack->actor != actor || pack->item != item || !pack->base ||
                 !pack->anchor || pack->slot != slot))
        return {};
    const Key model = pack ? pack->base : item;
    const auto layer = stockLayer(model, slot);
    const auto rack = department(model, slot);
    if (!layer || !rack.category || (pack && pack->layer && pack->layer != layer)) return {};
    return {{item, fit, slot, rack.family, layer, 0, matchingBand(model), 1}, rack.category};
}
} // namespace vf::win::live
