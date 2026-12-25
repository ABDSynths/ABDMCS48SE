// BenchReport.cpp - Impresion de las medidas del benchmark.

#include "BenchReport.h"

#include <cstdio>

void printCsvHeader() {
    std::printf("sample_rate_hz,block_size,instances,audio_seconds,ms_per_block_total,"
                "ms_per_block_instance,realtime_factor_total,realtime_factor_instance,"
                "cpu_percent_one_core_per_instance\n");
}

void printCsvRow(const Measurement& measurement) {
    const double cpuPercent = measurement.realtimeFactorInstance > 0.0
                                  ? 100.0 / measurement.realtimeFactorInstance
                                  : 0.0;
    std::printf("%u,%u,%u,%.2f,%.4f,%.4f,%.1f,%.1f,%.2f\n",
                measurement.sampleRateHz, measurement.blockSize, measurement.instanceCount,
                measurement.audioSeconds, measurement.millisecondsPerBlockTotal,
                measurement.millisecondsPerBlockInstance, measurement.realtimeFactorTotal,
                measurement.realtimeFactorInstance, cpuPercent);
}

void printTableHeader(std::uint32_t sampleRateHz, double seconds, int repeats) {
    std::printf("\n%u Hz - %.2f s de audio por medida, minimo de %d repeticiones\n",
                sampleRateHz, seconds, repeats);
    std::printf("%8s %5s %16s %16s %14s %14s %10s\n",
                "bloque", "inst", "ms/bloque tot", "ms/bloque inst", "tiempo real", "x inst",
                "CPU % inst");
}

void printTableRow(const Measurement& measurement) {
    std::printf("%8u %5u %16.4f %16.4f %14.1f %14.1f %10.2f\n",
                measurement.blockSize, measurement.instanceCount,
                measurement.millisecondsPerBlockTotal, measurement.millisecondsPerBlockInstance,
                measurement.realtimeFactorTotal, measurement.realtimeFactorInstance,
                measurement.realtimeFactorInstance > 0.0
                    ? 100.0 / measurement.realtimeFactorInstance
                    : 0.0);
}

