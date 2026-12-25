#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace choc::value
{
class Value;
}

namespace bdmcs48::instrument
{
class FlatParamStore;
}

namespace bdmcs48::plugin
{

std::string quoteJson(std::string_view raw);
std::filesystem::path workspaceDir();
std::filesystem::path ensureDir(const std::filesystem::path& dir);

/** JSON array of preset stems (.json) or firmware directories when extension is null. */
std::string listNames(const std::filesystem::path& dir, const char* extension);

std::string presetJson(const bdmcs48::instrument::FlatParamStore& store);
bool applyPresetJson(const choc::value::Value& root, bdmcs48::instrument::FlatParamStore& store);

std::string sysexHex(const bdmcs48::instrument::FlatParamStore& store);
bool applySysexHex(std::string_view hexText, bdmcs48::instrument::FlatParamStore& store);

} // namespace bdmcs48::plugin
