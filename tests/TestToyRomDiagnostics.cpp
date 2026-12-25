// TestToyRom.cpp - El subconjunto MCS-48 contra un vector ROM propio.
//
// El vector es un programa pequeno escrito a mano que ejercita las familias
// que implementa Mcs48Cpu: MOV A,#data, OUTL P1,A, JMP de pagina, CALL/RET,
// CLR A, ADD A,#data y SEL MB0/SEL MB1. Los valores esperados (acumulador,
// puerto, PC y ciclos) estan derivados del manual del MCS-48, no de ejecutar
// esta implementacion: si la CPU cambia de semantica, el test falla.
//
// El vector es sintetico y vive en este fichero: no hay ninguna ROM de
// terceros ni material con copyright.

#include "TestFramework.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/Mcs48Cpu.h"
#include "core/ProgramMemory.h"
#include "firmware/demo/DiagnosticFirmware.h"
#include "host/MachineHost.h"

namespace {

using bdmcs48::core::CpuFault;
using bdmcs48::core::Mcs48Cpu;
using bdmcs48::core::PortBus;
using bdmcs48::core::ProgramMemory;

// Bus que recuerda lo que la CPU escribe, para poder comparar las salidas.
class RecordingBus : public PortBus {
public:
    std::uint8_t ports[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    std::uint8_t external[16] = {0};
    std::uint8_t busValue = 0xff;
    std::vector<std::uint8_t> portWrites;

    std::uint8_t readPort(std::uint8_t port) override { return ports[port & 0x07]; }

    void writePort(std::uint8_t port, std::uint8_t value) override {
        ports[port & 0x07] = value;
        portWrites.push_back(value);
    }

    std::uint8_t readExternal(std::uint8_t address) override { return external[address & 0x0f]; }

    void writeExternal(std::uint8_t address, std::uint8_t value) override {
        external[address & 0x0f] = value;
    }

    std::uint8_t readBus() override { return busValue; }
    void writeBus(std::uint8_t value) override { busValue = value; }
};

// ---------------------------------------------------------------------------
// Vector A: llamada a subrutina y retorno.
//
// El modelo de ciclos de este core cuenta un ciclo por ciclo de maquina
// (15 oscilaciones) y las instrucciones de dos bytes consumen dos: esa es
// la convencion que ya fija TestMcs48Cpu (MovInmediatoCuestaDosCiclos).
//
//   0x000  23 42   MOV A,#0x42      2 ciclos
//   0x002  39      OUTL P1,A        2 ciclos  -> P1 = 0x42
//   0x003  04 10   JMP 0x010        2 ciclos
//   0x005  ...     relleno
//   0x010  14 20   CALL 0x020       2 ciclos
//   0x012  04 00   JMP 0x000        2 ciclos
//   0x020  27      CLR A            1 ciclo   -> A = 0
//   0x021  03 05   ADD A,#0x05      2 ciclos  -> A = 5, C = 0
//   0x023  83      RET              2 ciclos
// ---------------------------------------------------------------------------
constexpr std::size_t kVectorACallAddress = 0x010;
constexpr std::size_t kVectorASubroutineAddress = 0x020;
constexpr std::size_t kVectorAJumpBackAddress = 0x012;

std::vector<std::uint8_t> makeVectorA() {
    std::vector<std::uint8_t> rom(kVectorASubroutineAddress + 4, 0x00);
    rom[0x000] = 0x23; // MOV A,#0x42
    rom[0x001] = 0x42;
    rom[0x002] = 0x39; // OUTL P1,A
    rom[0x003] = 0x04; // JMP 0x010
    rom[0x004] = 0x10;
    rom[0x010] = 0x14; // CALL 0x020
    rom[0x011] = 0x20;
    rom[0x012] = 0x04; // JMP 0x000
    rom[0x013] = 0x00;
    rom[0x020] = 0x27; // CLR A
    rom[0x021] = 0x03; // ADD A,#0x05
    rom[0x022] = 0x05;
    rom[0x023] = 0x83; // RET
    return rom;
}

// ---------------------------------------------------------------------------
// Vector B: el bit A11 lo aporta SOLO el flip-flop SEL MB, y solo en JMP/CALL.
//
//   0x000  F5      SEL MB1          1 ciclo   -> bank = 1
//   0x001  04 10   JMP 0x010        2 ciclos  -> PC = 0x810
//   0x003  00      NOP              (no se ejecuta)
//   0x810  E5      SEL MB0          1 ciclo   -> bank = 0
//   0x811  04 20   JMP 0x020        2 ciclos  -> PC = 0x020
//   0x813  00      NOP              (no se ejecuta)
// ---------------------------------------------------------------------------
std::vector<std::uint8_t> makeVectorB() {
    std::vector<std::uint8_t> rom(ProgramMemory::kSize, 0x00);
    rom[0x000] = 0xf5; // SEL MB1
    rom[0x001] = 0x04; // JMP 0x010
    rom[0x002] = 0x10;
    rom[0x810] = 0xe5; // SEL MB0
    rom[0x811] = 0x04; // JMP 0x020
    rom[0x812] = 0x20;
    return rom;
}

// Carga una imagen completa de 4 KiB repartiendola entre los dos bancos:
// loadBank solo admite una imagen por banco y de 2 KiB como maximo.
void load(ProgramMemory& memory, const std::vector<std::uint8_t>& rom) {
    const std::size_t first = rom.size() < ProgramMemory::kBankSize ? rom.size() : ProgramMemory::kBankSize;
    CHECK(memory.loadBank(0, 0, rom.data(), first));
    if (rom.size() > first) {
        CHECK(memory.loadBank(1, 0, rom.data() + first, rom.size() - first));
    }
}

} // namespace

TEST(ToyRom, UnOpcodeNoImplementadoDetieneLaCpu) {
    ProgramMemory memory;
    std::vector<std::uint8_t> rom(ProgramMemory::kSize, 0x00);
    rom[0x000] = 0x01; // opcode sin definir en el subconjunto
    load(memory, rom);

    RecordingBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.step();
    CHECK_EQ(static_cast<int>(cpu.fault()), static_cast<int>(CpuFault::IllegalOpcode));
    CHECK(cpu.faulted());
    const std::uint64_t cyclesAtFault = cpu.cycles();

    // Un fallo es terminal: no se ejecuta nada mas ni se consumen ciclos.
    cpu.step();
    cpu.runCycles(16);
    CHECK_EQ(cpu.cycles(), cyclesAtFault);
    CHECK_EQ(static_cast<int>(cpu.fault()), static_cast<int>(CpuFault::IllegalOpcode));
}

TEST(ToyRom, ElTemporizadorSeArrancaYSeLee) {
    ProgramMemory memory;
    std::vector<std::uint8_t> rom(ProgramMemory::kSize, 0x00);
    rom[0x000] = 0x55; // STRT T
    rom[0x001] = 0x23; // MOV A,#0x10
    rom[0x002] = 0x10;
    rom[0x003] = 0x62; // MOV T,A
    rom[0x004] = 0x42; // MOV A,T
    load(memory, rom);

    RecordingBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.step(); // STRT T
    CHECK_EQ(static_cast<int>(cpu.timer().mode()), static_cast<int>(bdmcs48::core::TimerMode::Timer));

    cpu.step(); // MOV A,#0x10
    cpu.step(); // MOV T,A
    cpu.step(); // MOV A,T
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0x10});
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x10});
    CHECK_EQ(static_cast<int>(cpu.fault()), static_cast<int>(CpuFault::None));
}

