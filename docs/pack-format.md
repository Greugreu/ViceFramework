# Making a ViceFramework pack

Open [Pack Studio](../studio/index.html) from a local copy of the complete `studio` folder in a modern browser. Use **Open JSON** to edit a manifest, **Export JSON** to save `wardrobe.json` separately, or **Build ZIP** to check your exported models and package them with the current manifest. The editor previews the product label. Use [Layering and Outfit](layering.md) to set where each piece belongs and try combinations. The game renders the model.

## Your first original garment

Start with a mesh you made from scratch. The [Flight Jacket example](../examples/example.original/wardrobe.json) adds one product for Jason under Nola → Jackets. It works with either adapter and needs no Modmee library or material donor. The example contains a manifest. Supply your own rigged models before packing it.

1. Copy `examples/example.original` to a work folder and open its `wardrobe.json` in Pack Studio. Set your own namespace, author and item key before distributing a pack. The walkthrough below keeps the example names so you can check your export.
2. Select **Original model** and choose a template for the same actor and clothing layer. The template defines the fitting states, catalog behavior and default surface data. Model the silhouette yourself, rig it to the correct skeleton and check that its UVs and shaders work with the selected surface. The finish field labels the item. It does not paint the mesh.
3. Use the model key `flight`. Export three [loose B1 ZDDs](#original-model) with the internal base name `vf_example_original_flight`. Use `all` only if this cut fits every state. Otherwise export a separate set for each required fit.

```text
example.original/
├── wardrobe.json
└── models/
    ├── vf_example_original_flight.zdd
    ├── vf_example_original_flight+hi.zdd
    └── vf_example_original_flight+lo.zdd
```

4. Choose **Build ZIP** and select those three files. The expected internal model ID for all three is `3AFBBB5A`. After the checks pass, choose **Download ZIP**. You can do this entirely in the browser.
5. Extract `example.original.zip` to a temporary folder. Confirm that it contains the four files above under `plugins/ViceFramework/packs/example.original/`. The product ID is `35F24BF1`. Follow the [live checklist](testing.md#live-acceptance-checklist) with a real export before sharing a garment.

For another shape, choose **Add item** with a new item key and model key. The two shapes can use the same template. For an extra finish of one shape, reuse its model key as shown below.

## Check models and build a ZIP

**Build ZIP** and **Check model files** open the same panel. Each model group lists the export name, internal ID, fitting states and exact filenames. The ID comes from the full base name without the extension or level suffix. Source files such as `.blend`, FBX and GLB need a separate game exporter.

![Pack Studio showing the three expected Flight Jacket files and the common internal model ID](assets/build.png)

- Drop individual files on the panel or choose them in batches. Where supported, **Choose folder** accepts a models folder or the pack folder containing it. Studio checks files at the selected level and in its immediate `models/` directory. It ignores deeper folders, unrelated files and any copy of `wardrobe.json` on disk.
- Studio matches ASCII filenames case-insensitively and writes the canonical lowercase names. Selecting one name twice in a batch blocks that level. Choose a single correct file to resolve it. Reselecting a file replaces only its previous selection.
- In a pack with multiple shapes, select **Show remaining** to hide files that passed. Expand a shared model's summary to see which fits and finishes use it.
- Model choices stay in memory while the tab is open. Editing a price or adding a finish keeps matching files. **Clear files** releases the selection, and opening another manifest resets it. There are no uploads or automatic saves.
- Studio checks [the export contract](#original-model) and rereads the models while building the archive. If a file changed, reselect it. A download includes only the current manifest and declared ZDDs. Shared fits and finishes use one copy of each required level.
- Packs that only reference resident kits, compatible materials, Modmee entries or native providers produce a manifest-only ZIP. The panel lists the dependencies. Players install the matching provider or Modmee library separately.

| What the panel reports | What to check |
| --- | --- |
| Missing | Match the model key and all three filenames. Each new shape needs the base, `+hi` and `+lo` levels. |
| RSC8, B1 or section error | Export the complete loose, uncompressed B1 model again. |
| Missing or repeated internal ID | Re-export with the displayed base name in each level. Changing just the filename leaves the embedded ID unchanged. |
| Over 256 MiB | Reduce the exported model sizes or split the collection into smaller packs. Each file must also fit within 64 MiB. |

These are structural checks. Verify the skeleton, materials, movement, store, purchases and saves in game. The browser has no access to the final install path, installed packs or local library index. To check a folder on disk, use the included CLI.

### Command-line alternative

To package the same files from the folder containing `example.original`, run the following commands with the Creator Kit.

```powershell
.\ViceFramework.exe inspect .\example.original
.\ViceFramework.exe pack .\example.original .\flight-jacket.zip
```

Both writers use the same archive layout. Studio serializes the edited manifest as indented UTF-8 JSON. The CLI keeps the bytes in the manifest on disk. Identical inputs, including the JSON formatting, produce identical archives.

## One model, two finishes

Decide on a permanent namespace and item keys before sharing the pack. In this example, both products reference `wrap`, so they use the same three files. The second item has its own price, material donor and product ID.

```json
{
  "version": 1,
  "namespace": "atelier.tidal",
  "author": "Tidal Studio",
  "items": [
    {
      "id": "wrap",
      "actor": "lucia",
      "name": "Tidal Wrap",
      "finish": "Deep indigo",
      "template": "DF709AA2",
      "price": 539,
      "shop": {"supplier": "9156F9F0", "rack": "97B486C5", "anchor": "DF709AA2"},
      "source": {"type": "model", "fits": {"all": "wrap"}}
    },
    {
      "id": "wrap_pleated",
      "actor": "lucia",
      "name": "Tidal Wrap",
      "finish": "Pleated finish",
      "template": "DF709AA2",
      "price": 615,
      "shop": {"supplier": "9156F9F0", "rack": "97B486C5", "anchor": "DF709AA2"},
      "source": {"type": "model", "fits": {"all": "wrap"}, "material": "51D612F9"}
    }
  ]
}
```

The identifiers above illustrate a skirt template and a Nola shop preset. The donor still needs a compatible export and an in-game visual check. The finish label alone never recolors the model.

1. Save the JSON in `atelier.tidal/wardrobe.json`.
2. Export `vf_atelier_tidal_wrap.zdd`, `vf_atelier_tidal_wrap+hi.zdd` and `vf_atelier_tidal_wrap+lo.zdd` under `atelier.tidal/models/`. The filename prefix comes from the namespace. Use lower case.
3. Run the following in a terminal next to the Creator Kit executable.

```powershell
.\ViceFramework.exe id atelier.tidal wrap
.\ViceFramework.exe id atelier.tidal wrap_pleated
.\ViceFramework.exe inspect .\atelier.tidal
.\ViceFramework.exe pack .\atelier.tidal .\atelier.tidal.zip
```

The IDs are `F0BBEACE` and `48F90167`. With no models supplied, `inspect` reports missing files and `pack` refuses to create the ZIP. A successful export contains the manifest and each declared model level once. It omits drafts, unrelated files and linked libraries. The exporter refuses to overwrite an existing ZIP.

To check collisions across a collection, put each namespace directory directly under a single folder and run `ViceFramework.exe check .\packs`. The CLI returns zero when it accepts at least one product and detects no errors. An offline check cannot verify a live kit, store or save.

## What the fields mean

| Field | Rule |
| --- | --- |
| `version` | Integer `1`. Use the [v1 schema](../schema/wardrobe.v1.schema.json) in an editor. The CLI also checks duplicate keys, byte lengths and dependencies. |
| `namespace` | Exactly `creator.collection`, equal to the folder name. Each part is a lowercase token. |
| `author` | Credit line, 1–80 UTF-8 bytes. |
| `items[].id` | Permanent lowercase token, unique in the pack. Each finish gets a distinct key. |
| `actor` | `lucia` or `jason`. Use templates and donors made for that actor and clothing layer. |
| `name` and `finish` | Distinct visible labels, 1–64 UTF-8 bytes each. No padding or control characters. |
| `template` | Stock wearable item ID. Determines the purchase template, physical slot and fitting behavior. |
| `layer` | Optional [clothing layer](layering.md). Omit for automatic placement. Explicit values require 0.3.0 or later. |
| `coverage` | Optional [torso coverage](#torso-coverage). Omit for template visibility. An explicit value requires 0.4.0 or later. |
| `price` | Whole dollars from 1 to 10,000,000. |
| `shop.supplier` | Inclusion rule for the retailer that can sell the new item. |
| `shop.rack` | Retail category containing the stock anchor. |
| `shop.anchor` | Stock item with exactly one position on that rack and one in the matching home wardrobe. Its clothing layer must match the template. |
| `source` | Pick one of the five source types below. Unknown keys are rejected. |

A token begins with `a–z` and can contain lowercase letters, digits and underscores, up to 24 characters. Avoid Windows device names. Catalog IDs use eight hex digits without `0x`. Zero and `FFFFFFFF` are reserved. Use UTF-8 and keep the JSON at or below 65,536 bytes.

For `model`, `restyle`, `kit` and `modmee`, the product ID is the lowercase Jenkins one-at-a-time hash of `vf.creator.collection.item`. Changing a label or price leaves it stable. Changing the namespace or item key creates a new purchase identity. The `provider` source uses its approved existing kit ID. Run `inspect` to see the actual product ID for any source. The `id` command always computes the ordinary hash.

Keep the actor and template unchanged for released IDs. Never reuse a product ID for another garment. VF checks for collisions across the shared folder and active VISE packages. A duplicate namespace blocks both packs. See [conflict handling](compatibility.md#vise-startup-and-updates).

Pack Studio includes 33 [starting presets](../studio/racks.js). Selecting a preset sets the stock template and all three shop IDs. Edit the template afterward if another cut shares that actor and layer. Runtime checks are authoritative. A retailer mod can change the catalog.

## Torso coverage

Some opaque templates hide part of the torso beneath the fabric. If the background shows through a sheer top, choose **Layering → Torso coverage → Preserve torso**. Both adapters support this option for compatible `model` and `restyle` items on the Top, Outerwear and One-piece layers. The mesh and material still need to support transparency. Check for clipping in motion.

For example, to try a sheer version of the [Cove Wrap Top](../examples/example.layers/wardrobe.json), add `"coverage": "preserve_torso"` alongside `"layer": "top"` on the `cove` item. Leave the other products alone. Keep the same item key when correcting an existing product. Give a separately purchasable finish a new key.

- **Use template** is the default. Pack Studio omits the field on export so existing manifests stay compatible. An explicit `"coverage": "template"` means the same thing. Resident kits, Modmee entries and provider items keep their original coverage.
- **Preserve torso** creates private copies of the template’s root and style for this product and clears only the torso mask in each supported fitting state. Other masks, including dress and skirt coverage, stay intact. The original items and player unlocks stay unchanged.
- The adapter checks the actual slot, record layout, masks, private IDs and independent copies before listing the product. If a check fails it withholds that item. Check the log and try a compatible template or **Use template**. Studio and `inspect` can validate a manifest offline, but only the game can verify those records.

## Source choices

### Original model

[Single garment](../examples/example.original/wardrobe.json) · [Multiple fits and finishes](../examples/example.tailor/wardrobe.json) · both adapters

Use `{"type":"model","fits":{"all":"wrap"}}` only when a single model works in every state of the template. When the game requires different fits, provide every state exactly once. For example, a template with three states could use

```json
{
  "type": "model",
  "fits": {
    "44E21C90": "wrap",
    "3015F998": "wrap_mid",
    "37B8586C": "wrap_alt"
  }
}
```

Each distinct model key needs all three levels. A state ID denotes a garment fit, while `+hi` and `+lo` control model detail. Repeated keys within a pack share the same registered model. The adapter rejects incomplete or extra states. `44E21C90` is the normal fitting state. Verify the other IDs against your template.

**Export contract**

- Supply an authored, rigged, loose, uncompressed B1 RSC8 garment for this game. The header profile is `0x1FB1`. The system and graphics sizes use low nibbles `B` and `1` and must span the file after the 16-byte header.
- All three levels must contain the same base stem ID once in their system section. For example, use the lower-case hash of `vf_atelier_tidal_wrap` without an extension or level suffix. Renaming an existing file cannot update its internal name.
- Use the correct skeleton, weights, fitting states, shaders and UV layout. The direct path retains the template's surface data and normals by default. An optional `material` key chooses a compatible same-layer kit for the surface, palette and tint. The model still needs matching shader behavior.
- Keep each file at or below 64 MiB, all models in a pack at or below 256 MiB and each complete model path at or below 250 UTF-8 bytes. A pack accepts up to 32 model keys and each item up to 32 fit states.

The validator checks file structure, lengths and names. It cannot certify rigging, embedded resources, visual quality or safety. No conversion, skinning, texture baking, shader authoring or cloth simulation is performed here. Use trusted game-ready exports.

### Material variant

[Material example](../examples/example.finishes/wardrobe.json) · both adapters

`{"type":"restyle","kit":"51D612F9"}` uses the stock template's shape, normals, parent, fit rules and attachments with a compatible donor's surface and color. The donor must have a resolved preset, a palette and compatible fitting states. An original model with a material donor also keeps the template’s fitting rules. A different material cannot move an opaque mesh to a transparent rendering pass. For sheer fabric, export the required transparency behavior in the new model and check both faces, seams and overlapping layers in game.

### Resident kit

[Kit example](../examples/example.resident/wardrobe.json) · both adapters

`{"type":"kit","kit":"EBD00001"}` links to an existing compatible garment already supplied by the game or another provider. The example ID is illustrative. The provider must load and keep its kit available. The framework assigns a separate product ID and verifies the copied garment. It never bundles the provider's assets.

### Native provider

**VISE adapter with a cooperating ASI** · Available since 0.2.0

Use this source when a plugin already creates the finished garment and needs to keep its purchase ID. The plugin owns the live kit, rendering and any early outfit lookup. VF handles the labels, price, shop, wardrobe and preload mapping. Only one plugin should list the item for sale.

In Pack Studio, select **Native provider · existing product**. Enter the lowercase module name without `.asi` and the provider’s kit ID. For `atelier.asi`, an illustrative `source` is

```json
{"type":"provider","module":"atelier","kit":"EBD00002"}
```

In this example, `EBD00002` is the product ID. For namespace `atelier.cove` and item `reef`, the provider’s exact key is `atelier.cove.reef`. Studio and the CLI can check these fields offline. Only the running adapter can verify the provider’s consent.

**For plugin authors**

1. Use `include/viceframework_provider.h` from the repository or the bundled `ViceFramework-source.zip`. Export a `vf_provider_table_v1` **data symbol** named `vf_garments_v1` with C linkage. VF reads a snapshot from an already loaded ASI. It never loads an executable named by a pack or calls a provider function.
2. Set `magic` to `VF_PROVIDER_MAGIC`, `size` to the size of the table and `state` to `VF_PROVIDER_WAITING`. On the script thread, supply up to 64 rows. Match the full key, product, actor, template, supplier, rack and anchor exactly. The live kit must have the template’s clothing layer and a valid normal fit.
3. Use zero flags by default. Set `VF_PROVIDER_EARLY_KIT` only if your provider can resolve its kit during initial outfit loading. VF binds the current item to its own kit once per registration and verifies the persistent `KIT` and template mappings, even for an item the player has never bought. The flag cannot make a late kit load earlier.
4. For a finish of an existing cut, `VF_PROVIDER_KEEP_TITLE` keeps the template’s localized title key and gives just the finish a new label. The manifest name still identifies the garment in creator tools and logs. Combine the two flags with `|` when both apply. Leave this flag off for an original garment with its own title.
5. Set `count` and publish `VF_PROVIDER_READY` last. Keep the table and kits stable. Set `VF_PROVIDER_STOPPED` before withdrawing the service. Missing, ambiguous or mismatched providers block the affected listing. A provider ZIP built in Studio contains the manifest, with the ASI installed separately.

### Modmee library

[Library example](../examples/example.imports/wardrobe.json) · VISE adapter with Modmee

1. Import and save the garment in [Modmee Garment Studio](https://github.com/Modmee/modmee-character-editor/blob/v0.43.0/GARMENT-STUDIO.md).
2. Keep Modmee's independent `game_wardrobe` grant disabled for this integration. The adapter checks `plugins/modmee.ini` without changing it.
3. Run `ViceFramework.exe modmee .\plugins`. Choose the saved entry ID, matching actor and exact `plain` or `picture` appearance.
4. Use a source such as `{"type":"modmee","entry":"harbor-cafef00d","appearance":"picture"}`. Run `ViceFramework.exe inspect .\example.imports .\plugins` to check the local library. Without the last argument the CLI reports the dependency as unchecked.
5. The selected kit must be resident in Modmee during registration. A saved entry on disk alone is insufficient. A missing picture variant never falls back to plain.

The [0.42.8](https://github.com/Modmee/modmee-character-editor/blob/v0.42.8/source/src/garment_studio/gs_library.hpp) and [0.43.0](https://github.com/Modmee/modmee-character-editor/blob/v0.43.0/source/src/garment_studio/gs_library.hpp) library definitions match. VF checks the entry, actor, kit identity, model declarations, file metadata and digest format. Modmee remains responsible for validating the complete imported content. Library files stay with their owner. A pack that references a Modmee entry requires that exact entry on the player's machine.

## Sharing your work

You choose the license for your original clothing assets and manifest. The [framework license](../LICENSE) covers ViceFramework files. A ZIP built by the pack exporter contains only your manifest and the declared models. It omits separate files such as a custom license, so include your terms on the distribution page or alongside the pack ZIP. If you also redistribute ViceFramework, keep the license, dependency notices and source archive that come with its download.

## Limits and next checks

Use up to 24 items per pack, 64 active products and 64 pack directories. VF checks separate limits of 64 item mappings and 64 `KIT` rows in the shared preload file. Folders beginning with `_` or `.` are ignored. Use ordinary local directories and files. Links and Windows reparse points are refused.

See [runtime compatibility](compatibility.md) and [the live acceptance checklist](testing.md) before publishing a pack.
