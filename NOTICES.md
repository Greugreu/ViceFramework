# Third-party notices

Greugreu has not selected a license for the original ViceFramework code. The following licenses apply to the respective third-party components. The same notices and license texts accompany the packaged binaries.

## VISE

Copyright (c) 2026 letilav0 · [MIT license](vendor/vise/LICENSE)

[VISE v0.9.10](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f) is pinned at `331c34c436040ece900668ce9da5e3d89cd6210f`.

- `vendor/vise/vise.h`, `vendor/vise/vise/game_ui.hpp` and `vendor/vise/title_tls_decode.hpp` supply the host, Game UI and build-check interfaces.
- `vendor/vise/addon.hpp` adapts the add-only portions of the VFS streaming helpers. `vendor/vise/native_text.hpp` adapts the text table and lookup portions of `core/src/game_ui.cpp`. The standalone adapter uses the matching script-tick and text profile declarations.
- The standalone build extracts selected sources into its build directory under `native-deps`. It links the item, store, registry, callback and fault-guard services privately. [Standalone.cmake](https://github.com/Greugreu/ViceFramework/blob/main/cmake/Standalone.cmake) adjusts the mapping path and limits early restoration to the installed products. The VISE plugin calls the installed host directly.

## yyjson

[yyjson 0.13.0](https://github.com/ibireme/yyjson/tree/6447536015f3d600f3d65323b10976103b337ca7) · [MIT license](vendor/yyjson/LICENSE)

The source and header in `vendor/yyjson` supply the read-only JSON parser. The [dependency lock](vendor/versions.json) records the source revisions and exact file checksums.

## Interoperability

The Modmee reader is an independent implementation targeting the documented [Garment Studio](https://github.com/Modmee/modmee-character-editor/blob/v0.42.8/GARMENT-STUDIO.md) entry format. The project includes no Modmee code or user libraries. Catalog presets refer to identifiers in the supported build. See the [runtime hash reference](https://github.com/shyncf-source/gta6-runtime-hashes/tree/8ac2664ca929a279d8a14033e80985c1af9c1077/data).

VODKA is supplied separately. No loader, game executable, game archives, clothing assets, private library entries or saves are redistributed.
