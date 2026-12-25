#include "TestFramework.h"

#include <fstream>
#include <vector>

#include "core/Mcs48Cpu.h"
#include "core/ProgramMemory.h"

using bdmcs48::core::CpuFault;
using bdmcs48::core::Mcs48Cpu;
using bdmcs48::core::PortBus;
using bdmcs48::core::ProgramMemory;

namespace {

class RecordingBus : public PortBus {
public:
    std::uint8_t ports[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    std::vector<std::uint8_t> writes;
    std::uint8_t external[16] = {};

    std::uint8_t readPort(std::uint8_t port) override { return ports[port & 0x07]; }

    void writePort(std::uint8_t port, std::uint8_t value) override {
        ports[port & 0x07] = value;
        writes.push_back(value);
    }

    std::uint8_t readExternal(std::uint8_t address) override { return external[address & 0x0f]; }

    void writeExternal(std::uint8_t address, std::uint8_t value) override {
        external[address & 0x0f] = value;
    }
};

ProgramMemory makeProgram(const std::vector<std::uint8_t>& code) {
    ProgramMemory memory;
    memory.loadBank(0, 0, code.data(), code.size());
    return memory;
}

} // namespace

TEST(Mcs48Cpu, MovdP4EscribeEnExpansor8243) {
    // 0x3C: MOVD P4,A
    ProgramMemory program = makeProgram({0x23, 0x0c, 0x3c}); // MOV A,#0x0C ; MOVD P4,A
    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);
    cpu.step();
    cpu.step();
    CHECK_EQ(bus.ports[4], std::uint8_t{0x0c});
    CHECK(!cpu.faulted());
}

TEST(Mcs48Cpu, OrlARegistro) {
    // 0x4B: ORL A,R3
    // MOV A,#0x12 ; MOV R3,#0x24 ; ORL A,R3
    ProgramMemory program = makeProgram({0x23, 0x12, 0xbb, 0x24, 0x4b});
    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);
    cpu.step();
    cpu.step();
    cpu.step();
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x12 | 0x24});
    CHECK(!cpu.faulted());
}

TEST(Mcs48Cpu, AnlAIndirectoR1) {
    // 0x51: ANL A,@R1
    // MOV A,#0xf0 ; MOV R1,#0x20 ; MOV @R1,#0x0f ; ANL A,@R1
    ProgramMemory program = makeProgram({0x23, 0xf0, 0xb9, 0x20, 0xb1, 0x0f, 0x51});
    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);
    cpu.step();
    cpu.step();
    cpu.step();
    cpu.step();
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x00}); // 0xF0 & 0x0F == 0x00
    CHECK(!cpu.faulted());
}

TEST(Mcs48Cpu, CallPagina2YRetorno) {
    // 0x54: CALL 2 (llama a pagina 2: 0x200 + argumento)
    // 0x000: CALL 0x220 ; NOP
    // 0x220: MOV A,#0x42 ; RET
    ProgramMemory program;
    const std::uint8_t page0[] = {0x54, 0x20, 0x00};
    const std::uint8_t sub[] = {0x23, 0x42, 0x83};
    CHECK(program.loadBank(0, 0x000, page0, sizeof(page0)));
    CHECK(program.loadBank(0, 0x220, sub, sizeof(sub)));

    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);
    cpu.step(); // CALL 0x220
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x220});
    cpu.step(); // MOV A,#0x42
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x42});
    cpu.step(); // RET -> vuelve a 0x002
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x002});
    cpu.step(); // NOP en 0x002
    CHECK(!cpu.faulted());
}

TEST(Mcs48Cpu, Jb5SaltaSegunBit5) {
    // 0xB2: JB5
    // Con bit 5 activo (0x20): debe saltar a 0x10
    {
        ProgramMemory program;
        const std::uint8_t code[] = {0x23, 0x20, 0xb2, 0x10, 0x00};
        const std::uint8_t target[] = {0x23, 0x99};
        CHECK(program.loadBank(0, 0, code, sizeof(code)));
        CHECK(program.loadBank(0, 0x10, target, sizeof(target)));
        RecordingBus bus;
        Mcs48Cpu cpu(program, &bus);
        cpu.step(); // MOV A,#0x20
        cpu.step(); // JB5 0x10
        CHECK_EQ(cpu.programCounter(), std::uint16_t{0x10});
        cpu.step(); // MOV A,#0x99
        CHECK_EQ(cpu.accumulator(), std::uint8_t{0x99});
        CHECK(!cpu.faulted());
    }
    // Con bit 5 inactivo (0x00): no salta, cae en el NOP
    {
        ProgramMemory program = makeProgram({0x23, 0x00, 0xb2, 0x10, 0x00});
        RecordingBus bus;
        Mcs48Cpu cpu(program, &bus);
        cpu.step(); // MOV A,#0x00
        cpu.step(); // JB5 0x10
        CHECK_EQ(cpu.programCounter(), std::uint16_t{0x04}); // siguiente instruccion
        CHECK(!cpu.faulted());
    }
}

