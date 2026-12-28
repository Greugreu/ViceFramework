# Choose where a garment fits

Open **Pack Studio → Layering** for the selected item. **Automatic** uses the template and shop anchor. With a known template, Studio shows the detected layer. If you type a custom ID, the game checks its physical slot when the adapter registers the garment.

**Try the four-piece example.** Open [example.layers](../examples/example.layers/wardrobe.json) in Pack Studio. It contains two swim pieces, a wrap top and cutoffs, each with a separate product key. Add your own three model files per garment. The example contains no game assets.

For example, to sell a cropped top and a bikini top separately, create two items with different item keys. Set the first to **Top** and choose **De’Luge Swimwear / Crop Tops**. Set the second to **Inner top** and choose **De’Luge Swimwear / Bikini Tops**. Each gets its own price, model and product ID. In a supported wardrobe with either adapter, the player can change the bikini while keeping the cropped top.

| Studio choice | `layer` value | Typical use |
| --- | --- | --- |
| Automatic | Omit the field | Infer placement from the template |
| Inner top | `under_top` | Bras, bandeaus and bikini tops |
| Top | `top` | Shirts, tanks and shrugs |
| Outerwear | `outerwear` | Jackets or coats over a compatible shirt or one-piece |
| Inner bottom | `under_bottom` | Underwear and bikini bottoms |
| Bottom | `bottom` | Skirts, shorts and pants |
| One-piece | `one_piece` | Dresses, jumpsuits and swimsuits covering both halves |
| Accessory | `accessory` | Keep the original shoe, hat or accessory slot |

**Fix a mismatch.** If the template or shop anchor belongs to a different layer, select a compatible preset or use the suggested button to change both IDs. Review the store, cut and fit IDs before building the ZIP. A suggestion takes effect only when you click it. For custom references, check that the actor, rack, template and donor all belong together.

## Plan an outfit

Open **Outfit** beside **Pack files**. Click pieces to add them. Click a checked piece again to remove just that piece. Try the swim top and cutoffs in the example, then add the wrap and swim bottoms. Removing the wrap leaves both swim pieces and the cutoffs selected.

- Each actor has a separate preview. Choose an item for that actor in the item list to see it.
- Selecting another finish for the same layer replaces the first. A one-piece takes the place of a top and bottom together. A compatible jacket can stay over it. You can put the jacket on first or last.
- You can keep a hat on when you change shoes. Studio treats the built-in footwear templates as alternatives, so choosing boots takes off the sandals. Other accessories replace each other when they share a template. The game checks additional slot and fit restrictions.
- Some training gear and mesh tops share physical slots with base layers. When both templates are known to share a slot, **Outfit** keeps your latest choice. If the pieces share a group in their standard fit, Studio keeps both selected and shows a warning. A different fitting state can change the group. Try a compatible template or verify the exact fit in game.
- **Clear** resets the preview for this character. Preview choices never change the exported items or set a player's outfit.

The warnings use sampled templates. They leave the pack unchanged, and an unlisted pairing still needs a game check. A custom template that Studio cannot classify needs an explicit layer to participate in the preview. Use **Automatic** if you prefer the runtime to decide. You can still build that pack.

## Save and share

The optional field sits on the item beside `template`. For example, a top can use `"template": "2EE664F4"` and `"layer": "top"`. Duplicating the item copies its layer. Changing the layer keeps its product ID. Check the rig and any custom fits again after changing the template.

Explicit layers need the 0.3.0 Creator Kit and adapter or later, including an explicit `"layer": "auto"`. The 0.2.0 parser rejects unknown fields. Choose **Automatic** in Studio to omit the field on export for older players. Studio also omits a hand-written `"layer": "auto"` when you reopen and export the pack. Existing v1 packs need no conversion.

## Layer clothes in the game

Both adapters include the in-game wardrobe controls. Install one, start the game and use clothing you own in the **home or trunk wardrobe**. The store, story outfits and inventory still follow the game’s rules. No custom pack is required.

1. Choose a bra or bikini and a compatible top, in either order. To swap the inner piece, select another one under the same top. Try the same with bikini bottoms and shorts.
2. Select a checked piece again and use **Remove**. VF keeps other compatible pieces and filters automatic replacements from that wardrobe visit. After removing shoes, preview or equip another garment to keep the feet bare. Choose shoes directly to put them back on.
3. Wait for the selected models to load before judging the fit. Check the front and back and try walking. The fitter adjusts supported Lucia garments at selection, and restores them as the outfit changes. It can hide known sewn-in extras and tuck covered bows. Loose ends, unusual cuts and animated poses can still clip.

