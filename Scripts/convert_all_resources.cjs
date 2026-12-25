const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { execSync } = require('child_process');

const workspaceDir = path.resolve('workspace');
const romsDestDir = path.join(workspaceDir, 'roms');
const firmwaresUserDir = path.join(workspaceDir, 'firmwares', 'user');

fs.mkdirSync(romsDestDir, { recursive: true });
fs.mkdirSync(firmwaresUserDir, { recursive: true });

function sha256(buffer) {
  return crypto.createHash('sha256').update(buffer).digest('hex');
}
const { extractArchives } = require('./rom_extract.cjs');
const { buildRomCatalog } = require('./rom_catalog.cjs');

const tmpExtractDir = extractArchives(workspaceDir);
const romCatalog = buildRomCatalog(tmpExtractDir);

console.log('--- Converting ROMs to BDMCS48SE Packages ---');

let successCount = 0;

for (const entry of romCatalog) {
  if (!fs.existsSync(entry.sourceFile)) {
    console.warn(`[SKIP] Source file not found: ${entry.sourceFile}`);
    continue;
  }

  const romBuffer = fs.readFileSync(entry.sourceFile);
  const size = romBuffer.length;
  const hash = sha256(romBuffer);

  // 1. Copiar a workspace/roms/
  const destRomInWorkspace = path.join(romsDestDir, entry.targetRomName);
  fs.writeFileSync(destRomInWorkspace, romBuffer);

  // 2. Crear paquete en workspace/firmwares/user/<packageId>/
  const pkgDir = path.join(firmwaresUserDir, entry.packageId);
  const pkgRomsDir = path.join(pkgDir, 'roms');
  fs.mkdirSync(pkgRomsDir, { recursive: true });

  // Determinar parámetros de memoria de programa según la arquitectura fija del core MCS-48
  // (core::ProgramMemory: 12 bits = 4096 bytes, 2 bancos de 2048 bytes)
  const addressBits = 12;
  const bankSizeBytes = 2048;
  const bankCount = 2;

  let images = [];
  if (size <= 2048) {
    const pkgRomFile = path.join(pkgRomsDir, 'program.rom');
    fs.writeFileSync(pkgRomFile, romBuffer);
    images.push({
      id: 'program',
      file: 'roms/program.rom',
      region: 'program',
      bank: 0,
      offset: 0,
      size,
      sha256: hash
    });
  } else {
    // ROM de 4KB (por ejemplo 8039 o 8035 con 2 bancos de 2KB)
    const chunk0 = romBuffer.subarray(0, 2048);
    const chunk1 = romBuffer.subarray(2048, Math.min(size, 4096));

    const pkgRomFile0 = path.join(pkgRomsDir, 'program-bank0.rom');
    fs.writeFileSync(pkgRomFile0, chunk0);
    images.push({
      id: 'program-bank0',
      file: 'roms/program-bank0.rom',
      region: 'program',
      bank: 0,
      offset: 0,
      size: chunk0.length,
      sha256: sha256(chunk0)
    });

    const pkgRomFile1 = path.join(pkgRomsDir, 'program-bank1.rom');
    fs.writeFileSync(pkgRomFile1, chunk1);
    images.push({
      id: 'program-bank1',
      file: 'roms/program-bank1.rom',
      region: 'program',
      bank: 1,
      offset: 0,
      size: chunk1.length,
      sha256: sha256(chunk1)
    });
  }

  const manifest = {
    format: 'bdmcs48se-firmware',
    formatVersion: 1,
    id: entry.packageId,
    name: entry.packageName,
    version: '1.0.0',
    author: entry.author,
    description: entry.description,
    license: entry.license,
    provenance: entry.provenance,
    machine: {
      profile: 'generic-mcs48',
      cpu: {
        family: 'mcs48',
        variant: entry.cpuVariant,
        clockHz: entry.clockHz
      },
      programMemory: {
        addressBits,
        bankSizeBytes,
        bankCount
      }
    },
    images,
    inputs: [],
    outputs: [
      { id: 'audio', type: 'mono_stream' }
    ],
    parameters: [
      { id: 'engine_clock', type: 'float', minimum: 0.0625, maximum: 8.0, initial: 1.0, hostAutomatable: true }
    ]
  };

  const manifestPath = path.join(pkgDir, 'firmware.json');
  fs.writeFileSync(manifestPath, JSON.stringify(manifest, null, 2), 'utf8');

  console.log(`[OK] Converted: ${entry.packageName}`);
  console.log(`     Package ID: ${entry.packageId}`);
  console.log(`     Size: ${size} B | CPU: ${entry.cpuVariant} | Clock: ${entry.clockHz} Hz | SHA-256: ${hash.slice(0, 16)}...`);
  successCount++;
}

// Limpiar directorio temporal
try {
  fs.rmSync(tmpExtractDir, { recursive: true, force: true });
} catch {}

console.log(`\nSuccessfully converted ${successCount} ROMs into ${firmwaresUserDir}!`);