TEST(Mcs48Cpu, Jt0NoSaltaEnV1) {
    // 0x36: JT0 (sin pin de test conectado en v1: nunca salta)
    ProgramMemory program = makeProgram({0x36, 0x20, 0x00});
    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);
    cpu.step(); // JT0 0x20
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x02}); // cae en NOP
    CHECK(!cpu.faulted());
}

TEST(Mcs48Cpu, JmppSaltaSegunTabla) {
    // 0xB3: JMPP @A (salto indirecto en la misma pagina)
    // 0x000: MOV A,#0x06 ; JMPP @A ; NOP
    // 0x006: byte de destino = 0x30
    // 0x030: MOV A,#0x77
    ProgramMemory program;
    const std::uint8_t code[] = {0x23, 0x06, 0xb3, 0x00, 0x00, 0x00, 0x30};
    const std::uint8_t dest[] = {0x23, 0x77};
    CHECK(program.loadBank(0, 0x000, code, sizeof(code)));
    CHECK(program.loadBank(0, 0x030, dest, sizeof(dest)));

    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);
    cpu.step(); // MOV A,#0x06
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x06});
    cpu.step(); // JMPP @A -> lee memoria en 0x006 (0x30) y salta a 0x030
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x030});
    cpu.step(); // MOV A,#0x77
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x77});
    CHECK(!cpu.faulted());
}

TEST(Mcs48Cpu, Juno6SecuenciaInitLimpiaRam) {
    // Secuencia real desensamblada de Juno-6 (upd8049c-238):
    // 0x0000: 0x27       (CLR A)
    // 0x0001: 0x04, 0xA0 (JMP 0x00A0)
    // ...
    // 0x00A0: 0xB8, 0x7F (MOV R0,#0x7F)
    // 0x00A2: 0xA0       (MOV @R0,A)
    // 0x00A3: 0xE8, 0xA2 (DJNZ R0,0x00A2)
    // 0x00A5: 0x00       (NOP)
    ProgramMemory program;
    const std::uint8_t resetCode[] = {0x27, 0x04, 0xa0};
    const std::uint8_t initCode[] = {0xb8, 0x7f, 0xa0, 0xe8, 0xa2, 0x00};
    CHECK(program.loadBank(0, 0x0000, resetCode, sizeof(resetCode)));
    CHECK(program.loadBank(0, 0x00a0, initCode, sizeof(initCode)));

    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);

    // Pre-llenar la RAM con valores no nulos
    for (std::uint8_t addr = 0; addr < 128; ++addr) {
        cpu.writeRam(addr, 0xee);
    }

    // Ejecutar hasta salir del bucle de inicializacion y limpieza de RAM (0x00A5)
    while (cpu.programCounter() != 0x00a5 && !cpu.faulted()) {
        cpu.step();
    }

    CHECK(!cpu.faulted());
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x00a5});
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x00});
    CHECK_EQ(cpu.readRegister(0), std::uint8_t{0x00});
    // Comprobar que las direcciones 0x01..0x7F se limpiaron a 0
    for (std::uint8_t addr = 1; addr <= 0x7f; ++addr) {
        CHECK_EQ(cpu.readRam(addr), std::uint8_t{0x00});
    }
}

TEST(Mcs48Cpu, Juno6RomRealArranqueSinFallo) {
    const std::string romPath = "D:/desarrollos/ABDSynths/ABDJuno6ROMRE/juno6/upd8049c-238.ic56";
    std::ifstream stream(romPath, std::ios::binary);
    if (!stream.is_open()) {
        return; // ROM privada no presente en este entorno; se omite limpiamente
    }
    std::vector<std::uint8_t> rom(2048);
    stream.read(reinterpret_cast<char*>(rom.data()), 2048);
    if (stream.gcount() != 2048) {
        return;
    }

    ProgramMemory program;
    CHECK(program.loadBank(0, 0, rom.data(), rom.size()));

    RecordingBus bus;
    Mcs48Cpu cpu(program, &bus);

    // Pre-llenar RAM con 0xCC para verificar limpieza
    for (std::uint8_t addr = 0; addr < 128; ++addr) {
        cpu.writeRam(addr, 0xcc);
    }

    // Ejecutar hasta que termine la secuencia de reset y borrado de RAM (0x00A5)
    while (cpu.programCounter() != 0x00a5 && !cpu.faulted()) {
        cpu.step();
    }

    CHECK(!cpu.faulted());
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x00a5});
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x00});
    CHECK_EQ(cpu.readRegister(0), std::uint8_t{0x00});
    // Toda la RAM 0x01..0x7F debe haber sido limpiada a 0x00 por el firmware real
    for (std::uint8_t addr = 1; addr <= 0x7f; ++addr) {
        CHECK_EQ(cpu.readRam(addr), std::uint8_t{0x00});
    }

    // Continuar ejecutando la inicializacion de perifericos de Juno-6 hasta EN I (0x00F2).
    // Ningun opcode debe fallar por instruccion ilegal; la CPU se detiene limpiamente al
    // llegar a EN I (0x05) con CpuFault::UnsupportedFeature (politica arquitectonica v1).
    while (!cpu.faulted()) {
        cpu.step();
    }
    CHECK(cpu.fault() == CpuFault::UnsupportedFeature);
    CHECK_EQ(cpu.programCounter(), std::uint16_t{0x00f3});
}
