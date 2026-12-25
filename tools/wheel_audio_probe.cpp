// wheel_audio_probe.cpp - Sonda headless de las ruedas Pitch y Mod.
//
// Reproduce lo que hace la WebUI: llama al puente nativo con los mismos
// metodos y argumentos JSON ("setPitchBend" / "setModWheel" con un array de un
// numero), renderiza audio por el motor del plugin y mide la frecuencia real
// del WAV resultante por cruces ascendentes. Comprueba el desvio de +/-2
// semitonos del pitch bend y el vibrato de la rueda de modulacion.
//
// Se compila con -DABDMCS48SE_BUILD_WHEEL_PROBE=ON en el build de dry/.

#include <PluginWrapper/IPluginEngine.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

constexpr int kBlock = 128;
constexpr double kSampleRate = 48'000.0;

double estimateFrequencyHz(const std::vector<float>& samples, double sampleRate)
{
    if (samples.size() < 16)
        return 0.0;

    double mean = 0.0;
    for (const float sample : samples)
        mean += static_cast<double>(sample);
    mean /= static_cast<double>(samples.size());

    std::size_t first = 0;
    std::size_t last = 0;
    int crossings = 0;
    bool above = samples.front() > mean;
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const bool nowAbove = samples[i] > mean;
        if (nowAbove && !above)
        {
            if (crossings == 0)
                first = i;
            last = i;
            ++crossings;
        }
        above = nowAbove;
    }
    if (crossings < 2 || last <= first)
        return 0.0;
    return static_cast<double>(crossings - 1) * sampleRate /
           static_cast<double>(last - first);
}

double semitonesAbove(double frequency, double reference)
{
    if (frequency <= 0.0 || reference <= 0.0)
        return 0.0;
    return 12.0 * std::log2(frequency / reference);
}

struct Probe
{
    std::unique_ptr<abd::plugin::IPluginEngine> engine;
    std::vector<float> left = std::vector<float>(kBlock, 0.0f);
    std::vector<float> right = std::vector<float>(kBlock, 0.0f);
    std::vector<float> rendered;

    bool render(int blocks)
    {
        rendered.clear();
        for (int block = 0; block < blocks; ++block)
        {
            std::fill(left.begin(), left.end(), 0.0f);
            std::fill(right.begin(), right.end(), 0.0f);
            if (!engine->renderBlock(left.data(), right.data(), kBlock))
                return false;
            rendered.insert(rendered.end(), left.begin(), left.end());
        }
        return true;
    }

    double frequency(int blocks)
    {
        if (!render(blocks))
            return 0.0;
        return estimateFrequencyHz(rendered, kSampleRate);
    }
};

int fail(const char* message)
{
    std::printf("[FALLO] %s\n", message);
    return 1;
}

} // namespace

int main()
{
    Probe probe;
    probe.engine = abd::plugin::createPluginEngine();
    if (!probe.engine)
        return fail("no se pudo crear el motor del plugin");

    probe.engine->prepare(kSampleRate, kBlock);
    probe.engine->noteOn(69, 0.9f, 0.0f);

    const double center = probe.frequency(16);
    if (center <= 100.0)
        return fail("el audio central no tiene tono medible");
    std::printf("centro          %8.2f Hz\n", center);

    // Rueda de pitch al maximo: la WebUI envia el valor como array JSON.
    probe.engine->handleCustomBridgeCall("setPitchBend", "[1.0]");
    const double bent = probe.frequency(16);
    const double bentSemitones = semitonesAbove(bent, center);
    std::printf("pitch +1        %8.2f Hz  (%+.2f semitonos, ratio %.6f)\n",
                bent, bentSemitones, center > 0.0 ? bent / center : 0.0);
    if (std::abs(bentSemitones - 2.0) > 0.05)
        return fail("el pitch bend a +1 no da +2 semitonos");

    probe.engine->handleCustomBridgeCall("setPitchBend", "[-1.0]");
    const double dropped = probe.frequency(16);
    const double droppedSemitones = semitonesAbove(dropped, center);
    std::printf("pitch -1        %8.2f Hz  (%+.2f semitonos)\n", dropped, droppedSemitones);
    if (std::abs(droppedSemitones + 2.0) > 0.05)
        return fail("el pitch bend a -1 no da -2 semitonos");

    probe.engine->handleCustomBridgeCall("setPitchBend", "[0.0]");
    const double restored = probe.frequency(16);
    std::printf("pitch 0         %8.2f Hz  (%+.2f semitonos)\n",
                restored, semitonesAbove(restored, center));
    if (std::abs(semitonesAbove(restored, center)) > 0.05)
        return fail("al volver la rueda al centro la afinacion no se restaura");

    // Rueda de modulacion al maximo: el vibrato mueve la frecuencia.
    probe.engine->handleCustomBridgeCall("setModWheel", "[1.0]");
    double lowest = 1.0e9;
    double highest = 0.0;
    for (int window = 0; window < 12; ++window)
    {
        const double frequency = probe.frequency(4);
        if (frequency <= 0.0)
            continue;
        lowest = std::min(lowest, frequency);
        highest = std::max(highest, frequency);
    }
    std::printf("mod +1 (rango)  %8.2f..%.2f Hz  (%.2f semitonos pico a pico)\n",
                lowest, highest, semitonesAbove(highest, lowest));
    if (!(lowest < highest) || semitonesAbove(highest, lowest) < 0.4)
        return fail("la rueda de modulacion no produce vibrato audible");

    probe.engine->handleCustomBridgeCall("setModWheel", "[0.0]");
    const double steadyA = probe.frequency(4);
    const double steadyB = probe.frequency(4);
    std::printf("mod 0           %8.2f / %.2f Hz\n", steadyA, steadyB);
    if (std::abs(steadyA - steadyB) > steadyA * 0.02)
        return fail("sin rueda de modulacion la afinacion no queda estable");

    std::printf("[OK] las ruedas del puente cambian la frecuencia del audio renderizado\n");
    return 0;
}
