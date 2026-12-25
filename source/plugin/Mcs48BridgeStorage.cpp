#include "plugin/Mcs48BridgeStorage.h"

#include "instrument/FlatParamStore.h"

#include <choc/text/choc_JSON.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using bdmcs48::instrument::FlatParamStore;

namespace bdmcs48::plugin
{

std::string quoteJson(std::string_view raw)
{
    std::string q = "\"";
    q.reserve(raw.size() + 16);
    for (char c : raw)
    {
        if (c == '"' || c == '\\') q.push_back('\\');
        q.push_back(c);
    }
    q.push_back('"');
    return q;
}

fs::path workspaceDir()
{
    if (const char* env = std::getenv("ABDMCS48SE_WORKSPACE"))
        if (env[0] != '\0') return fs::path(env);

    const char* home = std::getenv("USERPROFILE");
    if (home == nullptr) home = std::getenv("HOME");
    const fs::path base = (home != nullptr) ? fs::path(home) : fs::current_path();
    return base / "Documents" / "ABDMCS48SE";
}

fs::path ensureDir(const fs::path& dir)
{
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

std::string listNames(const fs::path& dir, const char* extension)
{
    std::string out = "[";
    std::error_code ec;
    if (fs::is_directory(dir, ec))
    {
        std::vector<std::string> names;
        for (const auto& entry : fs::directory_iterator(dir, ec))
        {
            if (extension != nullptr)
            {
                if (entry.path().extension() != extension) continue;
                names.push_back(entry.path().stem().string());
            }
            else if (entry.is_directory(ec))
            {
                names.push_back(entry.path().filename().string());
            }
        }
        std::sort(names.begin(), names.end());
        for (std::size_t i = 0; i < names.size(); ++i)
        {
            if (i > 0) out += ',';
            out += quoteJson(names[i]);
        }
    }
    out += "]";
    return out;
}

std::string presetJson(const FlatParamStore& store)
{
    std::string json = "{\"protocol\":1,\"params\":{";
    for (std::size_t i = 0; i < FlatParamStore::kNumSlots; ++i)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.6g", static_cast<double>(store.getSlot(i)));
        if (i > 0) json += ',';
        json += "\"";
        json += FlatParamStore::spec(i).id;
        json += "\":";
        json += buf;
    }
    json += "}}";
    return json;
}

bool applyPresetJson(const choc::value::Value& root, FlatParamStore& store)
{
    if (!root.isObject()) return false;
    const choc::value::ValueView params = root.getView()["params"];
    const choc::value::ValueView obj = params.isObject() ? params : root.getView();
    if (!obj.isObject()) return false;
    for (std::size_t i = 0; i < FlatParamStore::kNumSlots; ++i)
    {
        const choc::value::ValueView value = obj[FlatParamStore::spec(i).id];
        if (value.isInt() || value.isFloat())
            store.setSlot(i, static_cast<float>(value.getWithDefault<double>(0.0)));
    }
    return true;
}

std::string sysexHex(const FlatParamStore& store)
{
    char buf[8];
    std::string hex = "f07d";
    for (std::size_t i = 0; i < FlatParamStore::kNumSlots; ++i)
    {
        const auto& spec = FlatParamStore::spec(i);
        const float span = (spec.max > spec.min) ? (spec.max - spec.min) : 1.0f;
        const float norm = std::clamp((store.getSlot(i) - spec.min) / span, 0.0f, 1.0f);
        std::snprintf(buf, sizeof(buf), "%02x", static_cast<int>(norm * 127.0f + 0.5f));
        hex += buf;
    }
    hex += "f7";
    return hex;
}

bool applySysexHex(std::string_view hexText, FlatParamStore& store)
{
    std::string clean;
    for (char c : hexText)
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) clean.push_back(c);

    const std::size_t expected = (FlatParamStore::kNumSlots + 3) * 2;
    if (clean.size() != expected) return false;
    if (clean.compare(0, 4, "f07d") != 0 && clean.compare(0, 4, "F07D") != 0) return false;

    for (std::size_t i = 0; i < FlatParamStore::kNumSlots; ++i)
    {
        const auto byte = static_cast<float>(std::stoi(clean.substr(4 + i * 2, 2), nullptr, 16));
        const auto& spec = FlatParamStore::spec(i);
        store.setSlot(i, spec.min + (byte / 127.0f) * (spec.max - spec.min));
    }
    return true;
}

} // namespace bdmcs48::plugin
