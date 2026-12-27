// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stdint.h>

// In-process, value-only policy API for wardrobe hosts. Both game adapters
// expose vf_layer_plan_v1 and vf_layer_lookup_v1. No ownership changes,
// game pointers, display names or executable callbacks belong in a pack.
// Resolve vf_wardrobe_status_v1 at runtime (0.4.0+). The return value
// describes the live menu integration only. Pack registration is separate.
#define VF_WARDROBE_IDLE 0u
#define VF_WARDROBE_ACTIVE 1u
#define VF_WARDROBE_DELEGATED 2u
#define VF_WARDROBE_PAUSED 3u
typedef uint32_t (*vf_wardrobe_status_fn_v1)(void);

#define VF_LAYER_ABI 1u
#define VF_LAYER_ROWS 32u
#define VF_LAYER_EDITS 7u
#define VF_LAYER_AUTO 0u
#define VF_LAYER_INNER_TOP 1u
#define VF_LAYER_TOP 2u
#define VF_LAYER_OUTERWEAR 3u
#define VF_LAYER_INNER_BOTTOM 4u
#define VF_LAYER_BOTTOM 5u
#define VF_LAYER_ONE_PIECE 6u
#define VF_LAYER_ACCESSORY 7u

#define VF_LAYER_COMPOSE 0u
#define VF_LAYER_REMOVE 1u
#define VF_LAYER_REJECT 0u
#define VF_LAYER_KEEP 1u
#define VF_LAYER_CHANGE 2u

typedef struct vf_layer_profile_v1 {
    uint32_t abi, actor, item, base, anchor, slot, layer;
    // Known source geometry for a restyle or resident kit only. A model
    // can use the same fitting template with entirely different geometry.
    uint32_t cut;
} vf_layer_profile_v1;

typedef struct vf_clothing_row_v1 {
    uint32_t item, fit, slot; // Current physical slot and fit, both nonzero.
    uint32_t family, layer;   // Native wardrobe slot and logical layer.
    uint32_t group;           // Exclusion group, zero when unknown.
    uint32_t bundled;         // Exact automatic underlayer supplied by this outer, or zero.
    uint32_t eligible;        // Host permits a carry from the previous outfit.
} vf_clothing_row_v1;

typedef struct vf_wardrobe_request_v1 {
    uint32_t abi, action, selected, before_count, incoming_count;
    // Send garment rows only. An empty set is distinct from a missing snapshot.
    vf_clothing_row_v1 before[VF_LAYER_ROWS], incoming[VF_LAYER_ROWS];
} vf_wardrobe_request_v1;

typedef struct vf_clothing_edit_v1 {
    // Side is 1 for upper, 2 for lower, 3 for both. Zero is a drop
    // confined to the checked accessory slot or family, including footwear.
    // At least one key must be nonzero. A carry may replace an automatic layer.
    uint32_t side, slot, remove_item, remove_fit, add_item, add_fit;
} vf_clothing_edit_v1;

typedef struct vf_wardrobe_plan_v1 {
    uint32_t abi, count;
    vf_clothing_edit_v1 edits[VF_LAYER_EDITS];
} vf_wardrobe_plan_v1;

// Callers keep the module loaded for each call. Check the return value,
// revalidate ownership and snapshot identity, then apply edits atomically.
// Never apply a partial plan or treat a failed lookup as an empty outfit.
typedef uint32_t (*vf_layer_plan_fn_v1)(const vf_wardrobe_request_v1*, vf_wardrobe_plan_v1*);
typedef uint32_t (*vf_layer_lookup_fn_v1)(uint32_t item, vf_layer_profile_v1*);
