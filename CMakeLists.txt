cmake_minimum_required(VERSION 3.22)

project(ABDMCS48SE
    VERSION 0.1.0
    DESCRIPTION "Headless MCS-48 core for sound machines"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Solo para MSVC: registrar las versiones de toolset con las que se compila
# permite al generador de Visual Studio construir una identificacion
# coherente sin lanzar cl.exe en la primera configuracion. En otros
# compiladores estas variables no significan nada.
if(MSVC)
    set(CMAKE_CXX_CL_19_38_VERSION "19.38.33807")
    set(CMAKE_CXX_CL_14_36_VERSION "14.36.32526")
endif()

# Nada de CMAKE_CXX_COMPILER_FORCED: en Linux y macOS la deteccion normal del
# compilador (y sus pruebas de ABI) tiene que ejecutarse.
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        # Modo x86 de 32 bits: deshabilitar SSE2 (/arch:IA32) para compatibilidad con CPUs embebidas legacy (AMD Geode LX / V-Machine)
        option(BDMCS48SE_TARGET_IA32 "Desactivar extensiones SSE2 para compatibilidad con V-Machine" ON)
        if(BDMCS48SE_TARGET_IA32)
            add_compile_options(/arch:IA32)
        endif()
    endif()
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

option(ABDMCS48SE_BUILD_TESTS "Build the unit tests" ON)
option(ABDMCS48SE_BUILD_CLI "Build the reference command line host" ON)
option(ABDMCS48SE_BUILD_BENCHMARKS "Build the processBlock benchmark" ON)
option(ABDMCS48SE_BUILD_WASM "Build the browser (WebAssembly) frontend" OFF)

# ---------------------------------------------------------------------------
# core: headless, without external dependencies (neither JUCE, nor JSON, nor
# filesystem). Implemented as an interface library whose sources are compiled
# by the libraries that link it.
# ---------------------------------------------------------------------------
set(MCS48_SHARED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code/SynthEngines/Mcs48")
add_library(bdmcs48_core INTERFACE)
target_include_directories(bdmcs48_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/source
    ${MCS48_SHARED_DIR})
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code/SynthCore/EngineTypes.h")
    target_include_directories(bdmcs48_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code")
endif()
target_compile_features(bdmcs48_core INTERFACE cxx_std_20)

add_library(bdmcs48_core_impl STATIC
    ${MCS48_SHARED_DIR}/core/ProgramMemory.cpp
    ${MCS48_SHARED_DIR}/core/Mcs48Cpu.cpp
    ${MCS48_SHARED_DIR}/core/Mcs48CpuState.cpp
    ${MCS48_SHARED_DIR}/core/Mcs48CpuExecShared.cpp
    ${MCS48_SHARED_DIR}/core/Mcs48CpuExecLow.cpp
    ${MCS48_SHARED_DIR}/core/Mcs48CpuExecHigh.cpp
    ${MCS48_SHARED_DIR}/core/CoreClock.cpp
    ${MCS48_SHARED_DIR}/core/Mcs48Timer.cpp
    ${MCS48_SHARED_DIR}/core/MachineExchange.cpp
    ${MCS48_SHARED_DIR}/core/Diagnostics.cpp
    ${MCS48_SHARED_DIR}/core/OpcodeNames.cpp
    ${MCS48_SHARED_DIR}/core/MachineProfile.cpp)
target_link_libraries(bdmcs48_core_impl PUBLIC bdmcs48_core)

# ---------------------------------------------------------------------------
# firmware: firmware package (manifest, JSON, SHA-256). Lives OUTSIDE the core
# because the core must not depend on the package format.
# ---------------------------------------------------------------------------
add_library(bdmcs48_firmware STATIC
    ${MCS48_SHARED_DIR}/firmware/Json.cpp
    ${MCS48_SHARED_DIR}/firmware/JsonParser.cpp
    ${MCS48_SHARED_DIR}/firmware/JsonScanner.cpp
    ${MCS48_SHARED_DIR}/firmware/Sha256.cpp
    ${MCS48_SHARED_DIR}/firmware/FirmwarePackage.cpp
    ${MCS48_SHARED_DIR}/firmware/FirmwareValidation.cpp
    ${MCS48_SHARED_DIR}/firmware/PackageLoader.cpp
    source/firmware/demo/DemoFirmware.cpp
    ${MCS48_SHARED_DIR}/firmware/demo/MonoVoiceFirmware.cpp
    ${MCS48_SHARED_DIR}/firmware/demo/EnhancedMonoVoiceFirmware.cpp
    source/firmware/demo/MarioBrosFirmware.cpp
    source/firmware/demo/DiagnosticFirmware.cpp
    source/firmware/demo/WavetablePercussionFirmware.cpp
    source/firmware/demo/WavetablePercussionBank.cpp)
target_link_libraries(bdmcs48_firmware PUBLIC bdmcs48_core)

# ---------------------------------------------------------------------------
# machines: sound machine profiles (adapters over the core)
# ---------------------------------------------------------------------------
add_library(bdmcs48_machines STATIC
    ${MCS48_SHARED_DIR}/machines/GenericMcs48Machine.cpp
    ${MCS48_SHARED_DIR}/machines/MachineFactory.cpp)
target_link_libraries(bdmcs48_machines PUBLIC bdmcs48_core bdmcs48_core_impl bdmcs48_firmware)

# ---------------------------------------------------------------------------
# instrument: voz monofonica MIDI -> maquina. Sin JUCE: el motor puro es el
# unico dueno del audio, y cada frontend (CLAP, WASM, consola) solo lo llama.
# ---------------------------------------------------------------------------
add_library(bdmcs48_instrument STATIC
    ${MCS48_SHARED_DIR}/instrument/MonoVoice.cpp
    ${MCS48_SHARED_DIR}/instrument/MonoVoiceExpression.cpp
    ${MCS48_SHARED_DIR}/instrument/CommandMatrix.cpp)
target_link_libraries(bdmcs48_instrument PUBLIC bdmcs48_core)

# Nucleo completo del instrumento en C++20 puro (0 JUCE)
add_library(abdmcs48se_core_pure STATIC
    source/instrument/SynthEngineCore.cpp
    source/instrument/SynthEngineCoreRender.cpp)
target_link_libraries(abdmcs48se_core_pure PUBLIC
    bdmcs48_host bdmcs48_instrument bdmcs48_machines bdmcs48_firmware)
target_include_directories(abdmcs48se_core_pure PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/source)

# ---------------------------------------------------------------------------
# host: headless reference host + diagnostic protocol
# ---------------------------------------------------------------------------
add_library(bdmcs48_host STATIC
    source/host/MachineHost.cpp
    source/host/DiagnosticsProtocol.cpp)
# El servidor HTTP no existe en el navegador: en WASM solo se compila el host
# de maquina. Los sockets de Emscripten no aportan nada al motor.
if(NOT EMSCRIPTEN)
    target_sources(bdmcs48_host PRIVATE
        source/host/HttpServer.cpp
        source/host/HttpStatic.cpp
        source/host/HttpClient.cpp)
endif()
target_link_libraries(bdmcs48_host PRIVATE bdmcs48_machines bdmcs48_core_impl)
if(WIN32)
    # HttpServer habla con winsock2 directamente: sin ws2_32 el enlace falla
    # con los __imp_socket/__imp_select sin resolver.
    target_link_libraries(bdmcs48_host PUBLIC ws2_32)
endif()

if(ABDMCS48SE_BUILD_CLI)
    add_executable(bdmcs48se
        source/cli/main.cpp
        source/cli/CliOptions.cpp
        source/cli/CliDemoCommands.cpp
        source/cli/CliRenderCommands.cpp)
    target_link_libraries(bdmcs48se PRIVATE bdmcs48_host bdmcs48_machines)
    target_include_directories(bdmcs48se PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source)

    # The WebView client travels alongside the executable: it is copied to the
    # output directory so the host can serve it without depending on the source
    # tree. El cliente es opcional: sin el, el host sigue sirviendo el
    # diagnostico y `serve --webview <dir>` permite apuntar a otro directorio.
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/source/webview)
        add_custom_command(TARGET bdmcs48se POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    ${CMAKE_CURRENT_SOURCE_DIR}/source/webview
                    $<TARGET_FILE_DIR:bdmcs48se>/webview
            COMMENT "Copying the WebView client next to the executable")
    endif()
endif()

# ---------------------------------------------------------------------------
# wasm: frontend de navegador. Solo con Emscripten:
#   emcmake cmake -S . -B build-wasm -DABDMCS48SE_BUILD_WASM=ON
# ---------------------------------------------------------------------------
if(ABDMCS48SE_BUILD_WASM)
    if(NOT EMSCRIPTEN)
        message(FATAL_ERROR "ABDMCS48SE_BUILD_WASM necesita Emscripten (emcmake).")
    endif()
    add_executable(abdmcs48se_wasm wasm/WasmEngine.cpp)
    target_link_libraries(abdmcs48se_wasm PRIVATE abdmcs48se_core_pure)
    target_include_directories(abdmcs48se_wasm PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source)
    set_target_properties(abdmcs48se_wasm PROPERTIES
        OUTPUT_NAME "abdmcs48se"
        SUFFIX ".js"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/wasm/dist")
    target_link_options(abdmcs48se_wasm PRIVATE
        "-sMODULARIZE=1"
        "-sEXPORT_ES6=1"
        "-sEXPORT_NAME=createAbdmcs48"
        "-sENVIRONMENT=web"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sINITIAL_MEMORY=33554432"
        "-sSTACK_SIZE=1048576"
        "-sEXPORTED_RUNTIME_METHODS=['HEAPF32']"
        "-sEXPORTED_FUNCTIONS=['_malloc','_free']")
endif()

if(ABDMCS48SE_BUILD_TESTS)
    enable_testing()

    # Los adaptadores del plugin usan <choc/text/choc_JSON.h> (ADR-010). Los
    # tests compilan esas fuentes fuera del wrapper, asi que necesitan el
    # include de CHOC directamente.
    set(ABD_CHOC_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/SDKs/choc")

    add_executable(bdmcs48_tests
        tests/TestMain.cpp
        tests/TestProgramMemory.cpp
        tests/TestMcs48Cpu.cpp
        tests/TestMcs48CpuOps.cpp
        tests/TestClockAndQueue.cpp
        tests/TestMachineExchange.cpp
        tests/TestJsonAndSha256.cpp
        tests/TestFirmwarePackage.cpp
        tests/TestMonoVoice.cpp
        tests/TestVoiceModulation.cpp
        tests/TestWheelFrequency.cpp
        tests/TestCommandMatrix.cpp
        tests/TestCommandMatrixPublish.cpp
        tests/TestInstrument.cpp
        tests/TestEndToEnd.cpp
        tests/TestEndToEndHttp.cpp
        tests/TestToyRom.cpp
        tests/TestToyRomDiagnostics.cpp
        tests/TestMcs48Faults.cpp
        tests/TestMcs48Timer.cpp
        tests/TestMcs48TimerOpcodes.cpp
        tests/TestOpcodeCoverage.cpp
        tests/TestOpcodeTable.cpp
        tests/TestDeterminism.cpp
        tests/TestAudioInvariants.cpp
        tests/TestAudioInvariantsDsp.cpp
        tests/TestAudioInvariantsStress.cpp
        tests/TestThreadStress.cpp
        tests/TestFuzzCpu.cpp
        tests/TestJuno6DecodingConformance.cpp
        tests/TestJuno6OpcodesGolden.cpp
        tests/TestWavetablePercussion.cpp
        # Adaptador del puente nativo: las ruedas de la WebUI llegan por aqui.
        source/plugin/Mcs48BridgeCommands.cpp
        source/plugin/Mcs48BridgeStorage.cpp
        source/plugin/Mcs48RomCodecs.cpp
        source/plugin/Mcs48RomListing.cpp
        source/plugin/Mcs48RomPackage.cpp
        source/plugin/Mcs48UiStateJson.cpp
        source/plugin/ABDMcs48PluginAdapter.cpp)
    target_link_libraries(bdmcs48_tests PRIVATE bdmcs48_host bdmcs48_instrument abdmcs48se_core_pure)
    target_include_directories(bdmcs48_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_CURRENT_SOURCE_DIR}/source
        ${ABD_CHOC_INCLUDE_DIR})
    # Los goldens de determinismo viven en el arbol de fuentes, no en el
    # directorio de build: se pasa la ruta para que CTest los encuentre.
    target_compile_definitions(bdmcs48_tests PRIVATE
        BDMCS48SE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    # Auditoria de la tabla de opcodes contra el desensamblador de MAME
    # (docs/mame/mcs48dsm.cpp). Va en CTest para que una divergencia se
    # detecte en CI sin que nadie lance el script a mano. Si docs/mame/ deja
    # de estar en el arbol, la referencia se sustituye con la variable de
    # entorno BDMCS48SE_MAME_DSM (o --reference); sin referencia el test falla
    # con un mensaje explicito en vez de pasar en silencio.
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME opcode_table_audit
            COMMAND Python3::Interpreter
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/juno6_conformance.py --audit)
        set_tests_properties(opcode_table_audit PROPERTIES
            TIMEOUT 60
            LABELS "audit"
            SKIP_RETURN_CODE 125
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    else()
        message(STATUS "Python3 no encontrado: se omite el test opcode_table_audit")
    endif()

    # Con enable_testing() el generador de Visual Studio crea el objetivo
    # RUN_TESTS, que es el que build.bat invoca como `--target run_tests`.
    add_test(NAME bdmcs48_tests COMMAND bdmcs48_tests)
    # Un timeout evita que un fallo de la CPU deje colgada la ejecucion de
    # CTest (la suite tarda menos de un segundo).
    set_tests_properties(bdmcs48_tests PROPERTIES TIMEOUT 120 LABELS "unit")

    # Smoke tests del nucleo puro del instrumento (0 JUCE: Full double y Embedded float32)
    add_executable(ABDMCS48SE_CorePureSmokeTest
        tests/TestSynthEngineCorePure.cpp)
    target_link_libraries(ABDMCS48SE_CorePureSmokeTest PRIVATE abdmcs48se_core_pure)
    add_test(NAME ABDMCS48SE_CorePureSmokeTest COMMAND ABDMCS48SE_CorePureSmokeTest)

    add_executable(ABDMCS48SE_CoreEmbeddedTest
        tests/TestSynthEngineCorePure.cpp
        source/instrument/SynthEngineCore.cpp
        source/instrument/SynthEngineCoreRender.cpp
        ${MCS48_SHARED_DIR}/instrument/MonoVoice.cpp
        ${MCS48_SHARED_DIR}/instrument/MonoVoiceExpression.cpp
        ${MCS48_SHARED_DIR}/instrument/CommandMatrix.cpp)
    target_compile_definitions(ABDMCS48SE_CoreEmbeddedTest PRIVATE
        ABD_EMBEDDED_FLOAT32=1
        ABD_EMBEDDED_STATIC=1)
    target_link_libraries(ABDMCS48SE_CoreEmbeddedTest PRIVATE
        bdmcs48_host bdmcs48_machines bdmcs48_firmware bdmcs48_core_impl)
    target_include_directories(ABDMCS48SE_CoreEmbeddedTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source)
    add_test(NAME ABDMCS48SE_CoreEmbeddedTest COMMAND ABDMCS48SE_CoreEmbeddedTest)

    # Smoke de tiempo real headless: renderiza el motor puro con MIDI y falla
    # si el camino de audio reserva memoria (allocs=0) o si un bloque supera su
    # presupuesto o descarta trabajo (overruns=0). Sustituye al antiguo
    # plugin_smoke de JUCE, que necesitaba un AudioProcessor.
    # Importacion de una ROM real (.bin/.hex) hasta el paquete y la maquina.
    # Sonda headless de las ruedas: usa el mismo motor y el mismo puente que el
    # plugin, sin WebView. Se compila solo si se pide.
    if(ABDMCS48SE_BUILD_WHEEL_PROBE)
        add_executable(abdmcs48se_wheel_probe
            tools/wheel_audio_probe.cpp
            source/plugin/ABDMcs48PluginAdapter.cpp
            source/plugin/Mcs48BridgeCommands.cpp
            source/plugin/Mcs48BridgeStorage.cpp
            source/plugin/Mcs48RomCodecs.cpp
            source/plugin/Mcs48RomListing.cpp
            source/plugin/Mcs48RomPackage.cpp
            source/plugin/Mcs48UiStateJson.cpp)
        target_link_libraries(abdmcs48se_wheel_probe PRIVATE
            bdmcs48_host bdmcs48_instrument abdmcs48se_core_pure)
        target_include_directories(abdmcs48se_wheel_probe PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/source
            ${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code
            ${ABD_CHOC_INCLUDE_DIR})
    endif()

    add_executable(ABDMCS48SE_RomImportSmoke
        tests/TestRomImport.cpp
        source/plugin/Mcs48BridgeCommands.cpp
        source/plugin/Mcs48BridgeStorage.cpp
        source/plugin/Mcs48RomCodecs.cpp
        source/plugin/Mcs48RomListing.cpp
        source/plugin/Mcs48RomPackage.cpp
        source/plugin/Mcs48UiStateJson.cpp)
    target_link_libraries(ABDMCS48SE_RomImportSmoke PRIVATE abdmcs48se_core_pure)
    target_include_directories(ABDMCS48SE_RomImportSmoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/source
        ${ABD_CHOC_INCLUDE_DIR})
    add_test(NAME ABDMCS48SE_RomImportSmoke COMMAND ABDMCS48SE_RomImportSmoke)
    set_tests_properties(ABDMCS48SE_RomImportSmoke PROPERTIES TIMEOUT 120 LABELS "io")

    add_executable(ABDMCS48SE_RtSmoke tests/TestRtSmoke.cpp)
    target_link_libraries(ABDMCS48SE_RtSmoke PRIVATE abdmcs48se_core_pure)
    target_include_directories(ABDMCS48SE_RtSmoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source)
    add_test(NAME ABDMCS48SE_RtSmoke COMMAND ABDMCS48SE_RtSmoke)
    set_tests_properties(ABDMCS48SE_RtSmoke PROPERTIES TIMEOUT 120 LABELS "realtime")
endif()

# ---------------------------------------------------------------------------
# bench: coste de renderBlock por bloque. Sin dependencias externas: mide con
# std::chrono y comprueba un umbral de tiempo real en modo --smoke.
# ---------------------------------------------------------------------------
if(ABDMCS48SE_BUILD_BENCHMARKS)
    add_executable(bdmcs48_bench
        bench/ProcessBlockBenchmark.cpp
        bench/BenchMeasure.cpp
        bench/BenchReport.cpp)
    target_link_libraries(bdmcs48_bench PRIVATE bdmcs48_host bdmcs48_machines bdmcs48_firmware)
    target_include_directories(bdmcs48_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source)

    if(ABDMCS48SE_BUILD_TESTS)
        add_test(NAME process_block_benchmark COMMAND bdmcs48_bench --smoke)
        set_tests_properties(process_block_benchmark PROPERTIES
            TIMEOUT 120 LABELS "benchmark")
    endif()

    add_executable(ABDMCS48SE_DrySmoke
        tests/ABDMCS48SE_DrySmoke.cpp
        source/plugin/ABDMcs48PluginAdapter.cpp
        source/plugin/Mcs48BridgeCommands.cpp
        source/plugin/Mcs48BridgeStorage.cpp
        source/plugin/Mcs48RomCodecs.cpp
        source/plugin/Mcs48RomListing.cpp
        source/plugin/Mcs48RomPackage.cpp
        source/plugin/Mcs48UiStateJson.cpp)
    target_link_libraries(ABDMCS48SE_DrySmoke PRIVATE
        bdmcs48_host bdmcs48_instrument abdmcs48se_core_pure)
    target_include_directories(ABDMCS48SE_DrySmoke PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/source
        ${CMAKE_CURRENT_SOURCE_DIR}/../ABDShared/Code
        ${ABD_CHOC_INCLUDE_DIR})
    add_test(NAME ABDMCS48SE_DrySmoke COMMAND ABDMCS48SE_DrySmoke)
endif()