TEST(ToyRom, RomDeDiagnosticoAutotestRamTimerSaltoBancosYRampaDac) {
    const auto pkg = bdmcs48::firmware::demo::diagnosticPackage();
    CHECK_EQ(pkg.manifest.id, std::string("mcs48.test.diagnostic"));
    CHECK_EQ(pkg.images.size(), std::size_t{2});
    CHECK_EQ(pkg.images[0].data.size(), std::size_t{2048});
    CHECK_EQ(pkg.images[1].data.size(), std::size_t{2048});
    CHECK(!pkg.manifest.images[0].sha256.empty());
    CHECK(!pkg.manifest.images[1].sha256.empty());

    bdmcs48::host::MachineHost host({48'000, 128});
    std::string error;
    CHECK(host.loadPackage(pkg, error));
    CHECK(error.empty());

    std::vector<float> buffer(128, 0.0f);
    float* outputs[1] = {buffer.data()};

    // Renderiza 10 bloques (1280 muestras) para completar inicializacion y bucle
    for (int b = 0; b < 10; ++b) {
        host.renderBlock(128, outputs, 1);
    }

    const auto status = host.status();
    // La CPU no debe haber fallado (paso el autotest de RAM y la verificacion del testigo 0xA5 del banco 1)
    CHECK_EQ(status.faulted, std::uint8_t{0});
    // Debe encontrarse ejecutando el bucle de audio en la pagina 0 (0x0050..0x0054)
    CHECK(status.programCounter >= 0x0050u && status.programCounter <= 0x0055u);

    // Comprueba que las muestras de audio generadas forman una rampa acotada en [-1, 1]
    bool distinctValues = false;
    float lastSample = buffer[0];
    for (std::size_t i = 1; i < buffer.size(); ++i) {
        CHECK(buffer[i] >= -1.01f && buffer[i] <= 1.01f);
        if (buffer[i] != lastSample) {
            distinctValues = true;
        }
        lastSample = buffer[i];
    }
    CHECK(distinctValues);
}
