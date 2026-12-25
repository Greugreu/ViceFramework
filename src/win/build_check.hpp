// SPDX-License-Identifier: MPL-2.0
#pragma once
// Build 1.0.2.1 fingerprints. Stop if any catalog operation has changed.
namespace vf::win {
struct Check {
    unsigned rva, extent;
    const char* sha;
};
inline constexpr Check checks[] = {
    {0x00004b40u, 32u, "786cf8ffef9a3763b3a04c570f0e7a2ed8b2006534ff61ce39d6e5e7ad134d13"}, // lock
    {0x03e4a090u, 96u, "bbbd192fedace540f4a5e1d08aaa7a4ed53f782d42eceeb8c91d65d7e4388afe"}, // add
    {0x00065fb0u, 64u, "193107e33209aa91a31d5ae69d5a30d9e5075432e265d54d34b20f0324783da3"}, // lookup
    {0x04d9c140u, 14u, "ab749e21e8e6a8c97cabbd375d818c9b3a76a03a4e2db9762c0fbc41c022d088"}, // gameAllocate
};
} // namespace vf::win
