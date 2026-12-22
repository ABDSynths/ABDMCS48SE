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
set(ABDSHARED_BUILD_AUTOUPDATER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_HARDWAREDRIVERS OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_BANKMANAGER OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_AUDIOCOMPARATOR OFF CACHE BOOL "" FORCE)
set(ABDSHARED_BUILD_PLUGINWRAPPER ON CACHE BOOL "" FORCE)

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code" "${CMAKE_BINARY_DIR}/ABDShared_build")

# Win32 (V-Machine / VST2 32 bits): choc_DynamicLibrary.h usa
# /alternatename:choc_LoadLibraryA=LoadLibraryA, y el linker MSVC x86 no
# resuelve ese nombre porque las funciones __stdcall van decoradas
# (_choc_LoadLibraryA@4). Si windows.h ya esta incluido, CHOC usa directamente
# ::LoadLibraryA. Forzamos su inclusion solo en la libreria del wrapper y solo
# en 32 bits, sin tocar el SDK vendoreado.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_compile_options(ABDShared_PluginWrapper PRIVATE /FIwindows.h /DNOMINMAX)
endif()

# 2. ABDMCS48SE Pure C++20 Core + PluginAdapter
set(MCS_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

add_library(bdmcs48_core INTERFACE)
target_include_directories(bdmcs48_core INTERFACE "${MCS_ROOT}/source" "${CMAKE_CURRENT_LIST_DIR}/../../ABDShared/Code")
target_compile_features(bdmcs48_core INTERFACE cxx_std_20)

add_library(bdmcs48_core_impl STATIC
    "${MCS_ROOT}/source/core/ProgramMemory.cpp"
    "${MCS_ROOT}/source/core/Mcs48Cpu.cpp"
    "${MCS_ROOT}/source/core/Mcs48CpuState.cpp"
    "${MCS_ROOT}/source/core/Mcs48CpuExecShared.cpp"
    "${MCS_ROOT}/source/core/Mcs48CpuExecLow.cpp"
    "${MCS_ROOT}/source/core/Mcs48CpuExecHigh.cpp"
    "${MCS_ROOT}/source/core/CoreClock.cpp"
    "${MCS_ROOT}/source/core/Mcs48Timer.cpp"
    "${MCS_ROOT}/source/core/MachineExchange.cpp"
    "${MCS_ROOT}/source/core/Diagnostics.cpp"
    "${MCS_ROOT}/source/core/OpcodeNames.cpp"
    "${MCS_ROOT}/source/core/MachineProfile.cpp"
)
target_link_libraries(bdmcs48_core_impl PUBLIC bdmcs48_core)

add_library(bdmcs48_firmware STATIC
    "${MCS_ROOT}/source/firmware/Json.cpp"
    "${MCS_ROOT}/source/firmware/JsonParser.cpp"
    "${MCS_ROOT}/source/firmware/JsonScanner.cpp"
    "${MCS_ROOT}/source/firmware/Sha256.cpp"
    "${MCS_ROOT}/source/firmware/FirmwarePackage.cpp"
    "${MCS_ROOT}/source/firmware/FirmwareValidation.cpp"
    "${MCS_ROOT}/source/firmware/PackageLoader.cpp"
    "${MCS_ROOT}/source/firmware/demo/DemoFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/MonoVoiceFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/EnhancedMonoVoiceFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/MarioBrosFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/DiagnosticFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/WavetablePercussionFirmware.cpp"
    "${MCS_ROOT}/source/firmware/demo/WavetablePercussionBank.cpp"
)
target_link_libraries(bdmcs48_firmware PUBLIC bdmcs48_core)

add_library(bdmcs48_machines STATIC
    "${MCS_ROOT}/source/machines/GenericMcs48Machine.cpp"
    "${MCS_ROOT}/source/machines/MachineFactory.cpp"
)
target_link_libraries(bdmcs48_machines PUBLIC bdmcs48_core bdmcs48_core_impl bdmcs48_firmware)

add_library(bdmcs48_instrument STATIC
    "${MCS_ROOT}/source/instrument/MonoVoice.cpp"
    "${MCS_ROOT}/source/instrument/MonoVoiceExpression.cpp"
    "${MCS_ROOT}/source/instrument/CommandMatrix.cpp"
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

# 3. Emit CLAP, VST3, VST2 (x64 & Win32), AUv2 (macOS), and Standalone
abd_add_synth_plugin(
    TARGET ABDMCS48SE
    OUTPUT_NAME "ABDMCS48SE"
    ENGINE_LIB abdmcs48se_engine
    WEBUI_DIST_DIR "${MCS_ROOT}/WebUI/dist"
    WEBUI_SOURCE_DIR "${MCS_ROOT}/WebUI"
    BUNDLE_IDENTIFIER "com.abdsynths.abdmcs48se"
    BUNDLE_VERSION "0.1.0"
    VST3_TUID "414244534D4334340000000000000001"
    AU_MANUFACTURER_NAME "ABD Synths"
    AU_MANUFACTURER_CODE "ABDS"
    AU_SUBTYPE_CODE "MC48"
)

set(MCS_ROM_BANK_SIDECAR "${MCS_ROOT}/Roland_D50.abdbank")
if(NOT EXISTS "${MCS_ROM_BANK_SIDECAR}")
    set(MCS_ROM_BANK_SIDECAR "${MCS_ROOT}/Tests/fixtures/Roland_D50.abdbank")
endif()
if(EXISTS "${MCS_ROM_BANK_SIDECAR}")
    foreach(_tgt IN ITEMS ABDMCS48SE_Standalone ABDMCS48SE_VST3 ABDMCS48SE_CLAP)
        if(TARGET ${_tgt})
            add_custom_command(TARGET ${_tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${_tgt}>/FactoryBanks/ABDMCS48SE"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MCS_ROM_BANK_SIDECAR}" "$<TARGET_FILE_DIR:${_tgt}>/FactoryBanks/ABDMCS48SE/Roland_D50.abdbank"
                COMMENT "Staging Roland_D50.abdbank sidecar seed next to ${_tgt}"
            )
        endif()
    endforeach()
endif()

if(WIN32 AND TARGET ABDMCS48SE_Standalone AND EXISTS "${MCS_ROOT}/Assets/icons/abdmcs48se.rc")
    target_sources(ABDMCS48SE_Standalone PRIVATE "${MCS_ROOT}/Assets/icons/abdmcs48se.rc")
endif()

# Los directorios de archivo y PDB de CLAP, VST3 y VST2 los fija
# abd_add_synth_plugin en ABDShared/Code/PluginWrapper/PluginWrapper.cmake, para
# que el enlace en paralelo valga en todos los sintes.
