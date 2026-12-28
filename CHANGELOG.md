# Changelog

## 0.4.2 · 28 December 2026

**Change glasses, masks and hats without losing a layer.** Putting on glasses from the free-roam item wheel could leave a bikini top visible and remove the shirt over it. VF now keeps the layers together when an editor rebuilds the outfit before the accessory finishes loading.

### What changed

- **Item wheel.** Adding, replacing or removing a single accessory can keep the existing layer rules. VF checks the full outfit and fit data. Choosing a different garment or taking one off still works independently.
- **VISE 1.2.0.** Verified the fix in game with Vodka Continued 1.1.3 and Modmee 0.43.6. Glasses, a mask and a hat all kept the Tie Front Shrug over the Ribbon Tie Bikini Top. Modmee is optional. If you use it, you can leave `dress_gate=1` enabled.

### Updating

Close the game and launcher. Back up your save and `vise_item_preload.txt`, then extract **one** adapter into the VODKA root. Keep existing packs, item keys and preload entries. Packs made for 0.4.0 and 0.4.1 need no re-export. [Compatibility and test results](https://github.com/Greugreu/ViceFramework/blob/v0.4.2/docs/testing.md)

## 0.4.1 · 28 December 2026

**Layered outfits now carry through to Modmee’s character preview.** Put on a compatible outfit in the home or trunk wardrobe, then open the editor. The preview keeps the layers you wore in free roam. Modmee remains optional.

### Fixes

- **Wardrobe previews.** Applying a body preset could drop a top or bikini bottom when an editor rebuilt the same outfit. VF now checks the complete item and fit list before carrying the layer rules over to the copy. Modmee users can keep `dress_gate=1`.
- **Character editor.** Opening Modmee after leaving the wardrobe could show only the bikini under a layered top. VF now verifies the copy against the outfit currently worn. Selecting new clothes inside Modmee still uses its own controls.
- **Footwear.** After you remove shoes, previewing or confirming a single garment in the same visit no longer brings back a suggested pair. You can still select footwear directly.
- **Automatic fitting.** Added support for the standard Windows x64 build of Vodka Continued 1.1.3. The fitter still recognizes VODKA 0.9.2 and Continued 1.1.1.
- **Creator packs.** Fixed an alternate-fit check that could reject a valid `preserve_torso` garment and keep it off the rack. VF still checks that each garment has independent coverage records.

### Updating

Close the game and launcher. Back up your save and `vise_item_preload.txt`, then extract **one** adapter into the VODKA root. Keep existing packs, item keys and preload entries. Packs made for 0.4.0 need no re-export. [Compatibility and test results](https://github.com/Greugreu/ViceFramework/blob/v0.4.1/docs/testing.md)

## 0.4.0 · 27 December 2026

**Live wardrobe layering is now built into both adapters.** Install either the VISE or Standalone ZIP to mix supported garments in the home or trunk wardrobe. No extra wardrobe plugin, Creator Kit or clothing pack is required.

### For players

- Choose an inner or outer garment first. Changing a bra or bikini can keep a compatible top, shorts or dress in place. Jackets can sit over compatible shirts and one-pieces.
- Select a checked garment to remove it independently. VF filters automatic replacements in the same visit, including removed shoes that the dress rack could bring back.
- On supported Lucia garments, the fitter adjusts contact areas at selection time and tucks known bundled straps, ties and bows. Original surfaces are restored on a change of outfit.
- The wardrobe respects existing ownership and native slot conflicts. Some cuts, animation poses and combinations still need garment-specific work.

### For creators

- Pack Studio, the CLI and both adapters understand `"coverage": "preserve_torso"` for compatible original models and restyles. VF prepares separate coverage records so sheer garments can show the torso underneath without changing the original cut. The material and its transparency still come from the garment.
- Existing v1 packs, item keys and preload mappings carry forward. The provider and planning APIs remain available. Companion mods can query `vf_wardrobe_status_v1` before applying their own fitting.
- For compatibility details, see [layering](https://github.com/Greugreu/ViceFramework/blob/v0.4.0/docs/layering.md). To use pack registration alone, create an empty `plugins/ViceFramework/disable-wardrobe.txt` and restart the game.

## 0.3.0 · 27 December 2026

**Plan outfits before you export.** Pack Studio now lets you assign each garment a layer and try combinations offline. Both adapters provide the same planning interface for wardrobe mods. **In-game layering requires a compatible wardrobe mod.** This release contains no clothes or changes to the stock wardrobe menus.

### For creators

- Choose **Automatic** or one of seven layers for a garment. The editor flags incompatible templates and shop placements. Changing the layer keeps the same product ID.
- Open the [four-piece example](https://github.com/Greugreu/ViceFramework/blob/v0.3.0/examples/example.layers/wardrobe.json) in Pack Studio and select **Outfit**. Add the wrap, cutoffs and swim separates in any order. Remove one piece at a time without changing your exported pack.
- See why a garment replaces another when they share a physical slot. Studio warns when two known templates share a group in their standard fit, including three Paneled Bustier finishes. Try boots in place of shoes while keeping a hat selected, or a jacket over a compatible one-piece.

### For wardrobe mod developers

- Both adapters export `vf_layer_lookup_v1` and `vf_layer_plan_v1`. Look up registered products and plan changes using the current outfit, the proposed outfit and the player's confirmed action.
- The planner distinguishes chosen layers from bundled defaults. It supports removing a checked item, keeping a jacket over a one-piece and dropping a proposed footwear replacement while preserving socks and allowing a trouser cuff adjustment.
- The Creator Kit includes a C++20 surface fitter for selection changes. Measure contact, tuck covered details and adjust the outer fabric within limits. The host supplies both surfaces and applies the result. See the [integration guide](https://github.com/Greugreu/ViceFramework/blob/v0.3.0/docs/layering.md#host-integration).

### Updating from 0.2.0

Close the game and back up your save and `vise_item_preload.txt`. Extract **one** adapter into the VODKA root. Keep existing v1 packs, item keys and preload entries. If you use VISE 1.0.0, enable Game UI text.

Packs with an explicit `layer` field need a 0.3.0 adapter. Choose **Automatic** in Studio to omit that field for players on 0.2.0. Existing packs without the field still work.

### What was tested

Automated tests cover all 720 removal orders of a six-piece outfit, 576 Studio outfit orders, template conflicts, fitting on synthetic meshes and both Windows adapters. The [test guide](https://github.com/Greugreu/ViceFramework/blob/v0.3.0/docs/testing.md) distinguishes those checks from in-game testing. Studio cannot predict rigging, movement or clipping. Try your own exports in game.

[Compare 0.2.0 with 0.3.0](https://github.com/Greugreu/ViceFramework/compare/v0.2.0...v0.3.0)

## 0.2.0 · 26 December 2026

**Check your model, package it and install it.** Pack Studio now builds a clothing ZIP in the browser. The VISE adapter also discovers packs in active VISE packages and can list a garment supplied by another plugin.

### For creators

- Open `studio/index.html` from the Creator Kit, choose **Build ZIP** and supply the base, `+hi` and `+lo` ZDDs for each new model. Pack Studio checks the filenames, resource headers, section sizes and internal model IDs. Correct a single file without picking the others again.
- **Download ZIP** creates a pack that players can extract at the VODKA root. Shared models are included once. **Export JSON** still saves the manifest separately.
- A cooperating VISE plugin can keep its own kit ID, model and rendering rules while ViceFramework handles its listing, labels, price, wardrobe entry and startup mapping. The [provider guide](https://github.com/Greugreu/ViceFramework/blob/v0.2.0/docs/pack-format.md#native-provider) describes the opt-in interface.

### For players

- The VISE adapter targets **VISE 1.0.0**. It finds packs in the shared folder and in enabled VISE packages. Install each namespace in one place.
- A missing provider or unavailable Modmee entry no longer blocks unrelated items. A duplicate pack namespace still blocks both copies. Conflicting products are reported in the log.
- The standalone adapter remains available for VODKA without VISE. It supports direct model packs, material variants and resident kits. Native providers and Modmee links require the VISE adapter and the matching plugin.

### Updating from 0.1.1

Close the game and back up your save and `vise_item_preload.txt`. Extract **one** adapter into the VODKA root. Keep existing packs, product IDs and preload entries. If you use VISE, enable Game UI text. The Creator Kit runs separately and includes no game assets.

### What was tested

A provider garment was previewed and purchased beside a stock item on VISE 1.0.0. It loaded equipped on a cold start alongside a second custom garment. The provider's own fit was checked while standing and walking. The garment and its fitting code are separate from this release.

Direct imports of original creator meshes, standalone registration and Modmee integration have automated fixture coverage. A successful file check cannot verify a garment's rigging, appearance or movement in the game. See the [test plan](https://github.com/Greugreu/ViceFramework/blob/v0.2.0/docs/testing.md).

[Compare 0.1.1 with 0.2.0](https://github.com/Greugreu/ViceFramework/compare/v0.1.1...v0.2.0)

## 0.1.1

Fixed shared pack and companion discovery when VISE launches a temporary or packaged copy of the adapter. Added guidance for original models and checks for independent garments using the same template.

## 0.1.0

First public preview with standalone and VISE adapters, a command-line validator and Pack Studio for garment manifests.
