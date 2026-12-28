# Compatibility and recovery

This guide covers **ViceFramework 0.4.2** for single-player on Windows x64, game build `1.0.2.1`. See the [0.4.0 guide](https://github.com/Greugreu/ViceFramework/blob/v0.4.0/docs/compatibility.md) if you are staying on the previous release. Back up your save and `vise_item_preload.txt` before an upgrade.

## Loader combinations

| Environment | Adapter | Direct models | Materials and resident kits | Modmee links | Native providers |
| --- | --- | --- | --- | --- | --- |
| VODKA without VISE | `mods/ViceFramework.dll` | Yes | Yes, with compatible donors | Skipped | Skipped |
| VODKA with VISE 1.0.0, 1.1.0 or 1.2.0 | `plugins/ViceFramework.asi` | Yes | Yes, with compatible donors | Requires active Modmee | Requires the declared provider ASI |
| No game loader | CLI and Pack Studio | File checks and ZIP export | Manifest checks | Manifest and optional CLI index checks | Manifest checks only |

“Yes” indicates an implemented registration path tested with fixtures. VODKA 0.9.2 is the target native loader. The standalone build binds its own script and text callbacks on the supported image. It includes a private subset of [VISE](https://github.com/letilav0/VISE/tree/v1.0.0) services. The VISE adapter uses the host's script tick, native store, item and Game UI text services.

The standalone loader yields to an active VISE core or ASI. It also checks for `vise_core.dll` and `xinput1_4.dll` together at the VODKA root, since the VISE proxy may start later. If that pair is present, install the ASI. A second adapter cannot claim the same process's registration marker. Close the game completely before switching builds.

Both adapters look in `plugins/ViceFramework/packs/`. The folder name is a data convention even on a standalone installation. Never put a model pack into `mods` or the framework DLL into `plugins`.

### Automatic fitting

The fitter recognizes the standard Windows x64 releases of VODKA 0.9.2 and Vodka Continued 1.1.1 and 1.1.3. It checks the exact executable, the loaded routines and the graphics buffer before updating a garment. An unrecognized renderer leaves the original fit in place. Wardrobe selection and pack registration run independently.

Look for `fit renderer=Vodka Continued 1.1.3` on the first fitting attempt. A later fit entry with the item IDs and movement counts shows what changed. For an offline check, pass one or more local renderer executable paths to `vf_fitting_tests.exe`. The test reads the images without launching them.

### Character editor previews

The wardrobe works without a character editor. With [Modmee 0.43.6](https://github.com/Modmee/modmee-character-editor/releases/tag/v0.43.6) on VISE 1.1.0 or 1.2.0, leave `dress_gate=1` enabled for the body preset in the wardrobe. Put on a compatible outfit in the home or trunk wardrobe and return to free roam. Open the character editor to preview that outfit. Use the shortcut you assigned in Modmee.

When an editor requests a copy, VF checks the complete item and fit list. `Wardrobe rebuilds` in the log counts copies during a wardrobe visit. `Outfit mirrors` counts copies checked against the outfit currently worn. A different item set needs its own wardrobe decision. Changes you make inside the character editor use its own clothing controls.

### Free-roam item wheel

Changing glasses, a mask or a hat can trigger an outfit rebuild while the previous outfit is still visible. For up to 1.5 seconds, VF can match a copy of that request against the previous outfit if only one recognized accessory slot changed. It checks the player and the whole outfit twice. Clothing changes, footwear changes and shop previews are excluded. The `Outfit accessories` log entry counts eligible requests and copies that needed this check.

### VISE startup and updates

Since 0.1.1, VF finds the shared pack folder and root preload file even when [VISE](https://github.com/letilav0/VISE/blob/v1.0.0/core/src/offline_plugin_manager.cpp) runs the adapter from `plugins/.vise-hot/` or `packages/<id>/plugins/`. A leftover file alone does not activate a companion.

The VISE adapter also reads packs inside active [VISE packages](https://github.com/letilav0/VISE/blob/v1.0.0/core/include/vise/mod_package.hpp). Put each namespace in **one** location.

| Location under the VODKA root | Who reads it |
| --- | --- |
| `plugins/ViceFramework/packs/<namespace>/wardrobe.json` | Both adapters |
| `packages/<id>/ViceFramework/packs/<namespace>/wardrobe.json` | VISE adapter with an active `packages/<id>/vise.mod.json` |

Use the shared location for packs that must work with either adapter. Do not copy a packaged pack there as well. A duplicate namespace blocks both copies. Distinct products can share a template, rack and retailer. When a product ID clashes with another ID or a source, VF reports the conflict and isolates the affected registrations where possible. Invalid manifests and ambiguous namespaces can still block entire packs.

Close the game before updating VF, a companion or any pack. Leave `vise_item_preload.txt` and your artist packs in place. Pack discovery runs at startup. Never install packs into `.vise-hot`. If a manager omits the empty `packs` folder, installing a pack with the standard layout creates it.

## Live wardrobe

Both adapters include layering for the local home and trunk wardrobe, even with no pack installed. In `vise.log` or `mods/ViceFramework.log`, check for `Live wardrobe active` after the supported game build loads. An empty pack folder is fine. You can try [these wardrobe steps](layering.md#layer-clothes-in-the-game) with stock items.

The adapter checks that its five wardrobe handlers are available. For shared inventory locking, it verifies the game’s wardrobe calls and leaves other mods’ lock handlers in place. It observes the item list and leaves category navigation to the game and other menu extensions. A recognized external layer host keeps control of wardrobe actions. When another mod occupies a required function, VF leaves it alone and keeps pack registration separate. Avoid two mods adjusting the same clothing at once.

To keep the adapter for pack registration and use a different wardrobe mod, close the game and create an empty file named `plugins/ViceFramework/disable-wardrobe.txt`. This disables VF’s built-in wardrobe and runtime fitting on the next launch. Remove the file and restart to re-enable them. The file is optional and applies to either adapter.

## How a product is registered

1. Read the eligible pack folders and validate the manifests and declared resources. Check namespaces, model names, product IDs and source references across locations.
2. Resolve a stable product ID. Check the stock template, character, shop anchor, layer, existing tables and preload mapping. A previously registered item can prepare its kit early during a save load.
3. For an original model, bind the three levels, require free slots and check each newly registered handle. An occupied slot or an incompatible streaming service blocks the model. The adapter has no replacement operation.
4. For ordinary packs, stage an independent kit and verify the copied parts and attachments. For a [native provider](pack-format.md#native-provider), verify its authorization and existing live kit. Reserve a title and finish, then request the item record and price.
5. Verify the shop and home wardrobe placement, then publish the supplier list. Check the price, label ownership, supplier and count. Persist the mapping only after the listing passes those checks.
6. Recheck active products periodically. If an external kit disappears or the listing changes, attempt to withdraw the affected item while preserving other list entries. The game retains any allocated streaming slots and already exposed kit records until exit. A full restart is required after changes.

Each registration attempt runs on the script tick. Work is scheduled across ticks so one large pack cannot register every item in one callback. A pack can still cause loading delays, especially with large assets. The host checks identifiers and layout. It cannot evaluate an artist's mesh, physics or texture quality.

The underlying SDK references include [native wardrobe and store operations](https://github.com/letilav0/VISE/blob/v1.0.0/docs/native-wardrobe-store.md), [shop declarations](https://github.com/letilav0/VISE/blob/v1.0.0/docs/ui/wardrobe-shop-sdk.md) and [loose asset registration](https://github.com/letilav0/VISE/blob/v1.0.0/docs/vfs-modding-guide.md). The portable rules are shared by both adapters.

## Saves and removal

- The game owns payment, inventory and outfit saves. ViceFramework requests shop entries and carries no automatic purchase, grant or equip command. It never directly edits save files.
- `vise_item_preload.txt` beside the game loader maps a registered product ID to its stock template. It allows item references to be recognized before the custom kit is ready. Brief template appearance is possible. A persistent fallback, disappearing item or changed outfit is a failed live test.
- The VISE host owns its global preload service. Standalone reads only matching product/template pairs from eligible installed packs for early restoration. New entries use the same file format. Other rows and `KIT` flags are preserved. Line order and spacing can change when a service writes the map.
- Up to 64 item mappings are available across the shared file. A matching `KIT` row is accepted for a provider that explicitly supports early lookup with `VF_PROVIDER_EARLY_KIT`. A conflicting template, malformed row, unauthorized forced kit or full map can block a listing. Never delete the shared file to clear one product.
- To switch adapters, close the game, move the old adapter outside its loader folder, install the other and keep the packs and preload file. Switch to stock clothing before removing a pack or its provider. Save in a separate slot, exit completely, move the pack outside `packs` and test on a copy. Existing saves may still refer to the product. Removal does not delete the mapping or refund a purchase.
- To recover from a failed trial, close the game, restore the previous adapter and pack set, and use the matching backups of your save and preload file. Do not mix a previous global preload backup with unrelated newer purchases.

## Other mods

- **Modmee** · The VISE integration reads the [Garment Studio library](https://github.com/Modmee/modmee-character-editor/blob/v0.43.0/source/src/garment_studio/gs_library.hpp) and waits for the selected resident kit. Keep [Modmee's own wardrobe grants](https://github.com/Modmee/modmee-character-editor/blob/v0.43.0/README.md#L1361-L1362) disabled to avoid competing ownership. No library entries are created, edited or redistributed.
- **ShopStock** · With `ShopStock.asi` present the VISE adapter waits for its stock additions before publishing. An incompatible version that changes those signals can leave products waiting.
- **SarongMaxi** · VF waits for a cooperating version to declare the De’Luge list shared and ready. Older exclusive versions still block new VF listings at that supplier. Other suppliers remain eligible.
- **Native providers** · The separately installed plugin supplies its kit and handles rendering. VF reads the `vf_garments_v1` data export from a loaded ASI. If the provider stops or the kit changes, VF attempts to withdraw its listing while leaving neighboring items and the provider’s kit intact.
- **VFS and catalog replacements** · A changed streaming entry point, including an incompatible VFS hook, blocks direct models. No callback chaining is attempted. Avoid competing edits to the same item, shop or wardrobe list. There is no hot reload.
- **Presentation** · A cloned purchase may keep a template swatch. Names, prices and IDs are separate. A bespoke texture thumbnail or a new transparent rendering pass needs additional model or UI work.

## Log guide

Look in `mods/ViceFramework.log` on standalone or search `vise.log` for `[ViceFramework]` on VISE. A log entry confirms only the stage named in the message.

| Message | What to check |
| --- | --- |
| `VISE detected` | Use the ASI under VISE. Leave only one adapter installed. |
| `Live wardrobe active` | The built-in wardrobe started. Open a home or trunk wardrobe to use it. |
| `Live wardrobe delegated` | A recognized layer host already provides the controls. |
| `Live wardrobe disabled` | Check the local opt-out file. |
| `Live wardrobe idle` or `Live wardrobe skipped` | Check the supported game version and other mods handling the same menu or clothing requests. |
| `Checked Remove skipped` | The active menu could not be verified. Leave that action to the game. |
| `Live wardrobe paused` | Exit without saving over your test slot and restart with one wardrobe integration. |
| `no eligible products` or `Nothing loaded` | If you installed a pack, check folder depth and spelling. Standalone skips Modmee and native provider sources. |
| `missing or ambiguous loaded provider` | Verify the module name and enable exactly one compatible provider ASI in VISE. |
| `provider did not authorize` | Match the provider’s item key, kit, actor, template, supplier, rack and anchor. |
| `waiting for De'Luge stock owner` | Allow the cooperating stock plugin to finish. Check its version and log if the wait persists. |
| `unsupported image` or `build check failed` | Verify build 1.0.2.1 and conflicting services. Other builds are unsupported. |
| `waiting for resident kit` | Confirm the provider, actor and exact saved appearance. |
| `waiting for the retailer` | Check the anchor, retailer and active stock mods. |
| `wrong actor, rack, or ambiguous wardrobe placement` | Pick an anchor that appears once in the intended category and once in the matching closet. |
| `existing resource would be replaced` | Export the model with a unique internal name. Check all three file levels. |
| `withheld` | Read the reason and product ID, validate the pack and restart after correcting it. |
| `incomplete rollback` | The live table changed. Exit without overwriting the test save, remove the conflicting pack and restart. |
| `listed` | Verify the actual shop item, preview, purchase, wardrobe and cold reload using the [test plan](testing.md). |
