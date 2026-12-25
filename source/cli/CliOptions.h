// CliOptions.h - Opciones y subcomandos de la CLI headless.
//
// main.cpp solo despacha; los subcomandos se reparten en dos unidades para que
// cada fichero quede corto.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bdmcs48::cli {

constexpr std::uint32_t kDefaultSampleRate = 44'100;
constexpr std::uint32_t kDefaultBlockSize = 64;

struct Options {
    std::string package;
    std::string output;
    std::string webview;
    std::uint32_t frames = 4'410;
    std::uint32_t seconds = 2;
    std::uint32_t sampleRate = kDefaultSampleRate;
    std::uint16_t port = 8'080;
    bool help = false;
};


void printUsage();
bool parseOptions(const std::vector<std::string>& args, Options& options, std::string& error);

int commandDemo(const std::vector<std::string>& args);
int commandEnhanced(const std::vector<std::string>& args);
int commandWavetable(const std::vector<std::string>& args);
int commandMono(const std::vector<std::string>& args);
int commandMario(const std::vector<std::string>& args);
int commandInspect(const std::vector<std::string>& args);
int commandDiagnose(const std::vector<std::string>& args);
int commandRender(const std::vector<std::string>& args);
int commandServe(const std::vector<std::string>& args);

} // namespace bdmcs48::cli
