# ViceFramework

**Turn a garment you model from scratch into a new shop and wardrobe item for Lucia or Jason.**

[![Support me on Ko-fi](docs/assets/kofi.svg)](https://ko-fi.com/X6V02D3JRN)

Your mesh defines the garment's shape. Export it as a rigged, game-compatible model and describe it in `wardrobe.json`. ViceFramework registers the model under its own name, assigns a stable product ID and adds a separate shop listing, price and wardrobe entry. The stock clothing stays available. A pack can contain one original design, several different shapes or optional finishes that share a mesh.

**0.4.1 technical preview** · [Changelog](CHANGELOG.md) · [MPL 2.0](LICENSE) · Windows x64 · game build `1.0.2.1` · single-player

**New in 0.4.1** · Keep your [layered outfit](docs/layering.md) when you open Modmee’s character editor. Shoes you remove stay off when you preview a garment, and automatic fitting now recognizes Vodka Continued 1.1.3. You can use the wardrobe without a character editor or a custom pack.

### [Download ViceFramework 0.4.1](https://github.com/Greugreu/ViceFramework/releases/tag/v0.4.1)

- **[Creator Kit](https://github.com/Greugreu/ViceFramework/releases/download/v0.4.1/ViceFramework-0.4.1-CreatorKit-win64.zip)** — Check exported models and build an installable ZIP in Pack Studio. [Start with an original garment](docs/pack-format.md#your-first-original-garment).
- **[VISE adapter](https://github.com/Greugreu/ViceFramework/releases/download/v0.4.1/ViceFramework-0.4.1-VISE-win64.zip)** — Use with VISE 1.0.0 or 1.1.0. Also listed on [VISE Mods](https://vise.website/mod/viceframework-vise).
- **[Standalone adapter](https://github.com/Greugreu/ViceFramework/releases/download/v0.4.1/ViceFramework-0.4.1-Standalone-win64.zip)** — Use with VODKA when VISE is absent.

Install one adapter. Keep your v1 packs, item keys and preload file when updating. Each ZIP includes the matching source and changelog. [SHA-256 checksums](https://github.com/Greugreu/ViceFramework/releases/download/v0.4.1/SHA256SUMS.txt) · [Build from source](#build-the-zips)

We checked wardrobe layering and Modmee’s character preview on VISE 1.1.0. We also verified a [native provider](docs/pack-format.md#native-provider) garment in game on VISE 1.0.0, from shop preview through purchase and cold startup. Direct imports of original models have [fixture coverage](docs/testing.md). Test your own export on a copy of your save to check rigging, fit and persistence.

## Pick one adapter

| Your setup | Install under the VODKA root | What you can use |
| --- | --- | --- |
| VODKA without VISE | `mods/ViceFramework.dll` | Original ZDD models, material variants and resident kits |
| VODKA with VISE 1.0.0 or 1.1.0 | `plugins/ViceFramework.asi` | The same packs, plus active Modmee entries and kits from cooperating VISE plugins |

**Standalone needs neither a VISE installation nor Modmee.** It compiles selected MIT-licensed VISE services into the DLL. Both adapters share the same pack folder, product IDs and preload file. A process-wide guard blocks a second registration owner.

## Layer clothing in game

With either adapter installed, open the home or trunk wardrobe. Pick a bikini or bra and a compatible top in either order. To swap just the inner piece, choose a different one. To take a piece off, select its checked row again and choose **Remove**. You can try this with clothes you already own.

Check the log for `Live wardrobe active`. Known Lucia cuts get automatic fitting as their models load. Slotted items still have to be compatible, and some poses can clip. See [how layering works](docs/layering.md) and [what to do if another mod owns the wardrobe](docs/compatibility.md#live-wardrobe).

The [Creator Kit](docs/pack-format.md) works offline. You only need the game adapter when testing a garment in the game. You can also [build the ZIPs](#build-the-zips) with CMake and Python.

## Install a pack

1. Close the game. Back up your save and any existing `vise_item_preload.txt`.
2. Extract **one** adapter ZIP to the VODKA root, where the `mods` and `plugins` folders belong.
3. Extract the author's pack ZIP to the same root. Check that the manifest is exactly one folder below `packs`.
4. Start the game and check `mods/ViceFramework.log` for standalone or `vise.log` for VISE. Look for `[ViceFramework] listed` and the product ID. Visit the retailer advertised by the pack author.

```text
plugins/
└── ViceFramework/
    └── packs/
        └── atelier.tidal/
            ├── wardrobe.json
            └── models/
                ├── vf_atelier_tidal_wrap.zdd
                ├── vf_atelier_tidal_wrap+hi.zdd
                └── vf_atelier_tidal_wrap+lo.zdd
```

With the VISE adapter, a mod author can also supply packs inside an active package at `packages/<id>/ViceFramework/packs/<namespace>/wardrobe.json`. Install each namespace in one location only. An empty installation adds no items. The examples are authoring templates. See [compatibility, removal and troubleshooting](docs/compatibility.md).

**Already have a VISE clothing plugin?** A [native provider](docs/pack-format.md#native-provider) keeps its existing kit ID and renderer. VF handles the shop listing, labels, price, wardrobe placement and preload mapping. Install the trusted provider separately. Pack manifests cannot load plugin code.

## Add your own model

Open [`studio/index.html`](studio/index.html) from an extracted checkout or Creator Kit. Pack Studio checks exported models and builds installable garment ZIPs in your browser. The editor runs offline and needs no game installation, build tools or login.

- Choose **Original model** and a character, shop preset and stock template for the intended clothing layer. The template supplies fit rules and default surface data. Your exported mesh supplies the silhouette.
- Pick a unique model key for each new shape. Pack Studio lists the exact filenames to use. Supply the base, `+hi` and `+lo` levels for each model.
- For a second design, choose **Add item** and give it a different model key. To offer another finish of the same cut, choose **Variant** and use a compatible material kit.
- Set **Clothing layer** for each item or leave it on **Automatic**. Open **Outfit** to try [four independent pieces](examples/example.layers/wardrobe.json) in either order. The preview stays in Studio.
- For a sheer top or dress, check [torso coverage](docs/pack-format.md) before export. Keep the template setting on opaque garments.
- Select **Build ZIP**. Drop your exported ZDDs or choose the models folder. The [file checks](docs/pack-format.md#check-models-and-build-a-zip) show the expected internal ID for each shape. You can reselect just one corrected file.
- Choose **Download ZIP**. The ZIP includes the current `wardrobe.json` and each required level once. Players extract it at the VODKA root with one adapter installed.

**Export JSON** still saves a standalone manifest. For a pack already on disk, the Creator Kit also provides these commands.

```powershell
.\ViceFramework.exe inspect .\atelier.tidal
.\ViceFramework.exe pack .\atelier.tidal .\atelier.tidal.zip
```

![Pack Studio showing the Top layer on a wrap and four independently selected outfit pieces](docs/assets/studio.png)

Pack Studio edits item definitions and previews the label. Export and rig the mesh in your own tools. The direct model path accepts loose B1 ZDDs. A `.blend`, FBX or GLB file needs a separate export step. Modmee users can instead reference an existing, loaded Garment Studio entry.

**[Pack format and examples](docs/pack-format.md)** · **[JSON Schema](schema/wardrobe.v1.schema.json)** · **[Adapter behavior](docs/compatibility.md)** · **[Test plan](docs/testing.md)**

## Build the ZIPs

Use Visual Studio 2022 with the C++ x64 tools and Windows SDK, CMake 3.20 or newer, and Python 3.9 or newer. Install Node 18 or newer to run the Pack Studio tests. From a developer shell at the repository root, run

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DVF_STANDALONE=ON -DVF_PLUGIN=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python tools/package.py build/Release dist
```

Choose a new or empty destination for packaging. The script creates the Creator Kit and a ZIP for each compiled adapter, plus `SHA256SUMS.txt`. Each ZIP includes `LICENSE`, `NOTICES.md` and `ViceFramework-source.zip`. Find these files at the root of the Creator Kit or under `plugins/ViceFramework/` in either adapter. Extract the source archive outside the game directory to review or rebuild the framework. Nothing is installed automatically.

For a single adapter, leave the other option off in a fresh build directory. The VISE adapter uses headers included in the repository. The standalone build fetches a [pinned VISE source ZIP](https://codeload.github.com/letilav0/VISE/zip/2b9fe256656ad8b2752f85c5bf0b99f29e49bbb2) at configure time and checks its SHA-256 against [the dependency lock](vendor/versions.json). For an offline build, pass `-DVF_VISE_ARCHIVE=path/to/VISE.zip` with that exact archive. Neither adapter downloads code at runtime.

For the portable C++20 library and validator, build with both adapter options off. See [testing](docs/testing.md) for standalone-only, VISE-only and portable builds.

## Contributing

Use `develop` for integration and branch from it as `feature/<name>`. Prepare a release on `release/<version>` from `develop`. For a fix to a published build, start `hotfix/<version>` from `main`. Run the [test matrix](docs/testing.md) before merging a release or hotfix into `main`, tag the release `v<version>` and merge the fix back into `develop`. Use the tagged source to reproduce a published version.

## License

ViceFramework is licensed under the [Mozilla Public License 2.0](LICENSE) (MPL-2.0). If you distribute a modified build, provide recipients with the source of the MPL-covered files, including your changes, and tell them where to find it. See [Mozilla’s FAQ](https://www.mozilla.org/en-US/MPL/2.0/FAQ/) for examples.

**Clothing creators choose the terms for their own original packs.** Using Pack Studio or loading a pack with ViceFramework does not impose the MPL on independent models, textures or manifests.

VISE and yyjson retain their MIT licenses. See [license and dependency notices](NOTICES.md). ViceFramework is an independent project. No game files, commercial meshes, user saves or Modmee library entries are included.
