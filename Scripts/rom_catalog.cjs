// rom_catalog.cjs - Catalogo de ROMs que convierte convert_all_resources.cjs.
//
// Cada entrada describe un paquete: id, nombre, origen, CPU y reloj.

const path = require('path');

function buildRomCatalog(tmpExtractDir) {
  return [
  {
    packageId: 'korg-polysix-klm8049',
    packageName: 'Korg PolySix Key Assigner (KLM-366)',
    sourceFile: 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/Korg PolySix (1981)/Korg PolySix - (klm8049-klm8048)/Korg PolySix - klm8049.bin',
    targetRomName: 'korg-polysix-klm8049.bin',
    cpuVariant: '8049',
    clockHz: 6000000,
    author: 'Korg Inc. (1981)',
    description: 'Intel 8049 Voice & Key Assigner ROM for Korg PolySix (KLM-366)',
    license: 'Proprietary / Archival Preserved',
    provenance: 'DBWBP Synth ROM Archive'
  },
  {
    packageId: 'korg-polysix-klm8048',
    packageName: 'Korg PolySix Programmer (KLM-367)',
    sourceFile: 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/Korg PolySix (1981)/Korg PolySix - (klm8049-klm8048)/Korg PolySix - klm8048.bin',
    targetRomName: 'korg-polysix-klm8048.bin',
    cpuVariant: '8048',
    clockHz: 6000000,
    author: 'Korg Inc. (1981)',
    description: 'Intel 8048 Programmer & Memory Control ROM for Korg PolySix (KLM-367)',
    license: 'Proprietary / Archival Preserved',
    provenance: 'DBWBP Synth ROM Archive'
  },
  {
    packageId: 'roland-jupiter4-cpu',
    packageName: 'Roland Jupiter-4 Key Assigner & Arpeggiator',
    sourceFile: 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/Roland Jupiter 4 8048-012 firmware (main board CPU)/JP4_D8048C-012_5996.bin',
    targetRomName: 'roland-jupiter4-8048.bin',
    cpuVariant: '8048',
    clockHz: 6000000,
    author: 'Roland Corp. (1978)',
    description: 'NEC uPD8048C-012 Main Board Key Assigner and Arpeggiator firmware for Roland Jupiter-4',
    license: 'Proprietary / Archival Preserved',
    provenance: 'DBWBP Synth ROM Archive'
  },
  {
    packageId: 'roland-juno6-assigner',
    packageName: 'Roland Juno-6 Voice Assigner (uPD8049C-238)',
    sourceFile: path.join(tmpExtractDir, 'upd8049c-238.ic56'),
    targetRomName: 'roland-juno6-upd8049c-238.bin',
    cpuVariant: '8049',
    clockHz: 6000000,
    author: 'Roland Corp. (1982)',
    description: 'NEC uPD8049C-238 Key Assigner & Arpeggiator firmware for Roland Juno-6',
    license: 'Proprietary / Archival Preserved',
    provenance: 'ABDJuno6ROMRE'
  },
  {
    packageId: 'mario-bros-sound-board',
    packageName: 'Nintendo Mario Bros. Sound Board (tma1-c-6k)',
    sourceFile: 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/mario/tma1-c-6k_e.6k',
    targetRomName: 'mario-bros-tma1-c-6k.rom',
    cpuVariant: '8039',
    clockHz: 7372800,
    author: 'Nintendo Co., Ltd. (1983)',
    description: 'Intel 8039 audio processor ROM for Nintendo Mario Bros. Arcade Sound Board',
    license: 'Proprietary / Archival Preserved',
    provenance: 'MAME Mario Bros. Romset'
  },
  {
    packageId: 'mario-masao-sound-board',
    packageName: 'Masao Sound Board (masao-7)',
    sourceFile: 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/mario/masao/masao-7.rom',
    targetRomName: 'mario-masao-7.rom',
    cpuVariant: '8039',
    clockHz: 6000000,
    author: 'Masao Bootleg (1983)',
    description: 'Intel 8039 audio processor ROM for Masao (Mario Bros. bootleg)',
    license: 'Archival Bootleg',
    provenance: 'MAME Masao Romset'
  },
  {
    packageId: 'donkey-kong-sound-board',
    packageName: 'Nintendo Donkey Kong Sound CPU (c_5et_g)',
    sourceFile: 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/dkong/c_5et_g.bin',
    targetRomName: 'donkey-kong-c_5et_g.bin',
    cpuVariant: '8035',
    clockHz: 6000000,
    author: 'Nintendo Co., Ltd. (1981)',
    description: 'Intel 8035 audio processor ROM for Nintendo Donkey Kong Arcade',
    license: 'Proprietary / Archival Preserved',
    provenance: 'MAME Donkey Kong Romset'
  },
  {
    packageId: 'magnavox-odyssey2-bios',
    packageName: 'Magnavox Odyssey² Console BIOS',
    sourceFile: path.join(tmpExtractDir, 'Magnavox Odyssey2 BIOS (1978)(Philips)(EU-US).bin'),
    targetRomName: 'magnavox-odyssey2-bios.bin',
    cpuVariant: '8048',
    clockHz: 5370000,
    author: 'Magnavox / Philips (1978)',
    description: 'Intel 8048 internal BIOS ROM for Magnavox Odyssey² console',
    license: 'Proprietary / Archival Preserved',
    provenance: 'TOSEC Magnavox Odyssey 2'
  },
  {
    packageId: 'philips-videopac-c52-bios',
    packageName: 'Philips Videopac C52 BIOS (PAL)',
    sourceFile: path.join(tmpExtractDir, 'Philips C52 BIOS (19xx)(Philips)(FR).bin'),
    targetRomName: 'philips-videopac-c52-bios.bin',
    cpuVariant: '8048',
    clockHz: 5910000,
    author: 'Philips (1979)',
    description: 'Intel 8048 internal BIOS ROM for Philips Videopac C52 (PAL)',
    license: 'Proprietary / Archival Preserved',
    provenance: 'TOSEC Philips Videopac'
  }
  ];
}

module.exports = { buildRomCatalog };
