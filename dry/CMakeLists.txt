cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Build Universal Binary for macOS" FORCE)
endif()

project(ABDMCS48SE VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# 1. ABDShared (100% JUCE-free modules + PluginWrapper)
if(DEFINED ENV{ABDSHARED_CODE_DIR} AND NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "$ENV{ABDSHARED_CODE_DIR}")
endif()
if(NOT DEFINED ABDSHARED_CODE_DIR)
    set(ABDSHARED_CODE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code")
endif()
set(ABDSHARED_CODE_DIR "${ABDSHARED_CODE_DIR}" CACHE PATH "Path to ABDShared Code directory")

include("${ABDSHARED_CODE_DIR}/PluginWrapper/PluginWrapper.cmake")
abd_init_dry_project()
add_subdirectory("${ABDSHARED_CODE_DIR}" "${CMAKE_BINARY_DIR}/ABDShared_build")
include("${ABDSHARED_CODE_DIR}/PluginWrapper/SynthFactory.cmake")

# Win32 (V-Machine / VST2 32 bits): choc_DynamicLibrary.h usa
# /alternatename:choc_LoadLibraryA=LoadLibraryA, y el linker MSVC x86 no
# resuelve ese nombre porque las funciones __stdcall van decoradas
# (_choc_LoadLibraryA@4). Si windows.h ya esta incluido, CHOC usa directamente
# ::LoadLibraryA. Forzamos su inclusion solo en la libreria del wrapper y solo
# en 32 bits, sin tocar el SDK vendoreado.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_compile_options(ABDShared_PluginWrapper PRIVATE /FIwindows.h /DNOMINMAX)
endif()

# 2. ABDMCS48SE Pure C++20 Core + PluginAdapter (100% DRY against ABDShared/Code/SynthEngines/Mcs48)
set(MCS_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(MCS48_SHARED_DIR "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code/SynthEngines/Mcs48")

add_library(bdmcs48_core INTERFACE)
target_include_directories(bdmcs48_core INTERFACE
    "${MCS_ROOT}/source"
    "${MCS48_SHARED_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code"
)
target_compile_features(bdmcs48_core INTERFACE cxx_std_20)

add_library(bdmcs48_core_impl STATIC
    "${MCS48_SHARED_DIR}/core/ProgramMemory.cpp"
    "${MCS48_SHARED_DIR}/core/Mcs48Cpu.cpp"
    "${MCS48_SHARED_DIR}/core/Mcs48CpuState.cpp"
    "${MCS48_SHARED_DIR}/core/Mcs48CpuExecShared.cpp"
    "${MCS48_SHARED_DIR}/core/Mcs48CpuExecLow.cpp"
    "${MCS48_SHARED_DIR}/core/Mcs48CpuExecHigh.cpp"
    "${MCS48_SHARED_DIR}/core/CoreClock.cpp"
    "${MCS48_SHARED_DIR}/core/Mcs48Timer.cpp"
    "${MCS48_SHARED_DIR}/core/MachineExchange.cpp"
    "${MCS48_SHARED_DIR}/core/Diagnostics.cpp"
    "${MCS48_SHARED_DIR}/core/OpcodeNames.cpp"
    "${MCS48_SHARED_DIR}/core/MachineProfile.cpp"
)
target_link_libraries(bdmcs48_core_impl PUBLIC bdmcs48_core)

add_library(bdmcs48_firmware STATIC
    "${MCS48_SHARED_DIR}/firmware/Json.cpp"
    "${MCS48_SHARED_DIR}/firmware/JsonParser.cpp"
    "${MCS48_SHARED_DIR}/firmware/JsonScanner.cpp"
    "${MCS48_SHARED_DIR}/firmware/Sha256.cpp"
    "${MCS48_SHARED_DIR}/firmware/FirmwarePackage.cpp"
    "${MCS48_SHARED_DIR}/firmware/FirmwareValidation.cpp"
    "${MCS48_SHARED_DIR}/firmware/PackageLoader.cpp"
    "${MCS_ROOT}/source/firmware/demo/DemoFirmware.cpp"
    "${MCS48_SHARED_DIR}/firmware/demo/MonoVoiceFirmware.cpp"
    "${MCS48_SHARED_DIR}/firmware/demo/EnhancedMonoVoiceFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/MarioBrosFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/DiagnosticFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/WavetablePercussionFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/WavetablePercussionBank.cpp"
)
target_link_libraries(bdmcs48_firmware PUBLIC bdmcs48_core)

add_library(bdmcs48_machines STATIC
    "${MCS48_SHARED_DIR}/machines/GenericMcs48Machine.cpp"
    "${MCS48_SHARED_DIR}/machines/MachineFactory.cpp"
)
target_link_libraries(bdmcs48_machines PUBLIC bdmcs48_core bdmcs48_core_impl bdmcs48_firmware)

add_library(bdmcs48_instrument STATIC
    "${MCS48_SHARED_DIR}/instrument/MonoVoice.cpp"
    "${MCS48_SHARED_DIR}/instrument/MonoVoiceExpression.cpp"
    "${MCS48_SHARED_DIR}/instrument/CommandMatrix.cpp"
)
target_link_libraries(bdmcs48_instrument PUBLIC bdmcs48_core)

add_library(bdmcs48_host STATIC
    "${MCS_ROOT}/source/host/MachineHost.cpp"
    "${MCS_ROOT}/source/host/DiagnosticsProtocol.cpp"
    "${MCS_ROOT}/source/host/HttpServer.cpp"
    "${MCS_ROOT}/source/host/HttpClient.cpp"
)
target_link_libraries(bdmcs48_host PRIVATE bdmcs48_machines bdmcs48_core_impl)
if(WIN32)
    target_link_libraries(bdmcs48_host PUBLIC ws2_32)
endif()

add_library(abdmcs48se_engine STATIC
    "${MCS_ROOT}/source/instrument/SynthEngineCore.cpp"
    "${MCS_ROOT}/source/instrument/SynthEngineCoreRender.cpp"
    "${MCS_ROOT}/source/plugin/ABDMcs48PluginAdapter.cpp"
    "${MCS_ROOT}/source/plugin/Mcs48BridgeCommands.cpp"
    "${MCS_ROOT}/source/plugin/Mcs48RomCodecs.cpp"
    "${MCS_ROOT}/source/plugin/Mcs48RomListing.cpp"
    "${MCS_ROOT}/source/plugin/Mcs48RomPackage.cpp"
    "${MCS_ROOT}/source/plugin/Mcs48BridgeStorage.cpp"
    "${MCS_ROOT}/source/plugin/Mcs48UiStateJson.cpp"
)
target_link_libraries(abdmcs48se_engine PUBLIC
    bdmcs48_host
    bdmcs48_instrument
    bdmcs48_machines
    bdmcs48_firmware
    ABDShared::SynthCore
    ABDShared::PluginWrapper
)

abd_declare_synth_plugin_from_manifest(
    TARGET ABDMCS48SE
    ROOT_DIR "${MCS_ROOT}"
    ENGINE_LIB abdmcs48se_engine
    VERSION "0.1.0"
)

enable_testing()
abd_add_synth_tier1_gate(
    TARGET ABDMCS48SE_Tier1Gate
    PLUGIN_TARGET ABDMCS48SE
    ENGINE_LIB abdmcs48se_engine
    GOLDEN_FILE "${MCS_ROOT}/Tests/fixtures/golden_audio.json"
)

# Los directorios de archivo y PDB de CLAP, VST3 y VST2 los fija
# abd_add_synth_plugin en ABDShared/Code/PluginWrapper/PluginWrapper.cmake, para
# que el enlace en paralelo valga en todos los sintes.
