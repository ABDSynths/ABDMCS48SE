// TestAudioInvariants.cpp - invariantes del hilo de audio.
//
// Parte de la familia TestAudioInvariants: los helpers comunes estan en
// TestAudioSupport.h y la sustitucion de operator new en TestAudioInvariants.cpp.

#include "TestAudioSupport.h"
using namespace testsupport;

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__) || defined(BDMCS48_NO_GLOBAL_NEW_OVERRIDE)
#define BDMCS48_SANITIZER_ACTIVE 1
#elif defined(__has_feature)
  #if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
    #define BDMCS48_SANITIZER_ACTIVE 1
  #endif
#endif

#if !defined(BDMCS48_SANITIZER_ACTIVE)
void* operator new(std::size_t size) {
    if (gCountAllocations.load(std::memory_order_relaxed)) {
        gAllocationCount.fetch_add(1, std::memory_order_relaxed);
    }
    void* pointer = std::malloc(size == 0 ? 1 : size);
    if (pointer == nullptr) {
        throw std::bad_alloc();
    }
    return pointer;
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* pointer) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer) noexcept {
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer, std::size_t) noexcept {
    std::free(pointer);
}
#endif

// --- Colas y colectores ---------------------------------------------------

TEST(InvariantesAudio, LogBusDesbordaSinBloquearYCuenta) {
    LogBus bus;
    for (std::size_t i = 0; i < LogBus::kCapacity; ++i) {
        LogRecord record;
        record.id = static_cast<std::uint32_t>(i);
        CHECK(bus.push(record));
    }
    CHECK_EQ(bus.dropped(), std::uint64_t{0});

    LogRecord extra;
    extra.id = 9999;
    CHECK(!bus.push(extra));
    CHECK_EQ(bus.dropped(), std::uint64_t{1});
    CHECK_EQ(bus.pending(), LogBus::kCapacity);

    // FIFO: lo primero que entra es lo primero que sale.
    LogRecord out;
    CHECK(bus.pop(out));
    CHECK_EQ(out.id, std::uint32_t{0});
    CHECK_EQ(bus.pending(), LogBus::kCapacity - 1);

    // Al liberar un hueco, el productor vuelve a entrar.
    CHECK(bus.push(extra));
    CHECK_EQ(bus.dropped(), std::uint64_t{1});
}

TEST(InvariantesAudio, LaInstantaneaCoalesceYDevuelveLaUltima) {
    SnapshotChannel channel;
    for (std::uint64_t i = 1; i <= 100; ++i) {
        MachineSnapshot snapshot;
        snapshot.frameCounter = i;
        snapshot.cpuCycles = i * 10;
        snapshot.programCounter = static_cast<std::uint32_t>(i);
        std::snprintf(snapshot.message, sizeof(snapshot.message), "n%llu", static_cast<unsigned long long>(i));
        channel.publish(snapshot);
    }
    CHECK_EQ(channel.publishedCount(), std::uint64_t{100});

    // No hay cola: la UI ve el ultimo estado, no los 100 intermedios.
    MachineSnapshot out;
    CHECK(channel.read(out));
    CHECK_EQ(out.frameCounter, std::uint64_t{100});
    CHECK_EQ(out.cpuCycles, std::uint64_t{1000});
    CHECK_EQ(out.programCounter, std::uint32_t{100});
    CHECK_EQ(std::string_view(out.message), std::string_view("n100"));
}

TEST(InvariantesAudio, LaColaDeComandosDesbordaYSeRecupera) {
    CommandQueue queue;
    bdmcs48::core::Command command;
    for (std::size_t i = 0; i < CommandQueue::kCapacity + 10; ++i) {
        command.id = static_cast<std::uint32_t>(i);
        (void)queue.push(command);
    }
    CHECK_EQ(queue.dropped(), std::uint64_t{10});

    // El consumidor drena todo lo aceptado y la cola vuelve a admitir.
    bdmcs48::core::Command out;
    std::size_t popped = 0;
    while (queue.pop(out)) {
        ++popped;
    }
    CHECK_EQ(popped, CommandQueue::kCapacity);
    CHECK_EQ(queue.pending(), std::size_t{0});
    CHECK(queue.push(command));
}

// --- Salida definida ------------------------------------------------------

