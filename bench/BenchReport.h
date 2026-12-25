// BenchReport.h - Tipos e impresion del benchmark de renderBlock().
//
// Separado de ProcessBlockBenchmark.cpp para que el punto de entrada quede
// corto: aqui solo viven la medida y su representacion en CSV o tabla.

#pragma once

#include <cstdint>

struct Measurement {
    std::uint32_t sampleRateHz = 0;
    std::uint32_t blockSize = 0;
    std::uint32_t instanceCount = 0;
    double audioSeconds = 0.0;
    double millisecondsPerBlockTotal = 0.0;
    double millisecondsPerBlockInstance = 0.0;
    double realtimeFactorTotal = 0.0;
    double realtimeFactorInstance = 0.0;
};

Measurement measure(std::uint32_t sampleRateHz, std::uint32_t blockSize,
                    std::uint32_t instanceCount, double seconds, int repeats);

void printCsvHeader();
void printCsvRow(const Measurement& measurement);
void printTableHeader(std::uint32_t sampleRateHz, double seconds, int repeats);
void printTableRow(const Measurement& measurement);
