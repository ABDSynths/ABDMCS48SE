// Mcs48RomListing.cpp - Listados del workspace para el gestor de Firmware.
//
// Dos listas, las mismas que consume la WebUI:
//   * roms/      : rutas absolutas .bin/.rom/.hex, para el selector del conversor.
//   * firmwares/ : paquetes cargables. Los convertidos viven en user/<id>, asi
//                  que se listan con ese prefijo y loadFirmware los resuelve.

#include "plugin/Mcs48RomImport.h"

#include "plugin/Mcs48BridgeStorage.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace bdmcs48::plugin
{

std::string listRomFilesJson()
{
    std::string files = "[";
    std::vector<std::string> paths;
    std::error_code code;
    const fs::path dir = workspaceDir() / "roms";
    if (fs::is_directory(dir, code))
    {
        for (const auto& entry : fs::directory_iterator(dir, code))
        {
            if (!entry.is_regular_file(code)) continue;
            const std::string extension = entry.path().extension().string();
            if (extension == ".bin" || extension == ".rom" || extension == ".hex")
                paths.push_back(entry.path().string());
        }
    }
    std::sort(paths.begin(), paths.end());
    for (std::size_t i = 0; i < paths.size(); ++i)
    {
        if (i > 0) files += ',';
        files += "\"" + escapeJsonText(paths[i]) + "\"";
    }
    files += "]";
    return "{\"files\":" + files + "}";
}

std::string listFirmwareNamesJson()
{
    std::vector<std::string> names;
    std::error_code code;
    const fs::path root = workspaceDir() / "firmwares";
    if (fs::is_directory(root, code))
    {
        for (const auto& entry : fs::directory_iterator(root, code))
        {
            if (!entry.is_directory(code)) continue;
            if (entry.path().filename() == "user")
            {
                std::error_code inner;
                for (const auto& package : fs::directory_iterator(entry.path(), inner))
                {
                    if (package.is_directory(inner) && fs::exists(package.path() / "firmware.json", inner))
                        names.push_back("user/" + package.path().filename().string());
                }
                continue;
            }
            if (fs::exists(entry.path() / "firmware.json", code))
                names.push_back(entry.path().filename().string());
        }
    }
    std::sort(names.begin(), names.end());
    std::string list = "[";
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        if (i > 0) list += ',';
        list += "\"" + escapeJsonText(names[i]) + "\"";
    }
    list += "]";
    return list;
}

} // namespace bdmcs48::plugin
