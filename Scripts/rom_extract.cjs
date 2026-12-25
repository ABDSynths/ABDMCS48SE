// rom_extract.cjs - Extraccion de los ZIP de origen al directorio temporal.
//
// La lista de zips es fija: son las fuentes archivadas que la CLI empaqueta.

const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');

function extractZip(zipPath, destination) {
  if (!fs.existsSync(zipPath)) {
    return;
  }
  try {
    execSync(` + "`tar -xf "${zipPath}" -C "${destination}"`" + `);
  } catch (error) {
    console.warn(` + "`Could not extract ${path.basename(zipPath)} with tar: ${error.message}`" + `);
  }
}

function extractArchives(workspaceDir) {
  const tmpExtractDir = path.join(workspaceDir, '.tmp_extract');
  fs.mkdirSync(tmpExtractDir, { recursive: true });

fs.mkdirSync(tmpExtractDir, { recursive: true });

// Extraer Juno-6 de juno6.zip
const junoZip = 'D:/desarrollos/ABDSynths/ABDJuno6ROMRE/juno6.zip';
const junoRomOut = path.join(tmpExtractDir, 'upd8049c-238.ic56');
if (fs.existsSync(junoZip)) {
  try {
    execSync(`tar -xf "${junoZip}" -C "${tmpExtractDir}"`);
  } catch (e) {
    console.warn('Could not extract juno6.zip with tar:', e.message);
  }
}

// Extraer Odyssey 2 BIOS
const o2Zip = 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/Magnavox_Odyssey_2_TOSEC_2012_04_23/Magnavox Odyssey 2 [TOSEC]/Magnavox Odyssey2 - Firmware (TOSEC-v2011-02-22_CM)/Magnavox Odyssey2 BIOS (1978)(Philips)(EU-US).zip';
if (fs.existsSync(o2Zip)) {
  try {
    execSync(`tar -xf "${o2Zip}" -C "${tmpExtractDir}"`);
  } catch (e) {
    console.warn('Could not extract o2Zip with tar:', e.message);
  }
}

// Extraer Videopac C52 BIOS
const c52Zip = 'D:/desarrollos/ABDSynths/_RESOURCES/ABDMCS48se/Magnavox_Odyssey_2_TOSEC_2012_04_23/Magnavox Odyssey 2 [TOSEC]/Magnavox Odyssey2 - Firmware (TOSEC-v2011-02-22_CM)/Philips C52 BIOS (19xx)(Philips)(FR).zip';
if (fs.existsSync(c52Zip)) {
  try {
    execSync(`tar -xf "${c52Zip}" -C "${tmpExtractDir}"`);
  } catch (e) {
    console.warn('Could not extract c52Zip with tar:', e.message);
  }
}


  return tmpExtractDir;
}

module.exports = { extractArchives };
