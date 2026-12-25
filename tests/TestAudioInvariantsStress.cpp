// TestAudioInvariantsStress.cpp - invariantes del hilo de audio.
//
// Parte de la familia TestAudioInvariants: los helpers comunes estan en
// TestAudioSupport.h y la sustitucion de operator new en TestAudioInvariants.cpp.

#include "TestAudioSupport.h"
using namespace testsupport;

TEST(InvariantesAudio, ElSpamDeComandosNoRompeElAudio) {
    MachineHost host({44'100, 64});
    std::string error;
    CHECK(host.loadPackage(bdmcs48::firmware::demo::demoPackage(), error));

    constexpr std::uint32_t kBlocks = 200;
    std::vector<float> all;
    all.reserve(kBlocks * 64);

    for (std::uint32_t block = 0; block < kBlocks; ++block) {
        // Muchos mas comandos que capacidad: el exceso se descarta y se cuenta.
        for (std::uint32_t i = 0; i < CommandQueue::kCapacity + 64; ++i) {
            host.postCommand(i % 2u, static_cast<std::int32_t>(i % 32768u));
        }
        std::vector<float> buffer(64, 0.0f);
        float* outputs[1] = {buffer.data()};
        host.renderBlock(64, outputs, 1);
        host.service();
        all.insert(all.end(), buffer.begin(), buffer.end());
    }

    CHECK(allFinite(all));
    CHECK(host.droppedCommands() > 0);
    CHECK_EQ(host.framesRendered(), std::uint64_t{kBlocks * 64u});
    CHECK_EQ(host.status().faulted, std::uint8_t{0});
    CHECK_EQ(host.retiredPending(), std::size_t{0});
}

TEST(InvariantesAudio, LosCambiosDeRelojRepetidosMantienenLaSalida) {
    MachineHost host({44'100, 64});
    std::string error;
    CHECK(host.loadPackage(bdmcs48::firmware::demo::demoPackage(), error));

    constexpr std::uint32_t kBlocks = 200;
    std::vector<float> all;
    all.reserve(kBlocks * 64);
    for (std::uint32_t block = 0; block < kBlocks; ++block) {
        // Extremos del rango de engine_clock en cada bloque: 0.0625x y 8x.
        host.postCommand(0x1000u + bdmcs48::machines::GenericMcs48Machine::kParameterEngineClock,
                         (block % 2u) == 0 ? 0 : 32767);
        std::vector<float> buffer(64, 0.0f);
        float* outputs[1] = {buffer.data()};
        host.renderBlock(64, outputs, 1);
        host.service();
        all.insert(all.end(), buffer.begin(), buffer.end());
    }

    CHECK(allFinite(all));
    CHECK_EQ(host.framesRendered(), std::uint64_t{kBlocks * 64u});
    CHECK_EQ(host.status().faulted, std::uint8_t{0});
    CHECK(host.status().cpuCycles > 0);
}

TEST(InvariantesAudio, ResetDevuelveElEstadoInicialDeterminista) {
    const bdmcs48::firmware::LoadedPackage package = bdmcs48::firmware::demo::demoPackage();

    std::string error;
    auto reference = bdmcs48::machines::createMachine(package.manifest, package, error);
    CHECK(reference != nullptr);
    CHECK(error.empty());

    auto recycled = bdmcs48::machines::createMachine(package.manifest, package, error);
    CHECK(recycled != nullptr);

    std::vector<float> warmup(1024, 0.0f);
    float* warmupOut[1] = {warmup.data()};
    recycled->runBlock(1024, warmupOut, 1);
    CHECK(recycled->status().framesRendered == 1024);

    recycled->reset();

    std::vector<float> referenceSamples(512, 0.0f);
    std::vector<float> recycledSamples(512, 0.0f);
    float* referenceOut[1] = {referenceSamples.data()};
    float* recycledOut[1] = {recycledSamples.data()};
    reference->runBlock(512, referenceOut, 1);
    recycled->runBlock(512, recycledOut, 1);

    CHECK(recycledSamples == referenceSamples);
    CHECK_EQ(recycled->status().framesRendered,
             reference->status().framesRendered);
    CHECK_EQ(recycled->status().cpuCycles, reference->status().cpuCycles);
}

// --- Invariante de reservas ----------------------------------------------

TEST(InvariantesAudio, ElCallbackNoReservaMemoriaEnRegimenEstable) {
    MachineHost host({44'100, 64});
    std::string error;
    CHECK(host.loadPackage(bdmcs48::firmware::demo::demoPackage(), error));

    std::vector<float> buffer(64, 0.0f);
    float* outputs[1] = {buffer.data()};
    for (int warmup = 0; warmup < 8; ++warmup) {
        host.renderBlock(64, outputs, 1);
        host.service();
    }

    gAllocationCount.store(0, std::memory_order_relaxed);
    gCountAllocations.store(true, std::memory_order_seq_cst);
    for (int block = 0; block < 200; ++block) {
        host.renderBlock(64, outputs, 1);
    }
    gCountAllocations.store(false, std::memory_order_seq_cst);

    CHECK_EQ(gAllocationCount.load(), std::uint64_t{0});
}

TEST(InvariantesAudio, ElCaminoDeFalloAcotaSusReservas) {
    bdmcs48::firmware::LoadedPackage package = bdmcs48::firmware::demo::demoPackage();
    package.images.front().data[0] = 0x01;

    MachineHost host({44'100, 64});
    std::string error;
    CHECK(host.loadPackage(package, error));

    std::vector<float> buffer(64, 0.0f);
    float* outputs[1] = {buffer.data()};
    host.renderBlock(64, outputs, 1); // instala y falla
    CHECK_EQ(host.status().faulted, std::uint8_t{1});

    constexpr int kBlocks = 100;
    gAllocationCount.store(0, std::memory_order_relaxed);
    gCountAllocations.store(true, std::memory_order_seq_cst);
    for (int block = 0; block < kBlocks; ++block) {
        host.renderBlock(64, outputs, 1);
    }
    gCountAllocations.store(false, std::memory_order_seq_cst);

    // Con el mensaje de fallo como buffer de tamano fijo (char[48]) en
    // EngineStatus y MachineSnapshot, el camino de fallo no realiza ninguna
    // reserva dinamica de memoria: cero reservas en ambos caminos (nominal y fallo).
    const std::uint64_t allocations = gAllocationCount.load();
    std::printf("      (reservas con la maquina en fallo: %llu en %d bloques)\n",
                static_cast<unsigned long long>(allocations), kBlocks);
    CHECK_EQ(allocations, std::uint64_t{0});
}

