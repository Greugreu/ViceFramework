# Testing ViceFramework

## Scope

ViceFramework 0.4.2 uses synthetic fixtures for automated tests. They exercise the compiled Windows entry points and a simulated shop without starting a game, opening a real save or executing a synthetic model.

The 0.4.2 item wheel fix was tested in free roam on VISE 1.2.0 with Vodka Continued 1.1.3 and Modmee 0.43.6. With the body preset active, the player confirmed that changing glasses, a mask and a hat kept the Tie Front Shrug over the Ribbon Tie Bikini Top. All six outfit checks matched the requested garment counts. The adapter tests also cover stale requests, deliberate garment changes, footwear, different accessory slots and altered item or fit data.

We tested the 0.4.1 wardrobe changes in game on VISE 1.1.0 with Vodka Continued 1.1.3 and Modmee 0.43.6. With the body preset enabled, the wardrobe kept a bikini under a shrug and a separate bottom under denim cutoffs. Shoes stayed off across 41 previews until a pair was deliberately selected. When the character editor opened, all 49 item and fit pairs matched the worn outfit, including both upper and lower layers. The player also confirmed the layers in free roam. This check covered the initial editor preview. The custom garments used for testing are not bundled with VF.

In a separate live check on VISE 1.0.0, a native provider garment appeared as an unlocked listing, supported preview and purchase, and loaded from two different save slots on separate cold starts. The final provider test loaded the purchased garment together with a second custom garment on a cold start. The player confirmed the fit while standing and walking. The provider handled the fabric and mesh adjustment. The provider and its assets remain separate. From 0.4.0, VF also supplies its own built-in garment fitter. Direct creator exports, the standalone adapter and Garment Studio library links have fixture coverage only.

A separate 0.4.0 check ran with the VISE adapter, Salon Plus, an empty packs folder and no external wardrobe or fitting plugin. The player kept the fuchsia Underwire Clasped Bikini Top under the ivory Tie Front Shrug, then removed the checked bikini while leaving the shrug in place. The same setup also allowed changes under Open Denim Cutoffs and the Cutout Strappy Maxi Dress. The player removed checked shoes and confirmed that they stayed off throughout the dress preview and after equipping the dress. These checks cover selected stock combinations. They do not establish that every garment fits in every pose.

| Suite | Coverage |
| --- | --- |
| `core` | JSON and identifier rules, model and Modmee metadata, conflicting names, fitting states, new slots, timeouts and withdrawal |
| `layers` | Wear and Remove on identical proposals, independent tops and bottoms, jackets over shirts or one-piece outfits in both orders, changes under a coat, bundled defaults, conflicting slots, registry ownership, footwear fallback, trouser fit changes and all 720 removal orders of a six-piece outfit |
| `live` | Preview and selection history, wardrobe changes in both directions, rejected replacements, single-garment changes after footwear removal, deliberate shoe selection, request rollback and per-outfit exclusions |
| `wardrobe_host` | Item list and local menu routes, checked-row signals, rejected requests, changed ownership, invalid fits, shared inventory lock callers, partial registration rollback, bounded retries, isolated outfit jobs, reordered copies across collection IDs and editor previews checked against the worn outfit |
| `fitting` | Runtime surface selection, garment identifiers, coexisting layers, restoration, shared drawables, delayed detail levels and supported trim |
| `fit` | Synthetic triangles, seams, covered ribbons, exposed ends, movement offsets and bounded adjustments |
| `identity` | The fixed product ID for `sample.dunes.cape` across hosts |
| `pack` | Pinned dependency files, generated fixture resources, ZIP member allowlist, duplicate exports and deterministic bytes |
| `studio` | All 33 shop presets and 82 typed template aliases, 224 shared-slot pairs, 31 standard-fit group warnings, 576 outfit orders, swaps between footwear templates, example imports, validation, variants and agreement with CLI product IDs |
| `studio_export` | Browser model checks, missing and changed files, ID boundaries, cancellation, limits and byte-for-byte ZIP comparisons with the native packer |
| `retail` | Catalog rows, labels, actor, layer, prices, independent meshes on one template, isolated coverage for sheer tops and dresses, provider consent, existing kit IDs, shared stock, rollback, late kits and VISE plugin paths |
| `standalone` | DLL startup and refusal paths, adapter ownership, text labels, private service dispatch, preload filtering and adapter switching against a simulated host |
| `distribution` | Separate Windows packages, actual import/export tables, MPL and MIT notices, matching source archives and byte-stable reruns |

