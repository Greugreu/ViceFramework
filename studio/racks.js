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

(() => {
  // A shared physical slot is exclusive. A shared group can depend on
  // the fitting state. These facts apply to the model template, not a shop.
  function fitRule(reason,outer,outerIds,inner,innerIds){
    return Object.freeze({reason,outer,outerIds:Object.freeze(outerIds.split(' ')),
      inner,innerIds:Object.freeze(innerIds.split(' '))});
  }
  globalThis.ViceFitRules=Object.freeze([
    fitRule('slot','top',
      '0FC8E536 32682A74 821F49E1 93DDED5E',
      'under_top','03473C39 0A3F0994 1BF9AD09 25BAC08B 37B06476 3A388C3B 52BAD828 54BF5F2C BDA42A9F F59AA08C F8EAE5FA'),
    fitRule('slot','bottom',
      '00897030 1D1AAA6B 1D80AA1E 288D9FCD 29C7452C 2BA464B3 2C1BC754 38F46105 57B09E81 64943848 6845B408 733D559A 9EB28155 AF27CFAB B0E525BA E81453D2 F2D0D4BF F2E9D4ED',
      'under_bottom','063F7DD9 15484226 2847A5FB 598E0887 5D61BA5B 5E278D09 75F8C15C 7D8094C9 A4189DCF BF81E2E5'),
    fitRule('group','top',
      '1DDBB195 45E381A0 4949086F 676C52CC 6CAC4F35 7A6DEAB8',
      'under_top','2B67C7B2 705F51A4 8DA08C26 9F022EE9'),
    fitRule('group','top',
      '7B0E2420',
      'under_top','02DAD88B 5A98B754 6D3B06AC'),
    fitRule('group','bottom',
      '1E38A1BE',
      'under_bottom','2847A5FB 598E0887 75F8C15C A4189DCF'),
  ]);

  // Keep the same role when a creator types a known template or anchor.
  const aliases = {
    '43420234':'outerwear','67350368':'accessory','76D331DC':'under_top','4DCEEFF5':'under_top',
    '77EEEC25':'under_bottom','E7FF110D':'top','CD85E7CC':'bottom','E0E0AB92':'top',
    'CBC49EB2':'top','3D676B95':'top','2A8B7F69':'under_top','7641DBFB':'under_top',
    'AE080664':'under_top','E244EEE5':'under_top','F4001253':'under_top','44DBE88B':'under_bottom',
    '569D8C0E':'under_bottom','79CDD26E':'under_bottom','8C207713':'under_bottom','AFA93E24':'under_bottom',
    '20603C91':'outerwear','590D2DCA':'outerwear','DB670846':'one_piece','EC90AA99':'one_piece'
  };
  for (const rule of globalThis.ViceFitRules) {
    for (const id of rule.outerIds) aliases[id] = rule.outer;
    for (const id of rule.innerIds) aliases[id] = rule.inner;
  }
  globalThis.ViceLayerAliases = Object.freeze(aliases);
})();
