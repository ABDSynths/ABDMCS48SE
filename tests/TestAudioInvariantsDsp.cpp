// TestAudioInvariantsDsp.cpp - invariantes del hilo de audio.
//
// Parte de la familia TestAudioInvariants: los helpers comunes estan en
// TestAudioSupport.h y la sustitucion de operator new en TestAudioInvariants.cpp.

#include "TestAudioSupport.h"
using namespace testsupport;

TEST(InvariantesAudio, EstresAudio44100Y48000ConBuffers64A1024) {
    for (const std::uint32_t rate : {44'100u, 48'000u}) {
        MachineHost host({rate, 1024});
        std::string error;
        CHECK(host.loadPackage(bdmcs48::firmware::demo::demoPackage(), error));
        CHECK(error.empty());

        // Simula la variabilidad de buffers en un DAW (64 a 1024) durante 2 segundos de audio
        const std::uint32_t bufferSizes[] = {64, 128, 256, 512, 1024, 128, 64, 512, 1024, 256};
        std::vector<float> buffer(1024, 0.0f);
        float* outputs[1] = {buffer.data()};

        const std::uint32_t totalTargetSamples = rate * 2u;
        std::uint32_t totalRendered = 0;
        std::size_t bIdx = 0;
        double energySum = 0.0;

        while (totalRendered < totalTargetSamples) {
            const std::uint32_t currentSize = bufferSizes[bIdx % (sizeof(bufferSizes) / sizeof(bufferSizes[0]))];
            bIdx++;
            const std::uint32_t count = std::min(currentSize, totalTargetSamples - totalRendered);

            std::fill(buffer.begin(), buffer.end(), 0.0f);
            host.renderBlock(count, outputs, 1);
            host.service();

            for (std::uint32_t i = 0; i < count; ++i) {
                const float s = buffer[i];
                CHECK(std::isfinite(s));
                CHECK(s >= -1.0f && s <= 1.0f);
                energySum += std::abs(s);
            }
            totalRendered += count;
        }

        // Verifica que durante 2 segundos de reproduccion se haya emitido senal valida y no silencio
        CHECK_EQ(totalRendered, totalTargetSamples);
        CHECK(energySum > 0.01);
    }
}

TEST(InvariantesAudio, CircuitBendingEstresYReversibilidad) {
    bdmcs48::machines::GenericMcs48Machine machine(
        bdmcs48::machines::GenericMcs48Machine::Config{44'100, 6'000'000, 15, 128});
    std::vector<std::uint8_t> toyRom(1024, 0x00); // NOPs
    toyRom[0] = 0x04; toyRom[1] = 0x00;           // JMP 0x0000
    bdmcs48::core::ProgramMemory program;
    program.loadBank(0, 0, toyRom.data(), toyRom.size());
    machine.setProgram(program);

    std::vector<float> buffer(256, 0.0f);
    float* outputs[1] = {buffer.data()};

    // 1. Probar degradacion extrema de cuantizacion DAC (de 8 a 1 bit)
    for (int bits = 8; bits >= 1; --bits) {
        machine.setParameter(bdmcs48::machines::GenericMcs48Machine::kParameterDacQuantize,
                             static_cast<float>(bits - 1) / 7.0f);
        CHECK_EQ(machine.dacQuantize(), static_cast<std::uint8_t>(bits));
        machine.runBlock(256, outputs, 1);
        for (float s : buffer) {
            CHECK(std::isfinite(s));
            CHECK(s >= -1.0f && s <= 1.0f);
        }
    }

    // 2. Probar Freeze (congelacion de CPU)
    machine.setParameter(bdmcs48::machines::GenericMcs48Machine::kParameterFreeze, 1.0f);
    CHECK(machine.isFrozen());
    machine.runBlock(256, outputs, 1);
    const float frozenSample = buffer[0];
    for (float s : buffer) {
        CHECK_EQ(s, frozenSample);
    }

    // Descongelar
    machine.setParameter(bdmcs48::machines::GenericMcs48Machine::kParameterFreeze, 0.0f);
    CHECK(!machine.isFrozen());
    machine.runBlock(256, outputs, 1);

    // 3. Probar Clock Bend a extremos
    machine.setParameter(bdmcs48::machines::GenericMcs48Machine::kParameterEngineClock, 0.0f); // Min scale 0.0625
    machine.runBlock(256, outputs, 1);
    machine.setParameter(bdmcs48::machines::GenericMcs48Machine::kParameterEngineClock, 1.0f); // Max scale 8.0
    machine.runBlock(256, outputs, 1);

    // 4. Reset: debe restaurar el baseline neutro
    machine.reset();
    CHECK(!machine.isFrozen());
    CHECK_EQ(machine.dacQuantize(), std::uint8_t{8});
    CHECK_NEAR(machine.clockScale(), 1.0, 1e-4);
    CHECK_EQ(machine.dacValue(), std::uint8_t{0});
}

TEST(InvariantesAudio, SnapshotMedidoresYFormaDeOndaCoalescing) {
    MachineHost host({48'000, 128});
    std::string error;
    CHECK(host.loadPackage(bdmcs48::firmware::demo::demoPackage(), error));

    std::vector<float> buffer(128, 0.0f);
    float* outputs[1] = {buffer.data()};

    // Renderiza un bloque para generar senal activa
    host.renderBlock(128, outputs, 1);

    MachineSnapshot snap;
    CHECK(host.snapshot(snap));

    // Medidores calculados en tiempo real por el bloque
    CHECK(snap.peakLevel > 0.0f && snap.peakLevel <= 1.05f);
    CHECK(snap.rmsLevel > 0.0f && snap.rmsLevel <= snap.peakLevel);

    // Forma de onda reducida (8 muestras diezmadas)
    bool hasNonZeroWave = false;
    for (std::size_t i = 0; i < 8; ++i) {
        if (snap.waveform[i] != 0) {
            hasNonZeroWave = true;
        }
    }
    CHECK(hasNonZeroWave);

    // Reconstruccion coherente en status() de control
    const EngineStatus status = host.status();
    CHECK_NEAR(status.peakLevel, snap.peakLevel, 1e-5);
    CHECK_NEAR(status.rmsLevel, snap.rmsLevel, 1e-5);
    CHECK_EQ(std::memcmp(status.waveform, snap.waveform, sizeof(status.waveform)), 0);
}
