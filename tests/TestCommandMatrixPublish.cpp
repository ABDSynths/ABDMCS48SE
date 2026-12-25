#include "TestFramework.h"

#include <array>
#include <cmath>
#include <cstdint>

#include "instrument/CommandMatrix.h"
#include "machines/GenericMcs48Machine.h"

namespace {

using bdmcs48::instrument::CommandMatrix;
using bdmcs48::instrument::MatrixMutation;
using bdmcs48::instrument::MatrixRow;
using bdmcs48::instrument::MatrixTarget;

constexpr double kSampleRate = 48'000.0;

// Valor nativo de un comando de la matriz, deshaciendo la normalizacion que
// aplica MachineHost (valor / 32767).
double nativeValue(MatrixTarget target, std::int32_t command) {
    const double normalized = static_cast<double>(command) / 32'767.0;
    const double min = CommandMatrix::minFor(target);
    const double max = CommandMatrix::maxFor(target);
    return min + normalized * (max - min);
}

std::array<MatrixRow, CommandMatrix::kRows> singleRow(const MatrixRow& row) {
    std::array<MatrixRow, CommandMatrix::kRows> rows{};
    rows[0] = row;
    rows[0].enabled = true;
    return rows;
}

} // namespace

TEST(CommandMatrix, LasFilasPublicadasLleganAlHiloDeAudio) {
    CommandMatrix matrix(kSampleRate);
    MatrixRow row;
    row.enabled = true;
    row.note = 72;
    row.target = MatrixTarget::LatchWrite;
    row.value = 200.0f;
    row.currentValue = 200.0f;
    matrix.publishRows(singleRow(row));

    CHECK(matrix.consumePublishedRows());
    CHECK_EQ(matrix.rows()[0].note, 72);
    CHECK(matrix.rows()[0].enabled);

    // Sin publicacion nueva, consumir no cambia nada.
    CHECK_EQ(matrix.consumePublishedRows(), false);
}

TEST(CommandMatrix, ResetOlvidaLoProgramado) {
    CommandMatrix matrix(kSampleRate);
    MatrixRow row;
    row.enabled = true;
    row.note = 60;
    matrix.publishRows(singleRow(row));
    matrix.consumePublishedRows();
    matrix.noteOn(60);
    CHECK_EQ(matrix.pendingCount(), 1u);

    matrix.reset();
    CHECK_EQ(matrix.pendingCount(), 0u);
    CHECK_EQ(matrix.rows()[0].enabled, true); // fila 0 activa por defecto
    CHECK_EQ(matrix.rows()[1].enabled, false);
}

TEST(CommandMatrix, DisparoYMutacionDacQuantize) {
    CommandMatrix matrix(kSampleRate);
    MatrixRow row;
    row.enabled = true;
    row.note = 64;
    row.target = MatrixTarget::DacQuantize;
    row.value = 8.0f;
    row.currentValue = 8.0f;
    row.mutation = MatrixMutation::Decrement;
    row.mutationAmount = 1.0f;
    matrix.publishRows(singleRow(row));
    CHECK(matrix.consumePublishedRows());

    matrix.noteOn(64);
    CHECK_EQ(matrix.pendingCount(), 1u);

    CommandMatrix::Command command;
    CHECK(matrix.popDue(command));
    CHECK_EQ(command.id, CommandMatrix::kDacQuantizeCommandId);
    // 8 bits -> valor normalizado maximo (32767)
    CHECK_EQ(command.value, 32'767);

    // Tras la primera ejecucion, muto a 7 bits
    CHECK_NEAR(matrix.rows()[0].currentValue, 7.0f, 1e-4);

    // Segundo disparo: debe emitir el comando de 7 bits y mutar a 6
    matrix.noteOn(64);
    CHECK(matrix.popDue(command));
    CHECK_EQ(command.id, CommandMatrix::kDacQuantizeCommandId);
    CHECK_NEAR(matrix.rows()[0].currentValue, 6.0f, 1e-4);
}

TEST(CommandMatrix, DisparoFreeze) {
    CommandMatrix matrix(kSampleRate);
    MatrixRow row;
    row.enabled = true;
    row.note = 67;
    row.target = MatrixTarget::Freeze;
    row.value = 1.0f;
    row.currentValue = 1.0f;
    matrix.publishRows(singleRow(row));
    CHECK(matrix.consumePublishedRows());

    matrix.noteOn(67);
    CHECK_EQ(matrix.pendingCount(), 1u);

    CommandMatrix::Command command;
    CHECK(matrix.popDue(command));
    CHECK_EQ(command.id, CommandMatrix::kFreezeCommandId);
    CHECK_EQ(command.value, 32'767);
}

TEST(CommandMatrix, ReversibilidadResetRestauraValoresNeutros) {
    CommandMatrix matrix(kSampleRate);
    std::array<MatrixRow, CommandMatrix::kRows> rows = CommandMatrix::defaults();

    // Deformaciones agresivas de Circuit Bending
    rows[0].target = MatrixTarget::EngineClock;
    rows[0].currentValue = 4.0f;
    rows[1].enabled = true;
    rows[1].target = MatrixTarget::DacQuantize;
    rows[1].currentValue = 2.0f;
    rows[2].enabled = true;
    rows[2].target = MatrixTarget::Freeze;
    rows[2].currentValue = 1.0f;

    matrix.publishRows(rows);
    matrix.consumePublishedRows();
    matrix.noteOn(60);
    matrix.noteOn(61);

    CHECK(matrix.pendingCount() > 0);
    CHECK(matrix.rows()[0].currentValue != 1.0f);

    // Reset reversibilidad
    matrix.reset();
    CHECK_EQ(matrix.pendingCount(), 0u);
    CHECK_EQ(matrix.rows()[0].target, MatrixTarget::EngineClock);
    CHECK_EQ(matrix.rows()[0].currentValue, 1.0f);
    CHECK_EQ(matrix.rows()[1].enabled, false);
    CHECK_EQ(matrix.rows()[2].enabled, false);
}
