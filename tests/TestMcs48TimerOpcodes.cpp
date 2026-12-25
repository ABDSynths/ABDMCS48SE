// TestMcs48Timer.cpp - Temporizador/contador del 8048.
//
// Cubre el contador de 8 bits, el prescaler de 32 ciclos, el flag de
// desbordamiento, los modos timer y contador externo y los opcodes que los
// manejan. La semantica esperada sale del manual del MCS-48 y de la tabla de
// MAME en docs/mame/mcs48.cpp.

#include "TestFramework.h"

#include <cstdint>

#include "core/Mcs48Cpu.h"
#include "core/Mcs48Timer.h"
#include "core/ProgramMemory.h"
#include "machines/GenericMcs48Machine.h"

namespace {

using bdmcs48::core::CpuFault;
using bdmcs48::core::Mcs48Cpu;
using bdmcs48::core::Mcs48Timer;
using bdmcs48::core::PortBus;
using bdmcs48::core::ProgramMemory;
using bdmcs48::core::TimerMode;

class TimerTestBus : public PortBus {};

ProgramMemory programOf(const std::uint8_t* bytes, std::size_t size) {
    ProgramMemory memory;
    CHECK(memory.loadBank(0, 0, bytes, size));
    return memory;
}

} // namespace

TEST(Mcs48Timer, MovATLeeElContador) {
    const std::uint8_t program[] = {0x42, 0x00}; // MOV A,T
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.timer().setCounter(0x42);
    cpu.step();
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x42});
    CHECK_EQ(cpu.cycles(), std::uint64_t{1});
}

TEST(Mcs48Timer, MovTAEscribeElContador) {
    const std::uint8_t program[] = {0x23, 0x77, 0x62, 0x42, 0x00};
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.step(); // MOV A,#0x77
    cpu.step(); // MOV T,A
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0x77});

    cpu.step(); // MOV A,T devuelve el mismo valor
    CHECK_EQ(cpu.accumulator(), std::uint8_t{0x77});
}

TEST(Mcs48Timer, StrTArrancaElContadorDeCiclos) {
    const std::uint8_t program[] = {0x55, 0x00, 0x00}; // STRT T ; NOP
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.timer().setCounter(0x00);
    cpu.step(); // STRT T
    CHECK_EQ(static_cast<int>(cpu.timer().mode()), static_cast<int>(TimerMode::Timer));

    // 31 NOP mas (32 ciclos contando el STRT T) -> primer incremento.
    for (int i = 0; i < 32; ++i) {
        cpu.step();
    }
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{1});
}

TEST(Mcs48Timer, StrCntArrancaElContadorDeEventos) {
    const std::uint8_t program[] = {0x45, 0x00}; // STRT CNT
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.step();
    CHECK_EQ(static_cast<int>(cpu.timer().mode()), static_cast<int>(TimerMode::EventCounter));

    // Los ciclos no cuentan en este modo; los pulsos externos si.
    cpu.runCycles(128);
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0});
    cpu.timer().externalPulse();
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{1});
}

TEST(Mcs48Timer, StopTcntDetieneSinBorrarElContador) {
    const std::uint8_t program[] = {0x55, 0x65, 0x00}; // STRT T ; STOP TCNT
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.timer().setCounter(0x20);
    cpu.step(); // STRT T (reinicia el prescaler)
    cpu.step(); // STOP TCNT
    CHECK_EQ(static_cast<int>(cpu.timer().mode()), static_cast<int>(TimerMode::Stopped));
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0x20});

    cpu.runCycles(128);
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0x20});
}

TEST(Mcs48Timer, ElDesbordamientoEnciendeElFlagObservable) {
    const std::uint8_t program[] = {0x55, 0x00, 0x00};
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.timer().setCounter(0xff);
    cpu.step(); // STRT T
    for (int i = 0; i < 32; ++i) {
        cpu.step();
    }
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0x00});
    CHECK(cpu.timer().timerFlag());

    cpu.timer().clearTimerFlag();
    CHECK(!cpu.timer().timerFlag());
}

TEST(Mcs48Timer, LasInterrupcionesSiguenFallando) {
    // El contador esta modelado, pero EN I, DIS I, EN TCNTI, DIS TCNTI,
    // ENT0 CLK, JNI y JTF exigen el modelo de interrupciones.
    const std::uint8_t opcodes[] = {0x05, 0x15, 0x16, 0x25, 0x35, 0x75, 0x86};
    for (std::uint8_t opcode : opcodes) {
        const std::uint8_t program[] = {opcode, 0x00};
        ProgramMemory memory = programOf(program, sizeof(program));
        TimerTestBus bus;
        Mcs48Cpu cpu(memory, &bus);

        cpu.step();
        CHECK_EQ(static_cast<int>(cpu.fault()), static_cast<int>(CpuFault::UnsupportedFeature));
        CHECK(cpu.faultMessage().find("interrupciones") != std::string::npos);
    }
}

TEST(Mcs48Timer, ResetLimpiaElContador) {
    const std::uint8_t program[] = {0x55, 0x00};
    ProgramMemory memory = programOf(program, sizeof(program));
    TimerTestBus bus;
    Mcs48Cpu cpu(memory, &bus);

    cpu.timer().setCounter(0x33);
    cpu.step();
    CHECK_EQ(static_cast<int>(cpu.timer().mode()), static_cast<int>(TimerMode::Timer));
    cpu.reset();
    CHECK_EQ(cpu.timer().counter(), std::uint8_t{0});
    CHECK_EQ(static_cast<int>(cpu.timer().mode()), static_cast<int>(TimerMode::Stopped));
    CHECK_EQ(cpu.cycles(), std::uint64_t{0});
}
