#include "plugin/Mcs48BridgeCommands.h"

#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"
#include "plugin/Mcs48BridgeStorage.h"
#include "plugin/Mcs48RomImport.h"
#include "plugin/Mcs48UiStateJson.h"

#include <choc/text/choc_JSON.h>

#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using bdmcs48::instrument::FlatParamStore;
using bdmcs48::instrument::MatrixRow;
using bdmcs48::instrument::MatrixTarget;
using bdmcs48::instrument::SynthEngineCore;

namespace bdmcs48::plugin
{

namespace
{

// choc::json lanza ParseError al encontrar texto invalido. El puente nunca
// debe propagar una excepcion a la WebView, asi que todo parseo pasa por aqui.
bool parseArrayArgs(std::string_view argsJson, choc::value::Value& out)
{
    try
    {
        out = choc::json::parse(argsJson);
    }
    catch (...)
    {
        return false;
    }
    return out.isArray();
}

bool parseObjectText(std::string_view text, choc::value::Value& out)
{
    try
    {
        out = choc::json::parse(text);
    }
    catch (...)
    {
        return false;
    }
    return out.isObject();
}

bool firstStringArg(std::string_view argsJson, std::string& out)
{
    choc::value::Value root;
    if (!parseArrayArgs(argsJson, root) || root.size() == 0) return false;
    const choc::value::ValueView first = root[0u];
    if (!first.isString()) return false;
    out = std::string(first.getString());
    return true;
}

bool firstNumberArg(std::string_view argsJson, float& out)
{
    choc::value::Value root;
    if (!parseArrayArgs(argsJson, root) || root.size() == 0) return false;
    const choc::value::ValueView first = root[0u];
    if (!first.isInt() && !first.isFloat()) return false;
    out = static_cast<float>(first.getWithDefault<double>(0.0));
    return true;
}

void applyRowJson(const choc::value::Value& row, SynthEngineCore& engine, int index)
{
    if (!row.isObject()) return;
    auto rows = engine.matrix().rows();
    if (index < 0 || index >= static_cast<int>(rows.size())) return;

    MatrixRow& target = rows[static_cast<std::size_t>(index)];
    target.enabled = row["enabled"].getWithDefault<bool>(target.enabled);
    target.note = row["note"].getWithDefault<int>(target.note);
    target.value = static_cast<float>(row["value"].getWithDefault<double>(static_cast<double>(target.value)));
    target.currentValue = static_cast<float>(row["currentValue"].getWithDefault<double>(static_cast<double>(target.currentValue)));
    target.probability = static_cast<float>(row["probability"].getWithDefault<double>(static_cast<double>(target.probability)));
    target.delayMs = static_cast<float>(row["delayMs"].getWithDefault<double>(static_cast<double>(target.delayMs)));

    const std::string name = row["target"].getWithDefault<std::string>("engine_clock");
    if (name == "latch_write") target.target = MatrixTarget::LatchWrite;
    else if (name == "dac_quantize") target.target = MatrixTarget::DacQuantize;
    else if (name == "freeze") target.target = MatrixTarget::Freeze;
    else target.target = MatrixTarget::EngineClock;

    engine.matrix().publishRows(rows);
}

} // namespace

std::string handleBridgeCall(std::string_view method,
                             std::string_view argsJson,
                             SynthEngineCore& engine,
                             FlatParamStore& store,
                             double sampleRate,
                             int maxBlockSize)
{
    const fs::path workspace = ensureDir(workspaceDir());
    const fs::path presets = ensureDir(workspace / "presets");
    const fs::path firmwares = ensureDir(workspace / "firmwares");

    if (method == "getState") return quoteJson(buildUiStateJson(engine, store));
    if (method == "listPresets") return quoteJson("{\"protocol\":1,\"presets\":" + listNames(presets, ".json") + "}");
    if (method == "listFirmwares")
        return quoteJson("{\"protocol\":1,\"firmwares\":" + listFirmwareNamesJson() + "}");
    if (method == "getWorkspaceFolder" || method == "browseWorkspaceFolder")
        return quoteJson("{\"path\":" + quoteJson(workspace.string()) + "}");
    if (method == "listRomFiles") return quoteJson(listRomFilesJson());
    // No hay dialogo nativo en el build CLAP: la pagina elige el fichero con un
    // input de tipo file y lo envia con loadRawRomData.
    if (method == "pickRomFile") return quoteJson("cancelado");

    if (method == "resetMachine")
    {
        engine.prepare(sampleRate, maxBlockSize, true);
        engine.matrix().reset();
        return quoteJson("");
    }

    if (method == "allNotesOff")
    {
        engine.voice().allNotesOff();
        return quoteJson("");
    }

    // Ruedas del teclado de la WebUI: pitch bend normalizado (-1..+1) y
    // profundidad de vibrato (0..1). Antes se ignoraban en silencio.
    if (method == "setPitchBend" || method == "setModWheel")
    {
        float value = 0.0f;
        if (firstNumberArg(argsJson, value))
        {
            if (method == "setPitchBend") engine.setPitchBend(value);
            else engine.setModWheel(value);
        }
        return quoteJson("");
    }

    if (method == "exportSysExDump") return quoteJson(sysexHex(store));

    if (method == "importSysExDump")
    {
        std::string hex;
        firstStringArg(argsJson, hex);
        if (!applySysexHex(hex, store)) return quoteJson("Invalid SysEx patch payload.");
        return quoteJson("");
    }

    if (method == "setRow" || method == "setMatrixRow")
    {
        choc::value::Value args;
        if (!parseArrayArgs(argsJson, args) || args.size() < 2)
            return quoteJson("Invalid matrix row payload.");
        choc::value::Value row;
        if (!parseObjectText(args[1u].getWithDefault<std::string>(""), row)) return quoteJson("Invalid matrix row JSON.");
        applyRowJson(row, engine, args[0u].getWithDefault<int>(0));
        return quoteJson("");
    }

    if (method == "savePreset")
    {
        std::string name;
        firstStringArg(argsJson, name);
        if (name.empty()) name = "Init";
        std::ofstream out(presets / (name + ".json"), std::ios::binary | std::ios::trunc);
        if (!out) return quoteJson("Could not write the preset file.");
        out << presetJson(store);
        return quoteJson("");
    }

    if (method == "loadPreset")
    {
        std::string name;
        firstStringArg(argsJson, name);
        if (name.empty()) name = "Init";
        std::ifstream in(presets / (name + ".json"), std::ios::binary);
        if (!in) return quoteJson("Preset not found.");
        std::stringstream buffer;
        buffer << in.rdbuf();
        choc::value::Value preset;
        if (!parseObjectText(buffer.str(), preset)) return quoteJson("Invalid preset file.");
        if (!applyPresetJson(preset, store)) return quoteJson("Invalid preset payload.");
        return quoteJson("");
    }

    if (method == "loadFirmware")
    {
        std::string name;
        firstStringArg(argsJson, name);
        if (name.empty()) return quoteJson("No firmware selected.");
        auto* host = engine.activeHost();
        if (host == nullptr) return quoteJson("No machine host available.");
        std::string error;
        if (!host->loadPackage((firmwares / name).string(), error)) return quoteJson(error);
        return quoteJson("");
    }

    if (method == "loadRawRomData")
    {
        choc::value::Value args;
        if (!parseArrayArgs(argsJson, args) || args.size() < 2)
            return quoteJson("Faltan el nombre y los datos de la ROM.");
        auto* host = engine.activeHost();
        if (host == nullptr) return quoteJson("No hay maquina activa para cargar la ROM.");
        return quoteJson(importRawRom(args[0u].getWithDefault<std::string>(""),
                                       args[1u].getWithDefault<std::string>(""), *host));
    }

    if (method == "convertRomToPackage")
    {
        choc::value::Value args;
        if (!parseArrayArgs(argsJson, args) || args.size() == 0)
            return quoteJson("Faltan los parametros del paquete.");
        choc::value::Value spec;
        if (!parseObjectText(args[0u].getWithDefault<std::string>(""), spec))
            return quoteJson("Parametros del paquete invalidos.");

        RomPackageSpec rom;
        rom.romPath = spec["romPath"].getWithDefault<std::string>("");
        rom.packageId = spec["packageId"].getWithDefault<std::string>("");
        rom.packageName = spec["packageName"].getWithDefault<std::string>("");
        rom.packageVersion = spec["packageVersion"].getWithDefault<std::string>("1.0.0");
        rom.author = spec["author"].getWithDefault<std::string>("");
        rom.description = spec["description"].getWithDefault<std::string>("");
        rom.license = spec["license"].getWithDefault<std::string>("CC0-1.0");
        rom.provenance = spec["provenance"].getWithDefault<std::string>("");
        rom.cpuVariant = spec["cpuVariant"].getWithDefault<std::string>("8049");
        rom.clockHz = spec["clockHz"].getWithDefault<int>(6000000);
        if (rom.romPath.empty()) return quoteJson("Falta la ruta de la ROM.");

        std::string packageDir;
        return quoteJson(convertRomToPackage(rom, packageDir));
    }

    return "{}";
}

} // namespace bdmcs48::plugin
