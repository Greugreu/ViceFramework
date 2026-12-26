// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stdint.h>

// Optional handoff from an already loaded VISE plugin. Export a DATA symbol
// named vf_garments_v1. No callbacks, game addresses, or DLL paths cross this
// boundary. The owner supplies a unique live kit and remains responsible for
// its renderer and any lookup needed before the first script tick.
// Publish the table on the script thread. Fill it once, set state READY last,
// and set state STOPPED before the kits or their service become unavailable.
#define VF_PROVIDER_MAGIC 0x56464731u
#define VF_PROVIDER_CAPACITY 64u
#define VF_PROVIDER_WAITING 0u
#define VF_PROVIDER_READY 1u
#define VF_PROVIDER_STOPPED 2u
#define VF_ACTOR_LUCIA 1u
#define VF_ACTOR_JASON 2u
// Only set this bit when the provider can resolve its own kit during initial
// outfit loading. It explicitly authorizes VISE's persistent KIT mapping.
#define VF_PROVIDER_EARLY_KIT 1u
// A finish of the existing cut can use the template's localized title key.
// Only the finish label of the product's private copy changes in this mode.
#define VF_PROVIDER_KEEP_TITLE 2u

typedef struct vf_garment_v1 {
    char key[76];     // creator.collection.item, ASCII, NUL terminated
    uint32_t product; // the existing kit and the only permitted product ID
    uint32_t actor;
    uint32_t template_id;
    uint32_t supplier;
    uint32_t rack;
    uint32_t anchor;
    uint32_t flags;
} vf_garment_v1;

typedef struct vf_provider_table_v1 {
    uint32_t magic; // VF_PROVIDER_MAGIC
    uint32_t size;  // sizeof(vf_provider_table_v1)
    uint32_t state;
    uint32_t count;
    // Optional. A stock owner sets this to its supplier when it preserves
    // additions by other mods. Zero makes no claim about shared stock.
    uint32_t shared_supplier;
    vf_garment_v1 garments[VF_PROVIDER_CAPACITY];
} vf_provider_table_v1;
