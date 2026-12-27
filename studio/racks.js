// SPDX-License-Identifier: MPL-2.0
// Actor, store, menu, supplier, rack, stock clothing ID and expected layer.
// Sampled catalog references only. The runtime verifies placement before a sale.
globalThis.ViceRacks = [
  ["lucia", "Nola", "Skirts", "9156F9F0", "97B486C5", "DF709AA2", "bottom"],
  ["lucia", "De’Luge Swimwear", "Sarongs", "0059FB7F", "58AA00A7", "B348C562", "bottom"],
  ["jason", "Bargain World", "Vintage T-Shirts", "9ACEB354", "4B9C0141", "684CDDEB", "top"],
  ["jason", "De’Luge Swimwear", "Eyewear", "C4970F3E", "BC41C7C2", "42A35536", "accessory"],
  ["jason", "De’Luge Swimwear", "Sandals", "C4970F3E", "47A883E1", "44C0C9B2", "accessory"],
  ["jason", "De’Luge Swimwear", "Shorts", "C4970F3E", "061DBC16", "0B740801", "bottom"],
  ["jason", "Dr Froogal", "Vintage Leather Jackets", "383E56DB", "85F1E418", "058C8F69", "outerwear"],
  ["jason", "Drip Drops", "Sweatpants", "39DBF813", "EC1C81D5", "0100FAEF", "bottom"],
  ["jason", "Nifty Threads", "Jeans", "EB285406", "53F76CF7", "310A1C54", "bottom"],
  ["jason", "Nola", "Jackets", "CF8E24BD", "57719501", "2520B585", "outerwear"],
  ["jason", "Nola", "Pants", "CF8E24BD", "4131C710", "3F303C49", "bottom"],
  ["jason", "Suburban", "Hats", "96160525", "48C6D7C5", "7C5B810F", "accessory"],
  ["jason", "This / That", "Boots", "D91A3A15", "958979C0", "5356C6B2", "accessory"],
  ["jason", "This / That", "Shirt Jackets", "D91A3A15", "82CA147D", "14D3075A", "outerwear"],
  ["lucia", "Aline’s Thrift", "Headscarves", "FA3B44D3", "5409EC47", "258122D1", "accessory"],
  ["lucia", "Callus", "Heels", "653123FD", "5FA20F64", "2837B2DA", "accessory"],
  ["lucia", "De’Luge Swimwear", "Bikini Tops", "0059FB7F", "880328CF", "2F87AADA", "under_top"],
  ["lucia", "De’Luge Swimwear", "Crop Tops", "0059FB7F", "6B1C6491", "2EE664F4", "top"],
  ["lucia", "De’Luge Swimwear", "Swimsuits", "0059FB7F", "382EA121", "0E99BF60", "one_piece"],
  ["lucia", "Dr Froogal", "Vintage Cutoffs", "CB5D513A", "66547044", "253E5C8A", "bottom"],
  ["lucia", "Eris", "Basketball Shorts", "7B6E1091", "B7333D34", "AF0D4246", "bottom"],
  ["lucia", "Flip Flop House", "Slip-On Sandals", "09908DEC", "C05A7488", "01732501", "accessory"],
  ["lucia", "MID", "Skirts", "64C9E6B1", "97B486C5", "51D612F9", "bottom"],
  ["lucia", "MID", "Tank Tops", "64C9E6B1", "19ED5F51", "56D431CB", "top"],
  ["lucia", "Nola", "Dresses", "9156F9F0", "135436DA", "E832A1B2", "one_piece"],
  ["lucia", "Nola", "Pants", "9156F9F0", "4131C710", "56CECF54", "bottom"],
  ["lucia", "Suburban", "Crop Tops", "B93EBC57", "6B1C6491", "3AFB1023", "top"],
  ["lucia", "WHS", "Boots", "218C1CB4", "958979C0", "161FE7D1", "accessory"],
  ["lucia", "De’Luge Swimwear", "Bikini Bottoms", "0059FB7F", "E12DA19C", "6C1C0671", "under_bottom"],
  ["lucia", "De’Luge Swimwear", "Open Denim Cutoffs", "0059FB7F", "061DBC16", "7010264D", "bottom"],
  ["lucia", "De’Luge Swimwear", "Maxi Dresses", "0059FB7F", "135436DA", "07E3474A", "one_piece"],
  ["lucia", "MID", "Cropped Denim Jackets", "64C9E6B1", "F60C2713", "26ACDD66", "outerwear"],
  ["jason", "De’Luge Swimwear", "Swim Briefs", "C4970F3E", "4CCBCD70", "8211522F", "under_bottom"],
];

// Known cuts which are not offered as shop presets. Keep the same
// classification when a creator types a template or anchor by hand.
globalThis.ViceLayerAliases = Object.freeze({
  '76D331DC':'under_top','4DCEEFF5':'under_top','77EEEC25':'under_bottom',
  'E7FF110D':'top','CD85E7CC':'bottom','E0E0AB92':'top','CBC49EB2':'top',
  '3D676B95':'top','0FC8E536':'top'
});
