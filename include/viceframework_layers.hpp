// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace vf {
// A logical layer controls composition. It never rewrites a model's physical slot.
enum class Layer : std::uint32_t {
    automatic,
    underTop,
    top,
    outerwear,
    underBottom,
    bottom,
    onePiece,
    accessory
};
inline constexpr std::array<std::string_view, 8> layerNames{
    "auto", "under_top", "top", "outerwear", "under_bottom", "bottom", "one_piece", "accessory"};
constexpr std::optional<Layer> parseLayer(std::string_view name) noexcept {
    for (std::size_t i = 0; i < layerNames.size(); ++i)
        if (layerNames[i] == name) return static_cast<Layer>(i);
    return std::nullopt;
}
constexpr std::string_view layerName(Layer role) noexcept {
    const auto i = static_cast<std::size_t>(role);
    return i < layerNames.size() ? layerNames[i] : std::string_view{};
}
// Both actors use the same physical slots for sports base layers and
// some outer garments. Only these specific products are inner layers.
constexpr Layer sportsLayer(std::uint32_t id) noexcept {
    switch (id) {
    case 0x03473c39u:
    case 0x0a3f0994u:
    case 0x1bf9ad09u:
    case 0x25bac08bu:
    case 0x2a8b7f69u:
    case 0x37b06476u:
    case 0x3a388c3bu:
    case 0x52bad828u:
    case 0x54bf5f2cu:
    case 0x7641dbfbu:
    case 0xae080664u:
    case 0xbda42a9fu:
    case 0xe244eee5u:
    case 0xf4001253u:
    case 0xf59aa08cu:
    case 0xf8eae5fau:
        return Layer::underTop;
    case 0x063f7dd9u:
    case 0x15484226u:
    case 0x2847a5fbu:
    case 0x44dbe88bu:
    case 0x569d8c0eu:
    case 0x598e0887u:
    case 0x5d61ba5bu:
    case 0x5e278d09u:
    case 0x75f8c15cu:
    case 0x79cdd26eu:
    case 0x7d8094c9u:
    case 0x8c207713u:
    case 0xa4189dcfu:
    case 0xafa93e24u:
    case 0xbf81e2e5u:
        return Layer::underBottom;
    default:
        return Layer::automatic;
    }
}
// Only sampled templates can be identified offline. Custom references
// are resolved against the live slot, never guessed from display labels.
constexpr Layer templateLayer(std::uint32_t id) noexcept {
    switch (id) {
    case 0x2f87aadau:
    case 0x76d331dcu:
    case 0x4dceeff5u:
    case 0x2b67c7b2u:
    case 0x705f51a4u:
    case 0x8da08c26u:
    case 0x9f022ee9u:
    case 0x02dad88bu:
    case 0x5a98b754u:
    case 0x6d3b06acu:
        return Layer::underTop;
    case 0x684cddebu:
    case 0x2ee664f4u:
    case 0x56d431cbu:
    case 0x3afb1023u:
    case 0xe7ff110du:
    case 0xe0e0ab92u:
    case 0xcbc49eb2u:
    case 0x3d676b95u:
    case 0x0fc8e536u:
    case 0x32682a74u:
    case 0x821f49e1u:
    case 0x93dded5eu:
    case 0x1ddbb195u:
    case 0x45e381a0u:
    case 0x4949086fu:
    case 0x676c52ccu:
    case 0x6cac4f35u:
    case 0x7a6deab8u:
    case 0x7b0e2420u:
        return Layer::top;
    case 0x20603c91u:
    case 0x43420234u:
    case 0x590d2dcau:
    case 0x26acdd66u:
    case 0x058c8f69u:
    case 0x2520b585u:
    case 0x14d3075au:
        return Layer::outerwear;
    case 0x8211522fu:
    case 0x6c1c0671u:
    case 0x77eeec25u:
        return Layer::underBottom;
    case 0xdf709aa2u:
    case 0xb348c562u:
    case 0x0b740801u:
    case 0x0100faefu:
    case 0x310a1c54u:
    case 0x3f303c49u:
    case 0x253e5c8au:
    case 0xaf0d4246u:
    case 0x51d612f9u:
    case 0x56cecf54u:
    case 0x7010264du:
    case 0xcd85e7ccu:
    case 0x00897030u:
    case 0x1d1aaa6bu:
    case 0x1d80aa1eu:
    case 0x288d9fcdu:
    case 0x29c7452cu:
    case 0x2ba464b3u:
    case 0x2c1bc754u:
    case 0x38f46105u:
    case 0x57b09e81u:
    case 0x64943848u:
    case 0x6845b408u:
    case 0x733d559au:
    case 0x9eb28155u:
    case 0xaf27cfabu:
    case 0xb0e525bau:
    case 0xe81453d2u:
    case 0xf2d0d4bfu:
    case 0xf2e9d4edu:
    case 0x1e38a1beu:
        return Layer::bottom;
    case 0xdb670846u:
    case 0xec90aa99u:
    case 0x0e99bf60u:
    case 0xe832a1b2u:
    case 0x07e3474au:
        return Layer::onePiece;
    case 0x67350368u:
    case 0x42a35536u:
    case 0x44c0c9b2u:
    case 0x7c5b810fu:
    case 0x5356c6b2u:
    case 0x258122d1u:
    case 0x2837b2dau:
    case 0x01732501u:
    case 0x161fe7d1u:
        return Layer::accessory;
    default:
        return sportsLayer(id);
    }
}
constexpr Layer physicalLayer(std::uint32_t slot, std::uint32_t id = 0) noexcept {
    switch (slot) {
    case 0xa997270cu:
        return Layer::underTop;
    case 0x768bc00au:
        return Layer::underBottom;
    case 0x34596ce1u:
        return sportsLayer(id) == Layer::underTop ? Layer::underTop : Layer::top;
    case 0x4e347dc1u:
        return sportsLayer(id) == Layer::underBottom ? Layer::underBottom : Layer::bottom;
    case 0x96b79275u:
    case 0x1b3e549cu:
    case 0x3f50f104u:
    case 0xb7174333u:
    case 0x690ffee0u:
    case 0x70d4be6au:
        return Layer::top;
    case 0xac641c9au:
    case 0xb82d0dbau:
        return Layer::outerwear;
    case 0x917311a8u:
    case 0xa0e3ab7fu:
    case 0x1d4c528au:
        return Layer::bottom;
    case 0xb26e035du:
        // An unfamiliar lingerie model need not cover both halves.
        return id == 0xdb670846u || id == 0xec90aa99u ? Layer::onePiece : Layer::automatic;
    case 0xac82ad6bu:
    case 0xe067789fu:
    case 0x1fa32872u:
        return Layer::onePiece;
    // Wearable extras stay on their own physical slots.
    case 0xd7c6baddu:
    case 0x777ec6efu:
    case 0x7b420f92u:
    case 0x7a4cdfc3u:
    case 0xd49a5421u:
    case 0xaa762282u:
    case 0x9925c067u:
    case 0x119f1244u:
    case 0x7505ef42u:
    case 0xbf718b3au:
    case 0x284f1925u:
    case 0x7939aa29u:
    case 0x1b2ae76cu:
    case 0xcc2298f7u:
    case 0xe42fa6f7u:
    case 0x7fe84e9eu:
    case 0x192e2c0bu:
    case 0xbcc9a791u:
    case 0x45a97776u:
    case 0xb2adc02du:
    case 0xeabe0032u:
    case 0xf8bb65beu:
    case 0xb8f8d0aeu:
        return Layer::accessory;
    default:
        return Layer::automatic;
    }
}
constexpr Layer inferLayer(std::uint32_t base, std::uint32_t anchor, std::uint32_t slot = 0) noexcept {
    const auto known = templateLayer(base);
    if (known != Layer::automatic) return known;
    const auto byAnchor = templateLayer(anchor);
    return byAnchor != Layer::automatic ? byAnchor : physicalLayer(slot, base);
}
constexpr bool compatibleLayer(Layer declared, std::uint32_t base, std::uint32_t anchor,
                               std::uint32_t slot = 0) noexcept {
    if (layerName(declared).empty()) return false;
    const auto cut = templateLayer(base), rack = templateLayer(anchor);
    if (cut != Layer::automatic && rack != Layer::automatic && cut != rack) return false;
    if (declared == Layer::automatic) return true;
    const auto matches = [declared](Layer sampled) {
        return sampled == Layer::automatic || declared == sampled;
    };
    return matches(cut) && matches(rack) && matches(physicalLayer(slot, base)) &&
           matches(physicalLayer(slot, anchor));
}
} // namespace vf
