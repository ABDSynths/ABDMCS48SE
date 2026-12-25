// Mcs48RomImport.h - Importacion de ROM real (.bin/.rom/.hex) y conversor a paquete.
//
// Sustituye al codigo JUCE borrado. Todo vive fuera del hilo de audio: lee
// ficheros, calcula hashes y escribe el paquete en el workspace. La maquina se
// instala despues con MachineHost::loadPackage, igual que cualquier firmware.
//
// El core implementa un mapa de programa fijo (12 bits, bancos de 2048, 2
// bancos). El manifiesto lo declara siempre asi, aunque la ROM de origen sea de
// 1024 bytes: los bytes que faltan quedan a cero.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bdmcs48::host
{
class MachineHost;
}

namespace bdmcs48::plugin
{

struct RomPackageSpec {
    std::string romPath;
    std::string packageId;
    std::string packageName;
    std::string packageVersion = "1.0.0";
    std::string author;
    std::string description;
    std::string license = "CC0-1.0";
    std::string provenance;
    std::string profile = "generic-mcs48";
    std::string cpuVariant = "8049";
    int clockHz = 6000000;
};

// --- codecs (Mcs48RomCodecs.cpp) -------------------------------------------

// Decodifica base64 (lo que envia la WebUI) o texto Intel HEX (si el nombre
// termina en .hex o el contenido empieza por ':'). Rellena 1024/2048/4096.
bool decodeRomPayload(std::string_view fileName, std::string_view payload,
                      std::vector<std::uint8_t>& out, std::string& error);

bool decodeBase64(std::string_view text, std::vector<std::uint8_t>& out);
bool decodeIntelHex(std::string_view text, std::vector<std::uint8_t>& out, std::string& error);

// Base del nombre de fichero: minusculas, [a-z0-9-], sin traversal.
std::string sanitizeFileName(std::string_view name);
std::string sanitizePackageId(std::string_view id);
std::string escapeJsonText(std::string_view text);

// --- paquete (Mcs48RomPackage.cpp) -----------------------------------------

// Lee la ROM del spec, escribe <workspace>/firmwares/user/<id>/ y valida el
// paquete con PackageLoader. Devuelve "" o el error; `packageDir` recibe la
// ruta creada.
std::string convertRomToPackage(const RomPackageSpec& spec, std::string& packageDir);

// Camino del arrastre y la importacion inteligente: guarda la ROM en
// <workspace>/roms, construye el paquete y lo carga en la maquina.
std::string importRawRom(std::string_view fileName, std::string_view payload,
                         bdmcs48::host::MachineHost& host);

// Listados para la WebUI (array JSON de rutas absolutas / nombres de paquete).
std::string listRomFilesJson();
std::string listFirmwareNamesJson();

} // namespace bdmcs48::plugin
