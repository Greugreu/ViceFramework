// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <string>
#include <cstdint>
namespace vf::native {
std::wstring preloadPath();
bool mayRestore(std::uint32_t sku, std::uint32_t base) noexcept;
} // namespace vf::native
