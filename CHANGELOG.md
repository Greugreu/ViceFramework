# Changelog

## 0.3.0 · Unreleased

- Set a garment’s layer in Pack Studio. See its role in the item list and fix a mismatched template before exporting. Automatic placement leaves the layer field out of new manifests.
- Use **Outfit** to try different combinations in the editor. The preview leaves the export unchanged. The new example includes swim separates, a wrap top and cutoffs.
- The validator and both adapters check layer assignments. An item keeps its product ID when its layer changes.
- Wardrobe integrations can look up a listed garment and request a plan to combine compatible layers or remove a checked piece. The plan keeps the player’s choices separate from bundled items and previous outfits.
- Pack Studio treats shoes and boots as alternatives and leaves other accessories in place. Wardrobe hosts can remove checked footwear while keeping socks and accepting a new cuff fit for the same trousers.
- Pack Studio recognises more hand-entered templates for both characters, including sports base layers. **Outfit** explains why a shared slot replaces a piece and flags pairs that share a group in the standard fit.
- The planner keeps a compatible jacket and one-piece together in either order, including when you change an inner layer.
- Host developers can use the C++20 surface fitter in the Creator Kit to measure contact, adjust flexible details and fit the outer fabric when a selection changes.
- [Layering guide](docs/layering.md) explains the seven choices, the adapter requirement and which fit checks still need the game.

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
