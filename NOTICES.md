# License and dependency notices

## ViceFramework

[Mozilla Public License 2.0](LICENSE) · SPDX identifier `MPL-2.0`

The MPL covers the original ViceFramework files, including the framework, adapters, Pack Studio, build scripts, tests, documentation, schema and example manifests. The following notice also applies to original files that cannot contain a comment.

> This Source Code Form is subject to the terms of the Mozilla Public
> License, v. 2.0. If a copy of the MPL was not distributed with this
> file, You can obtain one at https://mozilla.org/MPL/2.0/.

The packaged binaries include a copy of the corresponding project source in `ViceFramework-source.zip` beside this file. Extract it into an empty development folder and follow its `README.md` to build. The standalone build additionally uses the pinned MIT-licensed VISE sources described below.

Authors retain their rights in independently created clothing packs. Distributing an original garment through ViceFramework does not change its license. If you bundle a copy of the framework, the framework’s license applies to that copy.

## Third-party components

The bundled VISE and yyjson files retain the licenses listed below. The original notices and license texts accompany each package.

### VISE

Copyright (c) 2026 letilav0 · [MIT license](vendor/vise/LICENSE)

[VISE v1.0.0](https://github.com/letilav0/VISE/tree/2b9fe256656ad8b2752f85c5bf0b99f29e49bbb2) is pinned at `2b9fe256656ad8b2752f85c5bf0b99f29e49bbb2`.

- `vendor/vise/vise.h`, `vendor/vise/vise/game_ui.hpp` and `vendor/vise/title_tls_decode.hpp` supply the host, Game UI and build-check interfaces.
- The VISE adapter uses `vendor/vise/vise/mod_package.hpp` from [`core/include/vise/mod_package.hpp`](https://github.com/letilav0/VISE/blob/2b9fe256656ad8b2752f85c5bf0b99f29e49bbb2/core/include/vise/mod_package.hpp) to discover active packages. Both adapters read the shared pack folder.
- The standalone build extracts selected sources into its build directory under `native-deps`. It links the item, store, registry, callback, entry hook (`core/src/entry_hook.cpp`) and fault-guard services privately. `cmake/Standalone.cmake` in the source archive adjusts the mapping path and limits early restoration to installed products. The VISE plugin calls the installed host directly.

Two MIT-licensed adaptations retain their [VISE v0.9.10 source revision](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f) at `331c34c436040ece900668ce9da5e3d89cd6210f`.

- `vendor/vise/addon.hpp` adapts the add-only streaming helpers from `plugins/vise-vfs/src/stream_hook.cpp` and `stream_index.hpp`.
- `vendor/vise/native_text.hpp` adapts the standalone text table and lookup from `core/src/game_ui.cpp`.

### yyjson

[yyjson 0.13.0](https://github.com/ibireme/yyjson/tree/6447536015f3d600f3d65323b10976103b337ca7) · [MIT license](vendor/yyjson/LICENSE)

The source and header in `vendor/yyjson` supply the read-only JSON parser. The [dependency lock](vendor/versions.json) records the source revisions and exact file checksums.

## Interoperability

The Modmee reader is an independent implementation targeting the documented [Garment Studio](https://github.com/Modmee/modmee-character-editor/blob/v0.42.8/GARMENT-STUDIO.md) entry format. The project includes no Modmee code or user libraries. Catalog presets refer to identifiers in the supported build. See the [runtime hash reference](https://github.com/shyncf-source/gta6-runtime-hashes/tree/8ac2664ca929a279d8a14033e80985c1af9c1077/data).

VODKA is supplied separately. No loader, game executable, game archives, clothing assets, private library entries or saves are redistributed.