The tests create scratch files under the system temporary directory. The simulated model headers are intentionally incomplete and must never be installed. The fixture store uses private data pages. No game code is called from it.

## Reproduce

On Windows, use the [build instructions](../README.md#build-the-zips). Configure in fresh build directories to verify that each adapter also works on its own.

```powershell
cmake -S . -B build/native -A x64 -DVF_STANDALONE=ON -DVF_PLUGIN=OFF
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure

cmake -S . -B build/vise -A x64 -DVF_STANDALONE=OFF -DVF_PLUGIN=ON
cmake --build build/vise --config Release
ctest --test-dir build/vise -C Release --output-on-failure
```

For the portable core and CLI on a C++20 toolchain, run

```sh
cmake -S . -B build/portable -DCMAKE_BUILD_TYPE=Release
cmake --build build/portable
ctest --test-dir build/portable --output-on-failure
```

Python 3.9+ enables `pack` and, on MSVC x64, `distribution`. Node 18+ enables `studio` and `studio_export`. Both tools are optional for compiling. Install both before configuring to exercise all 13 suites in the combined Windows build. Use `ctest --test-dir build -C Release -N` to see which suites were enabled. The DLL-only configuration skips loading the ASI, and the ASI-only configuration has no native service dependency.

## Check a distribution

Extract `ViceFramework-source.zip` into an empty folder outside the game. It sits next to `LICENSE` and `NOTICES.md` at the Creator Kit root or in `plugins/ViceFramework/` in each adapter. Rebuild and run the suites above using that extracted source.

When adding a source file to this project, mark original code with `SPDX-License-Identifier: MPL-2.0` in the appropriate comment syntax and add the path to `tools/source-files.txt`. This list controls what goes into the source archive. Keep third-party notices intact. Build from the same clean source tree that you package.

## Verify the editor

1. Open `studio/index.html` offline. The initial `atelier.tidal.wrap` ID must be `F0BBEACE`.
2. Select **Variant**, change the key to `wrap_pleated`, price to `615` and material to `51D612F9`. Expect `48F90167` and only three model files.
3. Enter a duplicated item key or duplicate fit. Export should become unavailable. Correct the duplicate, export and reopen the manifest. Check that the fitting table, price and donor survive.
4. Open `example.original` and click **Build ZIP**. Check for three missing levels and internal ID `3AFBBB5A`. Select a wrong file with a matching name, then replace it with a correct export. Confirm that **Download ZIP** stays disabled until all three pass.
5. Download the ZIP, extract it to a temporary folder, and run `ViceFramework.exe inspect` on the extracted namespace directory. Verify the current price, product ID, three model files and absence of unrelated files. Reopen the manifest to confirm that file selection resets.
6. Open each reference-only example. Confirm the dependency list and manifest-only ZIP. Studio cannot check a live Modmee library or provider.
7. Change a single item to [Native provider](pack-format.md#native-provider). Use `atelier` and `EBD00002`. Verify the displayed product ID, separate ASI dependency and manifest-only ZIP. Reopen the JSON and check that `inspect` reports the same ID. A module path or a `.asi` suffix must block export.
8. Open `example.layers` and choose **Outfit**. Select all four products, then remove the inner top. The wrap and both lower pieces should remain checked. Export the JSON and check that all four items retain their assigned layers.
9. Switch just the wrap from **Top** to **Inner bottom**. Check that the editor flags the conflict and blocks export. Apply the suggested rack only if you intend to change the template. The product ID should remain `42FE4350`.

10. Use a compatible top or one-piece. Set torso coverage to preserve the torso, export and reopen the pack. Check that the selected item has `"coverage": "preserve_torso"`. Verify that choosing the template default again omits the field.

For an optional automated browser run, install Python Playwright in a test environment and use an installed Edge browser. The browser context runs offline. The script creates synthetic files in temporary storage and discards the downloads. It covers the file pickers, drag and drop, correction of a bad model, shared finishes, duplicate fit IDs, screen widths and ZIP contents.

```powershell
python tests/studio_browser.py --channel msedge
python tests/studio_browser.py --channel msedge --kit path\to\extracted\CreatorKit --cli path\to\extracted\CreatorKit\ViceFramework.exe
```

The optional `--cli` path lets the script inspect and rebuild the four-piece pack with your compiled checker. The test compares the 12 synthetic model files, the exported manifest, all four layer names and product IDs.

Omit `--channel msedge` to use Playwright's own Chromium if installed. Playwright is optional for contributors. Running Pack Studio itself requires only a browser.

## Live acceptance checklist

**Original mesh testing is pending on both adapters.** Use an artist's own known-good B1 model and a backed-up test save. Record the adapter, build, pack version, product ID and result at each step. Do not mix the two adapters in one run.

- [ ] Boot with an empty packs folder. Confirm no items, new preload rows or startup errors.
- [ ] Install one original garment with a clearly different silhouette from its template. Verify its `listed` line, retailer, actor, rack, labels and price. Check that the shop and wardrobe display the artist's model and still offer the unmodified stock garment.
- [ ] Add a second mesh on the same template and optionally a second finish of the first design. Confirm separate IDs, the intended shapes for all fits and no stock replacements.
- [ ] Preview each design, leave without buying and confirm the previous outfit, inventory and balance.
- [ ] Buy one garment. Confirm the correct charge, ownership of that item alone, and unchanged prices and appearance for the template and neighboring clothes.
- [ ] Check the home wardrobe, alternate fitting states, face and hair, footwear, movement, seated poses, detail transitions, lighting and any transparent surfaces.
- [ ] Save in a separate slot. Exit fully, restart and inspect the first playable outfit **before** using any menu or visiting a shop. Load that same slot again from the menu and compare the garment, ownership and balance. Repeat with the original garment equipped.
- [ ] For sources supported by both adapters, use the shared pack folder and close the game before switching adapters. Keep the preload file. Verify the same IDs and purchases without duplicate rows. Repeat in the other direction.
- [ ] With VISE, test one shared pack and one active package on the same rack. Verify both products and the originals. On a disposable setup, test a duplicate namespace and a product ID collision. Confirm the log identifies each conflict and unrelated registrations survive.
- [ ] With a consenting provider, confirm one listing under the existing kit ID, correct appearance, an unchanged stock neighbor and both cold and menu reloads. On a separate test copy wearing stock clothes, stop the provider and check that its listing disappears without removing unrelated items.
- [ ] With VISE and Modmee, verify the exact active picture or plain kit. Confirm that missing or unloaded dependencies withhold the linked listing and leave unrelated garments available.
- [ ] With only one adapter and no extra wardrobe plugin, check for `Live wardrobe active` and try two compatible items in each selection order. Change just the inner piece, then reselect a checked piece. Only that piece should come off. Cancel a preview and verify that it cannot restore a previously removed item. Check that the correct layer survives returning to free roam.
- [ ] Remove shoes, select a dress and confirm the shoes stay off. Deliberately choose the same pair again. Confirm that they return.
- [ ] Remove athletic shoes, put on swimwear, then preview a mesh top, a crop top and a shrug. Check that no other pair appears on hover or confirmation. Select different shoes directly and verify they stay on.
- [ ] With an optional body preset active, check the same proportions in the wardrobe preview and in free roam. Pair the Ribbon Tie Bikini Top with a Tie Front Shrug and the Tied Thong Bikini Bottoms with Open Denim Cutoffs. Test each order. Repeat with a lingerie bra as a control. When an editor issues a copy, compare the `Wardrobe rebuilds` counts with the visible result.
- [ ] With the outfit confirmed, exit the wardrobe and wait a few seconds. Open the character editor without changing any clothing. Compare the preview copy with the player, then close the editor and check the player again. Look for `Outfit mirrors` in the VF log and the editor’s own item comparison. Repeat after changing the outfit.
- [ ] In free roam with a layered top and bottom, put on glasses using the item wheel, change pairs and take them off. Repeat with a hat and a mask. Check both layers after each action and again in the editor. Without an editor, the game can apply the request directly. With one, look for `Outfit accessories` if a copy loads before the glasses change. Remove the outer layer deliberately and toggle the glasses again to check that the layer stays off.
- [ ] Check an eligible sheer garment with `preserve_torso` from the side against a contrasting background. Check the original and a neighboring finish for unchanged coverage after switching back.
- [ ] Choose a one-piece and a compatible coat. Repeat in reverse order. Change just the inner top and then the inner bottom. The two outer pieces should remain selected unless the actual slots or exclusion groups conflict.
- [ ] With socks, trousers and a shirt equipped, change from sneakers to boots. Remove the boots and leave the selection on that row for a few seconds. Check that the sneakers stay off, that socks and clothing stay selected and that trouser cuffs can adjust. Switch racks and return to check for a delayed replacement.
- [ ] Equip stock clothing, save separately, close the game and move a pack outside the loader directory. Confirm a clean restart and intact unrelated purchases. Preserve rollback copies throughout.

If a test fails, preserve the original save. Report the failing stage and a short redacted log excerpt. Keep private libraries and game assets local.