Two pieces cannot occupy one physical slot. VF leaves unknown or conflicting requests to the game. It does not change ownership, unlock items or replace the character model. For sheer tops and dresses, [torso coverage](pack-format.md) and the material’s transparency are separate settings.

Character editors are optional. See the [Modmee preview instructions](compatibility.md#character-editor-previews). An editor may rebuild the wardrobe preview under a new collection ID to apply a body preset. During the same visit, VF can recognize a recent copy of the exact outfit, even if the order of the pieces changes. VF checks the complete item and fit list before carrying over the original layer rules. A changed outfit needs its own wardrobe decision.

An editor opened later can also make a copy of the outfit you currently wear. Outside the wardrobe and shops, VF checks that the original outfit still matches the local character twice before applying its layer rules to the copy. Selecting new clothes inside an editor uses the editor’s own clothing controls.

For custom outfits, export the pieces separately and leave any optional straps or inserts on the piece that owns them. Check coverage in motion, in the wardrobe mirror and at different distances. A custom model can share a template with a stock garment while using a different mesh.

## Host integration

Use [the C header](../include/viceframework_wardrobe.h) with one loaded adapter. Resolve exports from the same module and keep it loaded while calling them. The API deals only in values.

From 0.4.0, `vf_wardrobe_status_v1()` reports whether the adapter is idle (0), actively handling wardrobe and fit (1), deferring to a recognized wardrobe host (2) or paused after a failure (3). Check this when your mod also handles outfit changes. Avoid a second writer to the same selection, mesh or menu. An idle adapter might still be starting up. To supply an independent integration, [disable VF’s built-in wardrobe](compatibility.md#live-wardrobe) before launch. The planning and pack services remain available.

1. Call `vf_layer_lookup_v1` with the product ID. A successful response identifies its actor, template, anchor, physical slot and layer. A zero cut means the geometry is unknown. Use a host’s own verified catalog for stock garments.
2. Submit only clothing rows from the current and proposed outfits to `vf_layer_plan_v1`. Set `eligible` only for pieces that can be carried from the previous outfit. Give shoes and boots the same nonzero family if they share a wardrobe category. Keep socks in their own family. Include the precise bundled item on the outer row when known. Group zero means the host must verify groups later.
3. For an ordinary change use `VF_LAYER_COMPOSE` and selected ID zero. For a confirmed removal send `VF_LAYER_REMOVE` and the checked product ID. For an accessory, an edit with side zero drops the checked item or its suggested replacement in the same slot or family. Check both the slot and the item ID. A missing snapshot, an empty outfit and an unchanged outfit are distinct states.
4. On `VF_LAYER_REJECT`, discard the entire plan. On `VF_LAYER_KEEP`, retain the incoming set. On `VF_LAYER_CHANGE`, verify the actor, snapshot, ownership, fits and conflicts again. Apply the whole set to the temporary request or roll it back. Keep saved outfits, body data and unrelated slots outside the transaction.

The ABI accepts at most 32 clothing rows per snapshot and returns up to seven edits. Calls do not equip anything directly. Run the tests in [the test guide](testing.md) before integrating a new host.

### Fit garments at selection

The Creator Kit includes [a C++20 surface fitter](../include/viceframework_fit.hpp) for host developers. It accepts triangles and positions in millimetres. Studio can check the layer assignments in a pack. A physical fit still needs the two actual garments in the same coordinate system.

1. When a selection changes, take fresh copies of the original inner and outer surfaces for that actor and detail level. Include every fabric section. Keep a mapping back to the original vertices.
2. If the lining can move, supply one `vf::drape::Compliance` per inner vertex. Set travel to zero for fixed parts. `Conform::solve` projects along the supplied outward directions and presses only points covered by the outer surface. A bow can tuck under a waistband while exposed ends stay in place.
3. For an adjustable outer garment, pass the resulting lining and the original outer surface to `Fit::solve`. Use the host's packing callback to enforce its position limits. Inspect contacts, crossings and maximum movement before committing.
4. Discard failed or stale candidates. Check that the host owns both buffers and that the selection still matches, then apply both changes together. Restore the original geometry on deselection, streaming changes or an interrupted upload.

This is a bounded fit in the original pose. Animation, unusual seams and movement can still cause clipping. The header makes no renderer calls. See the [synthetic tests](../tests/fit_test.cpp) in the Creator Kit for examples. Compile them as C++20 with the kit’s `include` directory on the include path.