TEST(InvariantesAudio, SinMaquinaLaSalidaEsSilencioYNoBasura) {
    MachineHost host({44'100, 64});
    // Se ensucia el buffer: el host debe escribir silencio, no dejarlo como
    // llegue (el buffer de un DAW puede traer restos del ciclo anterior).
    std::vector<float> buffer(64, 0.5f);
    float* outputs[1] = {buffer.data()};
    host.renderBlock(64, outputs, 1);
    host.service();

    for (float sample : buffer) {
        CHECK_EQ(sample, 0.0f);
    }
    CHECK_EQ(host.framesRendered(), std::uint64_t{0});
}

TEST(InvariantesAudio, UnPaqueteInexistenteConservaLaMaquinaAnterior) {
    MachineHost host({44'100, 64});
    std::string error;
    CHECK(host.loadPackage(bdmcs48::firmware::demo::demoPackage(), error));
    CHECK(error.empty());

    const std::vector<float> before = render(host, 512, 64);
    CHECK(allFinite(before));

    std::string missingError;
    CHECK(!host.loadPackage((fs::temp_directory_path() / "bdmcs48se-no-existe").string(),
                            missingError));
    CHECK(!missingError.empty());

    const std::vector<float> after = render(host, 512, 64);
    CHECK(allFinite(after));
    // La maquina anterior sigue sonando: no se ha quedado en silencio por el
    // intento fallido.
    bool silent = true;
    for (float sample : after) {
        if (sample != 0.0f) {
            silent = false;
            break;
        }
    }
    CHECK(!silent);
    CHECK_EQ(host.status().faulted, std::uint8_t{0});
}

TEST(InvariantesAudio, UnaRomCorruptaSeRechazaYNoTocaElAudio) {
    TempPackage package;
    std::string error;
    CHECK(package.write(error));
    CHECK(error.empty());

    MachineHost host({44'100, 64});
    CHECK(host.loadPackage(package.root.string(), error));
    CHECK(error.empty());
    const std::vector<float> before = render(host, 256, 64);

    const std::string imageId = bdmcs48::firmware::demo::demoImages().front().id;
    CHECK(corruptImage(package.root, imageId, error));

    std::string corruptError;
    CHECK(!host.loadPackage(package.root.string(), corruptError));
    CHECK(!corruptError.empty());
    // El mensaje tiene que identificar el problema, no ser un "false" mudo.
    CHECK(corruptError.find("sha256") != std::string::npos ||
          corruptError.find("SHA-256") != std::string::npos);

    const std::vector<float> after = render(host, 256, 64);
    CHECK_EQ(before.size(), after.size());
    CHECK(allFinite(after));
}

TEST(InvariantesAudio, UnPerfilDesconocidoSeRechaza) {
    bdmcs48::firmware::LoadedPackage package = bdmcs48::firmware::demo::demoPackage();
    package.manifest.machine.profile = "perfil-que-no-existe";

    MachineHost host({44'100, 64});
    std::string error;
    CHECK(!host.loadPackage(package, error));
    CHECK(error.find("desconocido") != std::string::npos);
    CHECK(error.find("perfil-que-no-existe") != std::string::npos);

    // Sin maquina valida la salida sigue siendo silencio definido.
    std::vector<float> buffer(64, 0.25f);
    float* outputs[1] = {buffer.data()};
    host.renderBlock(64, outputs, 1);
    CHECK_EQ(buffer.front(), 0.0f);
}

TEST(InvariantesAudio, UnFirmwareConOpcodeIlegalDaSalidaConstanteYFinito) {
    bdmcs48::firmware::LoadedPackage package = bdmcs48::firmware::demo::demoPackage();
    CHECK(!package.images.empty());
    CHECK(package.images.front().region == std::string("program"));
    // 0x01 es un hueco de la ISA NMOS: la CPU se detiene con IllegalOpcode.
    package.images.front().data[0] = 0x01;

    MachineHost host({44'100, 64});
    std::string error;
    CHECK(host.loadPackage(package, error));
    CHECK(error.empty());

    const std::vector<float> samples = render(host, 256, 64);
    CHECK(allFinite(samples));
    CHECK(allEqual(samples));

    const bdmcs48::core::EngineStatus status = host.status();
    CHECK_EQ(status.faulted, std::uint8_t{1});
    CHECK(status.faultMessage[0] != '\0');

    // La CPU queda parada: vuelve a renderizar y no avanza ni cambia la salida.
    const std::uint16_t stoppedPc = status.programCounter;
    const std::vector<float> later = render(host, 128, 64);
    CHECK(allEqual(later));
    CHECK_EQ(host.status().programCounter, stoppedPc);
    CHECK_EQ(host.status().faulted, std::uint8_t{1});
}

// --- Estrés ---------------------------------------------------------------

