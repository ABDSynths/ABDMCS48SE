// WasmEngine.cpp - puente C del motor puro para el navegador.
//
// No hay JUCE ni host de escritorio: la pagina crea el motor, le manda notas y
// pide bloques. El motor renderiza mono; el puente devuelve el mismo sample en
// los dos canales para que el navegador no tenga que duplicar nada.

#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"

namespace {

using bdmcs48::instrument::FlatParamStore;
using bdmcs48::instrument::SynthEngineCore;

struct WasmEngine {
    FlatParamStore store;
    SynthEngineCore core;
    std::vector<float> mono;
    std::vector<float> stereo;
    abd::synth::MidiEvent pending[16]{};
    int pendingCount = 0;
    int maxBlock = 0;
};

WasmEngine* engine(void* handle) { return static_cast<WasmEngine*>(handle); }

void push(WasmEngine& e, const abd::synth::MidiEvent& event) {
    if (e.pendingCount < 16) e.pending[e.pendingCount++] = event;
}

} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void* bdmcs48_create(int sampleRate, int maxBlock) {
    auto* e = new WasmEngine();
    e->maxBlock = std::clamp(maxBlock, 64, 4096);
    e->mono.assign(static_cast<std::size_t>(e->maxBlock), 0.0f);
    e->stereo.assign(static_cast<std::size_t>(e->maxBlock) * 2, 0.0f);
    e->store.resetToDefaults();
    e->core.bindFlatParamStore(e->store);
    e->core.prepare(sampleRate > 0 ? sampleRate : 48000, e->maxBlock);
    return e;
}

EMSCRIPTEN_KEEPALIVE void bdmcs48_destroy(void* handle) { delete engine(handle); }

EMSCRIPTEN_KEEPALIVE void bdmcs48_note_on(void* handle, int note, float velocity) {
    if (auto* e = engine(handle)) push(*e, abd::synth::MidiEvent::noteOn(1, note, velocity));
}

EMSCRIPTEN_KEEPALIVE void bdmcs48_note_off(void* handle, int note) {
    if (auto* e = engine(handle)) push(*e, abd::synth::MidiEvent::noteOff(1, note));
}

EMSCRIPTEN_KEEPALIVE void bdmcs48_all_notes_off(void* handle) {
    if (auto* e = engine(handle)) push(*e, abd::synth::MidiEvent{{0xB0, 123, 0}, 3, 0});
}

EMSCRIPTEN_KEEPALIVE void bdmcs48_set_pitch_bend(void* handle, float value) {
    if (auto* e = engine(handle)) e->core.setPitchBend(value);
}

EMSCRIPTEN_KEEPALIVE void bdmcs48_set_mod_wheel(void* handle, float value) {
    if (auto* e = engine(handle)) e->core.setModWheel(value);
}

EMSCRIPTEN_KEEPALIVE float bdmcs48_pitch_bend(void* handle) {
    auto* e = engine(handle);
    return e != nullptr ? e->core.pitchBend() : 0.0f;
}

EMSCRIPTEN_KEEPALIVE int bdmcs48_clock_command(void* handle) {
    auto* e = engine(handle);
    return e != nullptr ? e->core.voice().clockCommandValue() : 0;
}

EMSCRIPTEN_KEEPALIVE int bdmcs48_note(void* handle) {
    auto* e = engine(handle);
    return e != nullptr ? e->core.voice().currentNote() : -1;
}

EMSCRIPTEN_KEEPALIVE float bdmcs48_frequency(void* handle) {
    auto* e = engine(handle);
    return e != nullptr ? e->core.displayFrequency() : 0.0f;
}

EMSCRIPTEN_KEEPALIVE int bdmcs48_set_param(void* handle, const char* id, float value) {
    auto* e = engine(handle);
    return (e != nullptr && e->store.setRaw(id, value)) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE float bdmcs48_get_param(void* handle, const char* id) {
    auto* e = engine(handle);
    return e != nullptr ? e->store.getRaw(id, 0.0f) : 0.0f;
}

// Renderiza `frames` muestras y devuelve un buffer intercalado L,R.
EMSCRIPTEN_KEEPALIVE float* bdmcs48_render(void* handle, int frames) {
    auto* e = engine(handle);
    if (e == nullptr) return nullptr;
    frames = std::clamp(frames, 0, e->maxBlock);
    float* channels[1] = {e->mono.data()};
    e->core.processBlock(abd::synth::AudioBlockView(channels, 1, frames), e->pending, e->pendingCount);
    e->pendingCount = 0;
    for (int i = 0; i < frames; ++i) {
        e->stereo[static_cast<std::size_t>(i) * 2] = e->mono[i];
        e->stereo[static_cast<std::size_t>(i) * 2 + 1] = e->mono[i];
    }
    return e->stereo.data();
}

EMSCRIPTEN_KEEPALIVE float bdmcs48_level(void* handle) {
    auto* e = engine(handle);
    return e != nullptr ? e->core.displayLevel() : 0.0f;
}

EMSCRIPTEN_KEEPALIVE int bdmcs48_sounding(void* handle) {
    auto* e = engine(handle);
    return (e != nullptr && e->core.sounding()) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int bdmcs48_sample_rate(void* handle) {
    auto* e = engine(handle);
    return e != nullptr ? static_cast<int>(e->core.sampleRate()) : 0;
}

} // extern "C"
