// WavetablePercussionInternal.h - Enlaces internos de la ROM wavetable.
//
// buildProgramBank() vive en WavetablePercussionBank.cpp para que el fichero
// principal quede corto; el resto del modulo no lo usa.

#pragma once

#include <cstdint>
#include <vector>

namespace bdmcs48::firmware::demo::detail {

std::vector<std::uint8_t> buildProgramBank();

} // namespace bdmcs48::firmware::demo::detail
