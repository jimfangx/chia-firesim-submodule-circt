cmake_minimum_required(VERSION 3.20)
project(goldengate_circt LANGUAGES CXX)

find_package(CIRCT REQUIRED CONFIG)

add_executable(goldengate-circt
  tools/goldengate.cpp
  lib/Support/AnnotationEmission.cpp
  lib/Support/XDCEmission.cpp
  lib/Support/MetasimInterfaceHeader.cpp
  lib/Support/SimulationMasterHeader.cpp
  lib/Support/ClockBridgeHeader.cpp
  lib/Support/ResetPulseHeader.cpp
  lib/Support/LoadMemHeader.cpp
  lib/Support/PeekPokeHeader.cpp
  lib/Support/UARTHeader.cpp
  lib/Support/TSIHeader.cpp
  lib/Support/BlockDevHeader.cpp
  lib/Support/NICHeader.cpp
  lib/Analysis/BridgeClockInfo.cpp
  lib/Support/TracerVHeader.cpp
  lib/Support/CospikeHeader.cpp
  lib/Support/CospikeDriverHeader.cpp
  lib/Support/CospikeValidation.cpp
  lib/Support/FPGAManagedCospikeHeader.cpp
  lib/Transforms/CospikeTokenEngine.cpp
  lib/Transforms/CospikeBoundary.cpp
  lib/Transforms/CospikeStreamQueue.cpp
  lib/Transforms/CospikeEmptyControl.cpp
  lib/Transforms/CospikeControlBinding.cpp
  lib/Transforms/CospikeControlAttachment.cpp
  lib/Transforms/CTCBridge.cpp
  lib/Support/PrintBridgeHeader.cpp
  lib/Support/FPGAManagedPrintHeader.cpp
  lib/Support/FPGAManagedTracerVHeader.cpp
  lib/Support/FPGAManagedWidgetHeaders.cpp
  lib/Support/FPGAManagedInterfaceHeader.cpp
  lib/Support/FPGAManagedDriverHeader.cpp
  lib/Support/RocketDriverHeader.cpp
  lib/Support/CPUManagedStreamHeader.cpp
  lib/Support/FASEDHeader.cpp
  lib/Support/SimulatorRTL.cpp
  lib/Support/TargetUtils.cpp
  lib/Analysis/ChannelAnalysis.cpp
  lib/Analysis/BridgeAnalysis.cpp
  lib/Analysis/AutoCounterAnalysis.cpp
  lib/Analysis/AutoILAAnalysis.cpp
  lib/Analysis/ChannelClockInfo.cpp
  lib/Analysis/HierarchyAnalysis.cpp
  lib/Analysis/ModelAnalysis.cpp
  lib/Analysis/FAMEPortAnalysis.cpp
  lib/Analysis/FAMEOutputSelection.cpp
  lib/Analysis/FAMEChannelClockDomains.cpp
  lib/Analysis/CombDependencyAnalysis.cpp
  lib/Analysis/ExternalModuleDependencies.cpp
  lib/Transforms/FAMEOutputValid.cpp
  lib/Transforms/FAMEDefaults.cpp
  lib/Transforms/FindDefaultClocks.cpp
  lib/Transforms/PromotePassthroughConnections.cpp
  lib/Transforms/ExtractModel.cpp
  lib/Transforms/DeduplicateModels.cpp
  lib/Transforms/WrapTop.cpp
  lib/Transforms/LabelSRAMModels.cpp
  lib/Transforms/SRAMModelChannels.cpp
  lib/Transforms/RAMModelAdapter.cpp
  lib/Transforms/AsyncRAMModel.cpp
  lib/Transforms/LowerTypes.cpp
  lib/Transforms/AutoCounterResetGate.cpp
  lib/Transforms/AutoCounterPrintfValues.cpp
  lib/Transforms/AutoCounterSynthesis.cpp
  lib/Transforms/AssertionSynthesis.cpp
  lib/Transforms/AutoCounterPipeline.cpp
  lib/Transforms/AutoCounterControl.cpp
  lib/Transforms/InstrumentationControl.cpp
  lib/Transforms/PrintStubs.cpp
  lib/Transforms/PrintWiring.cpp
  lib/Transforms/PrintBridgePayload.cpp
  lib/Transforms/PrintBridgeTokenStage.cpp
  lib/Transforms/PrintBridgeControl.cpp
  lib/Transforms/PrintBridgeConfig.cpp
  lib/Transforms/PrintBridgeStream.cpp
  lib/Transforms/PrintBridgeHost.cpp
  lib/Transforms/PrintBridgeMMIO.cpp
  lib/Transforms/ControlCatalog.cpp
  lib/Transforms/PrintBridgeBinding.cpp
  lib/Transforms/PrintBridgeTracerV.cpp
  lib/Transforms/AutoILAWiring.cpp
  lib/Transforms/GlobalResetWiring.cpp
  lib/Analysis/PrintClockSources.cpp
  lib/Transforms/CoerceAsyncToSyncReset.cpp
  lib/Transforms/LabelMultiThreadedInstances.cpp
  lib/Transforms/FAME5ThreadedState.cpp
  lib/Transforms/FAME5Models.cpp
  lib/Transforms/FAMEModelControls.cpp
  lib/Transforms/FAMEModelGraph.cpp
  lib/Transforms/AutoCounterBridgeBinding.cpp
  lib/Transforms/AutoCounterBridge.cpp
  lib/Transforms/AssertionBridge.cpp
  lib/Transforms/AssertionBridgeBinding.cpp
  lib/Transforms/TriggerWiring.cpp
  lib/Transforms/ChannelExcision.cpp
  lib/Transforms/InferModelPorts.cpp
  lib/Transforms/FAMEInputReady.cpp
  lib/Transforms/FAMEFinishing.cpp
  lib/Transforms/FAMEHostControl.cpp
  lib/Transforms/FAMEInputChannel.cpp
  lib/Transforms/FAMEHubClockChannel.cpp
  lib/Transforms/FAMEHubClockControls.cpp
  lib/Transforms/FAMEAnnotations.cpp
  lib/Transforms/RemainingFanout.cpp
  lib/Transforms/FAMEOutputChannel.cpp
  lib/Transforms/FAMEPipeChannel.cpp
  lib/Transforms/FAMEReadyValidChannel.cpp
  lib/Transforms/FAMEClockChannel.cpp
  lib/Transforms/SingleClockBridge.cpp
  lib/Transforms/RationalClockTokenGenerator.cpp
  lib/Transforms/ClockBridgeControl.cpp
  lib/Transforms/ControlErrorSlave.cpp
  lib/Transforms/ControlAddressDecode.cpp
  lib/Transforms/ControlWriteRoute.cpp
  lib/Transforms/ControlWriteDispatch.cpp
  lib/Transforms/ControlWidgetWrites.cpp
  lib/Transforms/ControlReadDispatch.cpp
  lib/Transforms/ControlReadTracker.cpp
  lib/Transforms/ControlTransactionTracker.cpp
  lib/Transforms/ControlWriteTracker.cpp
  lib/Transforms/SimulationMaster.cpp
  lib/Transforms/SimulationMasterControl.cpp
  lib/Transforms/BlockDevWriteLatency.cpp
  lib/Transforms/BlockDevReadLatency.cpp
  lib/Transforms/FASEDTokenEngine.cpp
  lib/Transforms/FASEDHostOutstanding.cpp
  lib/Transforms/FASEDIngressIssue.cpp
  lib/Transforms/FASEDHostMemory.cpp lib/Transforms/FASEDHostWidthAdapter.cpp
  lib/Transforms/FASEDAddressTranslation.cpp
  lib/Transforms/FASEDReadDeinterleaver.cpp
  lib/Transforms/FASEDHostMemoryBuffer.cpp
  lib/Transforms/HostMemoryWriteArbiter.cpp
  lib/Transforms/HostMemoryWriteResponses.cpp
  lib/Transforms/HostMemoryReadArbiter.cpp
  lib/Transforms/HostMemoryReadResponses.cpp
  lib/Transforms/HostMemoryOutputBuffer.cpp
  lib/Transforms/HostMemoryPort.cpp
  lib/Transforms/HostMemoryCrossbar.cpp
  lib/Transforms/HostMemoryCrossbarAttachment.cpp
  lib/Transforms/CPUStreamPort.cpp
  lib/Transforms/FPGAManagedTopShell.cpp
  lib/Transforms/VitisShim.cpp
  lib/Transforms/VitisSimulator.cpp
  lib/Transforms/FPGATopShell.cpp
  lib/Transforms/F1Shim.cpp
  lib/Transforms/XilinxHostSpecialization.cpp
  lib/Transforms/FASEDIngressDeadlock.cpp
  lib/Transforms/FASEDReadBuffer.cpp
  lib/Transforms/FASEDReadScheduler.cpp
  lib/Transforms/FASEDWriteEgress.cpp
  lib/Transforms/FASEDResponseReleaser.cpp
  lib/Transforms/FASEDTimingCycle.cpp
  lib/Transforms/FASEDBankStateTracker.cpp
  lib/Transforms/FASEDRankStateTracker.cpp
  lib/Transforms/FASEDRefreshUnit.cpp
  lib/Transforms/FASEDCollapsingBuffer.cpp
  lib/Transforms/FASEDFRFCFSCommandScheduler.cpp
  lib/Transforms/FASEDDRAMBackend.cpp
  lib/Transforms/FASEDUnifiedTransactionScheduler.cpp
  lib/Transforms/FASEDFRFCFSController.cpp
  lib/Transforms/FASEDLLCMetadata.cpp
  lib/Transforms/FASEDLLCMSHRTable.cpp
  lib/Transforms/FASEDLLCModel.cpp
  lib/Transforms/FASEDBankedLLCModel.cpp
  lib/Transforms/FASEDAXI4Releaser.cpp
  lib/Transforms/FASEDTimingMonitor.cpp
  lib/Transforms/FASEDFRFCFSTimingModel.cpp
  lib/Transforms/FASEDLatencyPipeTimingModel.cpp
  lib/Transforms/FASEDFRFCFSBridge.cpp
  lib/Transforms/FASEDFRFCFSMMIO.cpp
  lib/Transforms/FASEDFRFCFSBridgeMMIO.cpp
  lib/Transforms/FASEDReadLatency.cpp
  lib/Transforms/FASEDWriteLatency.cpp
  lib/Transforms/FASEDTimingAWQueue.cpp
  lib/Transforms/FASEDWritePairing.cpp
  lib/Transforms/FASEDWriteRetirement.cpp
  lib/Transforms/FASEDWriteAdmission.cpp
  lib/Transforms/FASEDStatistics.cpp
  lib/Transforms/FASEDHistograms.cpp
  lib/Transforms/FASEDMMIOBank.cpp
  lib/Transforms/FASEDResponseErrors.cpp
  lib/Transforms/FASEDFunctionalModelRegister.cpp
  lib/Transforms/FASEDLatencyRegisters.cpp
  lib/Transforms/FASEDRequestLimits.cpp
  lib/Transforms/FASEDControlBanks.cpp
  lib/Transforms/FASEDReadAdmission.cpp
  lib/Transforms/FASEDIngressOrder.cpp
  lib/Transforms/FASEDIngressCredits.cpp
  lib/Transforms/FASEDIngressARQueue.cpp
  lib/Transforms/FASEDIngressWQueue.cpp
  lib/Transforms/FASEDIngressAWQueue.cpp
  lib/Transforms/BlockDevResponseScheduler.cpp
  lib/Transforms/BlockDevTokenEngine.cpp
  lib/Transforms/BlockDevInstances.cpp
  lib/Transforms/BlockDevRequestQueue.cpp
  lib/Transforms/BlockDevDataQueue.cpp
  lib/Transforms/BlockDevReadResponseQueue.cpp
  lib/Transforms/BlockDevMMIOBank.cpp
  lib/Transforms/BlockDevWriteAckQueue.cpp
  lib/Transforms/TSITokenEngine.cpp
  lib/Transforms/DMIBridge.cpp
  lib/Transforms/TSIWordQueues.cpp
  lib/Transforms/NICTokenQueues.cpp
  lib/Transforms/NICPacketAdapters.cpp
  lib/Transforms/NICCPUStreamQueues.cpp
  lib/Transforms/NICMMIOBank.cpp
  lib/Transforms/NICLoopbackControl.cpp
  lib/Transforms/TSIMMIOBank.cpp
  lib/Transforms/ControlReadArbiter.cpp
  lib/Transforms/ControlWriteArbiter.cpp
  lib/Transforms/ResetPulseBridge.cpp
  lib/Transforms/GroundTestBridge.cpp
  lib/Transforms/UARTSerialEngine.cpp
  lib/Transforms/UARTByteQueues.cpp
  lib/Transforms/UARTMMIOBank.cpp
  lib/Transforms/PeekPokeCycleEngine.cpp
  lib/Transforms/PeekPokeMMIOBank.cpp
  lib/Transforms/TracerVTokenEngine.cpp
  lib/Transforms/TracerVTriggerConfig.cpp
  lib/Transforms/CPUStreamQueue.cpp
  lib/Transforms/FPGAManagedStream.cpp
  lib/Transforms/FPGAManagedStreamEngine.cpp
  lib/Transforms/FPGAManagedStreamFabric.cpp
  lib/Transforms/FPGAManagedBridgeCatalog.cpp
  lib/Transforms/FPGAManagedControl.cpp
  lib/Transforms/FPGAManagedControlRouter.cpp
  lib/Transforms/FPGAManagedControlRouting.cpp
  lib/Transforms/TracerVStreamQueue.cpp
  lib/Transforms/CPUStreamRead.cpp
  lib/Transforms/CPUStreamCountBank.cpp
  lib/Transforms/EmptyCPUStreamWrite.cpp
  lib/Transforms/CPUStreamWrite.cpp
  lib/Transforms/CPUStreamWriteBuffer.cpp
  lib/Transforms/CPUStreamReadBuffer.cpp
  lib/Transforms/CPUStreamResponseBuffer.cpp
  lib/Transforms/CPUStreamWriteResponseBuffer.cpp
  lib/Transforms/LoadMemWriter.cpp
  lib/Transforms/LoadMemRequests.cpp
  lib/Transforms/LoadMemWriteMMIO.cpp
  lib/Transforms/LoadMemWriteData.cpp
  lib/Transforms/LoadMemReadRequests.cpp
  lib/Transforms/LoadMemReadData.cpp
  lib/Transforms/FAMEFiredState.cpp)
target_compile_features(goldengate-circt PRIVATE cxx_std_17)
target_compile_options(goldengate-circt PRIVATE -fno-rtti)
target_include_directories(goldengate-circt PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
# Share common CIRCT/MLIR header parsing within the compiler build. CMake's
# standard CMAKE_DISABLE_PRECOMPILE_HEADERS option remains available.
target_precompile_headers(goldengate-circt PRIVATE
  <circt/Dialect/FIRRTL/FIRRTLOps.h>
  <mlir/IR/Builders.h>
  <mlir/IR/BuiltinOps.h>
  <llvm/Support/raw_ostream.h>)
target_link_libraries(goldengate-circt PRIVATE
  CIRCTImportFIRFile CIRCTExportFIRRTL CIRCTFirtool CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTOM CIRCTSupport
  MLIRIR MLIRSupport LLVMSupport)

include(CTest)
if(BUILD_TESTING)
  add_test(NAME goldengate-debug-snapshot-policy
    COMMAND ${CMAKE_COMMAND}
      -DCOMPILER=$<TARGET_FILE:goldengate-circt>
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/debug-snapshot-policy
      -P ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/DebugSnapshotPolicyTest.cmake)
endif()
if(BUILD_TESTING)
  add_test(NAME goldengate-annotation-null-round-trip
    COMMAND ${CMAKE_COMMAND}
      -DCOMPILER=$<TARGET_FILE:goldengate-circt>
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/annotation-null-round-trip
      -P ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/AnnotationNullRoundTripTest.cmake)
endif()
if(BUILD_TESTING)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME goldengate-fame-boundary-routes
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/CompareFAMEBoundaryRoutesTest.py)
    add_test(NAME goldengate-compile-contract-provenance
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/CompileContractProvenanceTest.py)
    add_test(NAME goldengate-native-chirrtl-annotations
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/NativeCHIRRTLAnnotationsTest.py
        $<TARGET_FILE:goldengate-circt>)
    add_test(NAME goldengate-firesim-compiler-selection
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/FireSimCompilerSelectionTest.py)
    add_test(NAME goldengate-firesim-bootstrap-overlap
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/FireSimBootstrapOverlapTest.py)
    add_test(NAME goldengate-driver-parallelism
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/DriverParallelismTest.py)
    add_test(NAME goldengate-enabled-autocounter-printf-cli
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/EnabledAutoCounterPrintfCLI.py
        $<TARGET_FILE:goldengate-circt>
        ${CMAKE_CURRENT_BINARY_DIR}/enabled-autocounter-printf-cli)
    add_test(NAME goldengate-enabled-autocounter-printf-f2-cli
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/EnabledAutoCounterPrintfCLI.py
        $<TARGET_FILE:goldengate-circt>
        ${CMAKE_CURRENT_BINARY_DIR}/enabled-autocounter-printf-f2-cli
        --platform-config BaseF2Config)
  endif()
  add_test(NAME goldengate-f2-compiler-config
    COMMAND ${CMAKE_COMMAND}
      -DCOMPILER=$<TARGET_FILE:goldengate-circt>
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/f2-compiler-config-test
      -P ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/F2CompilerConfigTest.cmake)
  add_test(NAME goldengate-baseline-sram-config
    COMMAND ${CMAKE_COMMAND}
      -DCOMPILER=$<TARGET_FILE:goldengate-circt>
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/baseline-sram-config-test
      -P ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/BaselineSRAMConfigTest.cmake)
  if(Python3_Interpreter_FOUND)
    add_test(NAME goldengate-single-model-donttouch
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/SingleModelDontTouchTest.py
        --compiler $<TARGET_FILE:goldengate-circt>
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/single-model-donttouch)
  endif()
endif()
if(BUILD_TESTING)
  add_executable(goldengate-bridge-promotion-test
    test/Analysis/BridgePromotionTest.cpp lib/Analysis/BridgeAnalysis.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-bridge-promotion-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-bridge-promotion-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-bridge-promotion-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-bridge-promotion-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-bridge-promotion COMMAND goldengate-bridge-promotion-test)
  add_executable(goldengate-async-ram-model-test
    test/Transforms/AsyncRAMModelTest.cpp lib/Transforms/AsyncRAMModel.cpp)
  target_compile_features(goldengate-async-ram-model-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-async-ram-model-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-async-ram-model-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-async-ram-model-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-async-ram-model COMMAND goldengate-async-ram-model-test)
  add_executable(goldengate-ram-model-adapter-test
    test/Transforms/RAMModelAdapterTest.cpp lib/Transforms/RAMModelAdapter.cpp
    lib/Transforms/AsyncRAMModel.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-ram-model-adapter-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-ram-model-adapter-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-ram-model-adapter-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-ram-model-adapter-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-ram-model-adapter COMMAND goldengate-ram-model-adapter-test)
  add_executable(goldengate-promote-passthrough-test
    test/Transforms/PromotePassthroughConnectionsTest.cpp
    lib/Transforms/PromotePassthroughConnections.cpp)
  target_compile_features(goldengate-promote-passthrough-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-promote-passthrough-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-promote-passthrough-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-promote-passthrough-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-promote-passthrough COMMAND goldengate-promote-passthrough-test)
  add_executable(goldengate-find-default-clocks-test
    test/Transforms/FindDefaultClocksTest.cpp
    lib/Transforms/FindDefaultClocks.cpp)
  target_compile_features(goldengate-find-default-clocks-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-find-default-clocks-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-find-default-clocks-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-find-default-clocks-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-find-default-clocks COMMAND goldengate-find-default-clocks-test)
  add_executable(goldengate-channel-excision-fanout-test
    test/Transforms/ChannelExcisionFanoutTest.cpp
    lib/Transforms/ChannelExcision.cpp lib/Transforms/InferModelPorts.cpp
    lib/Analysis/HierarchyAnalysis.cpp lib/Analysis/ChannelAnalysis.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-channel-excision-fanout-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-channel-excision-fanout-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-channel-excision-fanout-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-channel-excision-fanout-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-channel-excision-fanout COMMAND goldengate-channel-excision-fanout-test)


  add_test(NAME goldengate-sram-model-channels COMMAND ${CMAKE_COMMAND}
    -DCOMPILER=$<TARGET_FILE:goldengate-circt>
    -DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/sram-model-channels
    -P ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/SRAMModelChannels.cmake)
endif()
if(BUILD_TESTING)
  add_executable(goldengate-extract-model-test
    test/Transforms/ExtractModelTest.cpp lib/Transforms/ExtractModel.cpp)
  target_compile_features(goldengate-extract-model-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-extract-model-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-extract-model-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-extract-model-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-extract-model COMMAND goldengate-extract-model-test)
  add_executable(goldengate-deduplicate-models-test
    test/Transforms/DeduplicateModelsTest.cpp lib/Transforms/DeduplicateModels.cpp)
  target_compile_features(goldengate-deduplicate-models-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-deduplicate-models-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-deduplicate-models-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-deduplicate-models-test PRIVATE
    CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-deduplicate-models COMMAND goldengate-deduplicate-models-test)
  add_executable(goldengate-label-sram-models-test
    test/Transforms/LabelSRAMModelsTest.cpp lib/Transforms/LabelSRAMModels.cpp)
  target_compile_features(goldengate-label-sram-models-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-label-sram-models-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-label-sram-models-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-label-sram-models-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-label-sram-models COMMAND goldengate-label-sram-models-test)
  add_executable(goldengate-comb-dependency-test
    test/Analysis/CombDependencyAnalysisTest.cpp
    lib/Analysis/CombDependencyAnalysis.cpp lib/Transforms/LowerTypes.cpp
    lib/Transforms/FAMEOutputValid.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-comb-dependency-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-comb-dependency-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-comb-dependency-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-comb-dependency-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-comb-dependency COMMAND goldengate-comb-dependency-test)
  add_executable(goldengate-external-dependency-test
    test/Analysis/ExternalModuleDependenciesTest.cpp
    lib/Analysis/ExternalModuleDependencies.cpp lib/Analysis/CombDependencyAnalysis.cpp)
  target_compile_features(goldengate-external-dependency-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-external-dependency-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-external-dependency-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-external-dependency-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-external-dependency
    COMMAND goldengate-external-dependency-test ${CMAKE_CURRENT_BINARY_DIR}/external-dependency)
  add_executable(goldengate-trigger-wiring-test
    test/Transforms/TriggerWiringTest.cpp lib/Transforms/TriggerWiring.cpp
    lib/Transforms/LowerTypes.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-trigger-wiring-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-trigger-wiring-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-trigger-wiring-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-trigger-wiring-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-trigger-wiring COMMAND goldengate-trigger-wiring-test)
  add_executable(goldengate-global-reset-wiring-test
    test/Transforms/GlobalResetWiringTest.cpp lib/Transforms/GlobalResetWiring.cpp
    lib/Transforms/LowerTypes.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-global-reset-wiring-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-global-reset-wiring-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-global-reset-wiring-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-global-reset-wiring-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-global-reset-wiring COMMAND goldengate-global-reset-wiring-test)
  add_executable(goldengate-host-clock-wiring-test
    test/Transforms/HostClockWiringTest.cpp lib/Transforms/GlobalResetWiring.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-host-clock-wiring-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-clock-wiring-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-clock-wiring-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-clock-wiring-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-clock-wiring COMMAND goldengate-host-clock-wiring-test)
  add_executable(goldengate-print-wiring-test
    test/Transforms/PrintWiringTest.cpp lib/Transforms/PrintWiring.cpp
    lib/Analysis/PrintClockSources.cpp lib/Analysis/ChannelClockInfo.cpp
    lib/Transforms/GlobalResetWiring.cpp
    lib/Transforms/PrintStubs.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-print-wiring-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-wiring-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-wiring-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-wiring-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-wiring COMMAND goldengate-print-wiring-test)
  add_executable(goldengate-print-payload-test
    test/Transforms/PrintBridgePayloadTest.cpp lib/Transforms/PrintBridgePayload.cpp)
  target_compile_features(goldengate-print-payload-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-payload-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-payload-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-payload-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-payload COMMAND goldengate-print-payload-test)
  add_executable(goldengate-print-token-stage-test
    test/Transforms/PrintBridgeTokenStageTest.cpp
    lib/Transforms/PrintBridgePayload.cpp lib/Transforms/PrintBridgeTokenStage.cpp)
  target_compile_features(goldengate-print-token-stage-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-token-stage-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-token-stage-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-token-stage-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-token-stage COMMAND goldengate-print-token-stage-test)
  add_executable(goldengate-print-control-test
    test/Transforms/PrintBridgeControlTest.cpp
    lib/Transforms/PrintBridgePayload.cpp lib/Transforms/PrintBridgeTokenStage.cpp
    lib/Transforms/PrintBridgeControl.cpp)
  target_compile_features(goldengate-print-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-control-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-control COMMAND goldengate-print-control-test)
  add_executable(goldengate-print-config-test
    test/Transforms/PrintBridgeConfigTest.cpp
    lib/Transforms/PrintBridgePayload.cpp lib/Transforms/PrintBridgeTokenStage.cpp
    lib/Transforms/PrintBridgeControl.cpp lib/Transforms/PrintBridgeConfig.cpp)
  target_compile_features(goldengate-print-config-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-config-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-config-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-config-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-config COMMAND goldengate-print-config-test)
  add_executable(goldengate-print-stream-test
    test/Transforms/PrintBridgeStreamTest.cpp
    lib/Transforms/PrintBridgePayload.cpp lib/Transforms/PrintBridgeTokenStage.cpp
    lib/Transforms/PrintBridgeControl.cpp lib/Transforms/PrintBridgeStream.cpp)
  target_compile_features(goldengate-print-stream-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-stream-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-stream-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-stream-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-stream COMMAND goldengate-print-stream-test)
  add_executable(goldengate-print-host-test
    test/Transforms/PrintBridgeHostTest.cpp
    lib/Transforms/PrintBridgePayload.cpp
    lib/Transforms/PrintBridgeTokenStage.cpp
    lib/Transforms/PrintBridgeControl.cpp
    lib/Transforms/PrintBridgeStream.cpp
    lib/Transforms/PrintBridgeConfig.cpp
    lib/Transforms/PrintBridgeHost.cpp
    lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-print-host-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-host-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-host-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-host-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-host COMMAND goldengate-print-host-test)
  add_executable(goldengate-print-binding-test
    test/Transforms/PrintBridgeBindingTest.cpp
    lib/Support/RocketDriverHeader.cpp
    lib/Support/AnnotationEmission.cpp
    lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/SimulationMasterHeader.cpp
    lib/Support/ClockBridgeHeader.cpp
    lib/Support/ResetPulseHeader.cpp
    lib/Support/LoadMemHeader.cpp
    lib/Support/PeekPokeHeader.cpp
    lib/Support/UARTHeader.cpp
    lib/Support/TSIHeader.cpp
    lib/Support/BlockDevHeader.cpp
    lib/Support/NICHeader.cpp
    lib/Analysis/BridgeClockInfo.cpp
    lib/Support/TracerVHeader.cpp
    lib/Transforms/FASEDFRFCFSMMIO.cpp
    lib/Support/FASEDHeader.cpp
    lib/Support/PrintBridgeHeader.cpp
    lib/Support/CPUManagedStreamHeader.cpp
    lib/Transforms/PrintBridgePayload.cpp
    lib/Transforms/PrintBridgeTokenStage.cpp
    lib/Transforms/PrintBridgeControl.cpp
    lib/Transforms/PrintBridgeStream.cpp
    lib/Transforms/PrintBridgeConfig.cpp
    lib/Transforms/PrintBridgeHost.cpp
    lib/Transforms/PrintBridgeMMIO.cpp
    lib/Transforms/ControlCatalog.cpp
    lib/Transforms/PrintBridgeBinding.cpp
    lib/Transforms/PrintBridgeTracerV.cpp
    lib/Transforms/TracerVTokenEngine.cpp
    lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Support/TargetUtils.cpp
    lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/ControlErrorSlave.cpp
    lib/Transforms/ControlWriteRoute.cpp
    lib/Transforms/ControlWriteDispatch.cpp
    lib/Transforms/ControlWidgetWrites.cpp
    lib/Transforms/ControlReadDispatch.cpp
    lib/Transforms/ControlTransactionTracker.cpp
    lib/Transforms/ControlReadTracker.cpp
    lib/Transforms/ControlReadArbiter.cpp
    lib/Transforms/ControlWriteArbiter.cpp
    lib/Transforms/ControlWriteTracker.cpp
    lib/Transforms/BlockDevTokenEngine.cpp
  lib/Transforms/BlockDevInstances.cpp
    lib/Transforms/BlockDevRequestQueue.cpp
    lib/Transforms/BlockDevDataQueue.cpp
    lib/Transforms/BlockDevReadResponseQueue.cpp
    lib/Transforms/BlockDevWriteAckQueue.cpp
    lib/Transforms/BlockDevMMIOBank.cpp
    lib/Transforms/BlockDevWriteLatency.cpp
    lib/Transforms/BlockDevReadLatency.cpp
    lib/Transforms/BlockDevResponseScheduler.cpp
    lib/Transforms/FASEDTokenEngine.cpp
    lib/Transforms/FASEDHostOutstanding.cpp
    lib/Transforms/FASEDIngressAWQueue.cpp
    lib/Transforms/FASEDIngressWQueue.cpp
    lib/Transforms/FASEDIngressARQueue.cpp
    lib/Transforms/FASEDIngressCredits.cpp
    lib/Transforms/FASEDIngressOrder.cpp
    lib/Transforms/FASEDIngressIssue.cpp
    lib/Transforms/FASEDReadBuffer.cpp
    lib/Transforms/FASEDReadScheduler.cpp
    lib/Transforms/FASEDWriteEgress.cpp
    lib/Transforms/FASEDResponseReleaser.cpp
    lib/Transforms/FASEDTimingCycle.cpp
    lib/Transforms/FASEDReadLatency.cpp
    lib/Transforms/FASEDWriteLatency.cpp
    lib/Transforms/FASEDTimingAWQueue.cpp
    lib/Transforms/FASEDWritePairing.cpp
    lib/Transforms/FASEDWriteRetirement.cpp
    lib/Transforms/FASEDIngressDeadlock.cpp
    lib/Transforms/FASEDWriteAdmission.cpp
    lib/Transforms/FASEDReadAdmission.cpp
    lib/Transforms/FASEDRequestLimits.cpp
    lib/Transforms/FASEDLatencyRegisters.cpp
    lib/Transforms/FASEDFunctionalModelRegister.cpp
    lib/Transforms/FASEDResponseErrors.cpp
    lib/Transforms/FASEDStatistics.cpp
    lib/Transforms/FASEDHistograms.cpp
    lib/Transforms/FASEDMMIOBank.cpp
    lib/Transforms/TSITokenEngine.cpp
    lib/Transforms/TSIWordQueues.cpp
    lib/Transforms/TSIMMIOBank.cpp
    lib/Transforms/SimulationMaster.cpp
    lib/Transforms/SimulationMasterControl.cpp
    lib/Transforms/FASEDHostMemory.cpp lib/Transforms/FASEDHostWidthAdapter.cpp
    lib/Transforms/FASEDReadDeinterleaver.cpp
    lib/Transforms/FASEDHostMemoryBuffer.cpp
    lib/Transforms/FASEDAddressTranslation.cpp
    lib/Transforms/HostMemoryWriteArbiter.cpp
    lib/Transforms/HostMemoryWriteResponses.cpp
    lib/Transforms/HostMemoryReadArbiter.cpp lib/Transforms/HostMemoryReadResponses.cpp
    lib/Transforms/HostMemoryOutputBuffer.cpp lib/Transforms/HostMemoryPort.cpp
    lib/Transforms/EmptyCPUStreamWrite.cpp lib/Transforms/CPUStreamWriteBuffer.cpp
    lib/Transforms/CPUStreamReadBuffer.cpp
    lib/Transforms/CPUStreamResponseBuffer.cpp
    lib/Transforms/CPUStreamWriteResponseBuffer.cpp
    lib/Transforms/CPUStreamPort.cpp lib/Transforms/FPGATopShell.cpp
    lib/Transforms/F1Shim.cpp)
  # Reuse the complete Print transport source inventory for the mixed-widget
  # integration test; the compiler and test exercise the same implementations.
  get_target_property(instrumentationSources goldengate-print-binding-test SOURCES)
  list(REMOVE_ITEM instrumentationSources test/Transforms/PrintBridgeBindingTest.cpp)
  add_executable(goldengate-instrumentation-control-test
    test/Transforms/InstrumentationControlTest.cpp ${instrumentationSources}
    lib/Transforms/AutoCounterBridge.cpp
  lib/Transforms/AssertionBridge.cpp
  lib/Transforms/AssertionBridgeBinding.cpp
    lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AutoCounterControl.cpp
    lib/Transforms/InstrumentationControl.cpp)
  target_compile_features(goldengate-instrumentation-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-instrumentation-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-instrumentation-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-instrumentation-control-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-instrumentation-control
    COMMAND goldengate-instrumentation-control-test
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/InstrumentationControl)
  add_test(NAME goldengate-instrumentation-control-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/InstrumentationControl.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/InstrumentationControl.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/test/Transforms/InstrumentationControl
    --synthesize-instrumentation-control)
  target_sources(goldengate-print-binding-test PRIVATE
    lib/Transforms/FPGAManagedBridgeCatalog.cpp
    lib/Transforms/FPGAManagedStreamEngine.cpp
    lib/Transforms/FPGAManagedStreamFabric.cpp
    lib/Transforms/FPGAManagedStream.cpp
    lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AssertionBridgeBinding.cpp)
  target_compile_features(goldengate-print-binding-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-binding-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-binding-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-binding-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-binding COMMAND goldengate-print-binding-test)
  add_test(NAME goldengate-print-f2-control COMMAND goldengate-print-binding-test
    --f2-control ${CMAKE_CURRENT_BINARY_DIR}/print-f2-control)
  add_test(NAME goldengate-print-nested-cpu-allocation
    COMMAND goldengate-print-binding-test --nested-cpu-allocation-test)
  add_test(NAME goldengate-fpga-bridge-catalog
    COMMAND goldengate-print-binding-test --fpga-bridge-catalog-test)
  add_executable(goldengate-print-axi-test
    test/Transforms/PrintBridgeAXITest.cpp
    lib/Transforms/PrintBridgePayload.cpp lib/Transforms/PrintBridgeTokenStage.cpp
    lib/Transforms/PrintBridgeControl.cpp lib/Transforms/PrintBridgeConfig.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-print-axi-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-axi-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-axi-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-axi-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-axi COMMAND goldengate-print-axi-test)

  add_executable(goldengate-print-stubs-test
    test/Transforms/PrintStubsTest.cpp lib/Transforms/PrintStubs.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-print-stubs-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-print-stubs-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-print-stubs-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-print-stubs-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-print-stubs COMMAND goldengate-print-stubs-test)
  add_executable(goldengate-fame5-threaded-state-test
    test/Transforms/FAME5ThreadedStateTest.cpp
    lib/Transforms/FAME5ThreadedState.cpp)
  target_compile_features(goldengate-fame5-threaded-state-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame5-threaded-state-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame5-threaded-state-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame5-threaded-state-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame5-threaded-state COMMAND goldengate-fame5-threaded-state-test)
  add_executable(goldengate-fame5-threaded-memory-test
    test/Transforms/FAME5ThreadedMemoryTest.cpp lib/Transforms/FAME5ThreadedState.cpp)
  target_compile_features(goldengate-fame5-threaded-memory-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame5-threaded-memory-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame5-threaded-memory-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame5-threaded-memory-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame5-threaded-memory COMMAND goldengate-fame5-threaded-memory-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAME5ThreadedMemory.fir)
  add_executable(goldengate-autocounter-printf-values-test
    test/Transforms/AutoCounterPrintfValuesTest.cpp
    lib/Transforms/AutoCounterPrintfValues.cpp
    lib/Transforms/TriggerWiring.cpp
    lib/Transforms/AutoCounterResetGate.cpp lib/Analysis/AutoCounterAnalysis.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autocounter-printf-values-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autocounter-printf-values-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autocounter-printf-values-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-autocounter-printf-values-test PRIVATE
    CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autocounter-printf-values COMMAND goldengate-autocounter-printf-values-test)
  add_executable(goldengate-autocounter-reset-gate-test
    test/Transforms/AutoCounterResetGateTest.cpp
    lib/Transforms/AutoCounterResetGate.cpp lib/Analysis/AutoCounterAnalysis.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autocounter-reset-gate-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autocounter-reset-gate-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autocounter-reset-gate-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-autocounter-reset-gate-test PRIVATE
    CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autocounter-reset-gate COMMAND goldengate-autocounter-reset-gate-test)
  add_executable(goldengate-fame-output-clocks-test
    test/Transforms/FAMEOutputClocksTest.cpp lib/Transforms/FAMEInputChannel.cpp)
  target_compile_features(goldengate-fame-output-clocks-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-output-clocks-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-output-clocks-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-output-clocks-test PRIVATE
    CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-output-clocks COMMAND goldengate-fame-output-clocks-test)
  add_executable(goldengate-fame-port-annotations-test
    test/Transforms/FAMEPortAnnotationsTest.cpp
    lib/Transforms/FAMEInputChannel.cpp lib/Transforms/FAMEOutputChannel.cpp)
  target_compile_features(goldengate-fame-port-annotations-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-port-annotations-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-port-annotations-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-port-annotations-test PRIVATE
    CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-port-annotations COMMAND goldengate-fame-port-annotations-test)
  add_executable(goldengate-fame-annotations-test
    test/Transforms/FAMEAnnotationsTest.cpp lib/Transforms/FAMEAnnotations.cpp
    lib/Transforms/LowerTypes.cpp lib/Analysis/AutoILAAnalysis.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fame-annotations-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-annotations-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-annotations-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-annotations-test PRIVATE
    CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-annotations COMMAND goldengate-fame-annotations-test)
  add_executable(goldengate-fame-stale-top-clocks-test
    test/Transforms/FAMEStaleTopClocksTest.cpp lib/Transforms/FAMEInputChannel.cpp)
  target_compile_features(goldengate-fame-stale-top-clocks-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-stale-top-clocks-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-stale-top-clocks-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-stale-top-clocks-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-stale-top-clocks COMMAND goldengate-fame-stale-top-clocks-test)
  add_executable(goldengate-fame-top-port-order-test
    test/Transforms/FAMETopPortOrderTest.cpp lib/Transforms/FAMEInputChannel.cpp)
  target_compile_features(goldengate-fame-top-port-order-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-top-port-order-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-top-port-order-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-top-port-order-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-top-port-order COMMAND goldengate-fame-top-port-order-test)
  add_executable(goldengate-fame-unused-outputs-test
    test/Transforms/FAMEUnusedOutputsTest.cpp lib/Transforms/FAMEInputChannel.cpp)
  target_compile_features(goldengate-fame-unused-outputs-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-unused-outputs-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-unused-outputs-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-unused-outputs-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-unused-outputs COMMAND goldengate-fame-unused-outputs-test)
  add_executable(goldengate-lower-types-targets-test
    test/Transforms/LowerTypesTargetsTest.cpp lib/Transforms/LowerTypes.cpp
    lib/Analysis/AutoCounterAnalysis.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-lower-types-targets-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-lower-types-targets-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-lower-types-targets-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-lower-types-targets-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-lower-types-targets COMMAND goldengate-lower-types-targets-test)
  add_executable(goldengate-source-sink-wiring-test
    test/Transforms/SourceSinkWiringTest.cpp lib/Transforms/LowerTypes.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-source-sink-wiring-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-source-sink-wiring-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-source-sink-wiring-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-source-sink-wiring-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-source-sink-wiring COMMAND goldengate-source-sink-wiring-test)
  add_executable(goldengate-autoila-analysis-test
    test/Analysis/AutoILAAnalysisTest.cpp lib/Analysis/AutoILAAnalysis.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autoila-analysis-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autoila-analysis-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autoila-analysis-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-autoila-analysis-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autoila-analysis COMMAND goldengate-autoila-analysis-test)
  add_executable(goldengate-autoila-wiring-test
    test/Transforms/AutoILAWiringTest.cpp lib/Transforms/AutoILAWiring.cpp
    lib/Transforms/GlobalResetWiring.cpp
    lib/Analysis/AutoILAAnalysis.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autoila-wiring-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autoila-wiring-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autoila-wiring-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-autoila-wiring-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autoila-wiring COMMAND goldengate-autoila-wiring-test)
  add_executable(goldengate-fame-clock-gate-test
    test/Transforms/FAMEClockGateTest.cpp lib/Transforms/FAMEInputChannel.cpp)
  target_compile_features(goldengate-fame-clock-gate-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-clock-gate-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-clock-gate-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-clock-gate-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-clock-gate COMMAND goldengate-fame-clock-gate-test)
  add_executable(goldengate-fame-clock-gate-identity-test
    test/Transforms/FAMEClockGateIdentityTest.cpp
    lib/Transforms/FAMEInputChannel.cpp lib/Support/XDCEmission.cpp
    lib/Transforms/XilinxHostSpecialization.cpp)
  target_compile_features(goldengate-fame-clock-gate-identity-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-clock-gate-identity-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-clock-gate-identity-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-clock-gate-identity-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-clock-gate-identity COMMAND goldengate-fame-clock-gate-identity-test)
  add_executable(goldengate-fame-hub-clock-domains-test
    test/Transforms/FAMEHubClockDomainsTest.cpp
    lib/Analysis/FAMEPortAnalysis.cpp lib/Analysis/ModelAnalysis.cpp
    lib/Analysis/HierarchyAnalysis.cpp lib/Analysis/ChannelAnalysis.cpp
    lib/Support/TargetUtils.cpp lib/Support/XDCEmission.cpp
    lib/Transforms/FAMEInputChannel.cpp lib/Transforms/FAMEHubClockChannel.cpp)
  target_compile_features(goldengate-fame-hub-clock-domains-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-hub-clock-domains-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-hub-clock-domains-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-hub-clock-domains-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-hub-clock-domains COMMAND goldengate-fame-hub-clock-domains-test)
  add_test(NAME goldengate-fame-hub-clock-domains-reversed
    COMMAND goldengate-fame-hub-clock-domains-test --reversed)
  add_executable(goldengate-fame-hub-clock-coupled-test
    test/Transforms/FAMEHubClockCoupledTest.cpp
    lib/Analysis/FAMEOutputSelection.cpp lib/Analysis/FAMEPortAnalysis.cpp
    lib/Analysis/ChannelAnalysis.cpp lib/Analysis/ModelAnalysis.cpp
    lib/Analysis/HierarchyAnalysis.cpp lib/Analysis/CombDependencyAnalysis.cpp
    lib/Analysis/FAMEChannelClockDomains.cpp
    lib/Support/TargetUtils.cpp lib/Support/XDCEmission.cpp
    lib/Transforms/FAMEHubClockChannel.cpp lib/Transforms/FAMEHubClockControls.cpp
    lib/Transforms/FAMEPipeChannel.cpp lib/Transforms/FAMEClockChannel.cpp
    lib/Transforms/SingleClockBridge.cpp
    lib/Transforms/FAMEOutputChannel.cpp
    lib/Transforms/FAMEInputChannel.cpp lib/Transforms/FAMEFiredState.cpp
    lib/Transforms/FAMEFinishing.cpp lib/Transforms/FAMEInputReady.cpp
    lib/Transforms/FAMEOutputValid.cpp lib/Transforms/RationalClockTokenGenerator.cpp)
  target_compile_features(goldengate-fame-hub-clock-coupled-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-hub-clock-coupled-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-hub-clock-coupled-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-hub-clock-coupled-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-hub-clock-coupled COMMAND goldengate-fame-hub-clock-coupled-test)
  add_test(NAME goldengate-fame-hub-clock-coupled-reversed
    COMMAND goldengate-fame-hub-clock-coupled-test --reversed)
  add_test(NAME goldengate-fame-hub-queued-pipe
    COMMAND goldengate-fame-hub-clock-coupled-test --queued)
  add_test(NAME goldengate-fame-hub-queued-pipe-reversed
    COMMAND goldengate-fame-hub-clock-coupled-test --queued-reversed)
  add_executable(goldengate-fame-channel-clock-domains-test
    test/Transforms/FAMEChannelClockDomainsTest.cpp
    lib/Analysis/FAMEChannelClockDomains.cpp lib/Analysis/CombDependencyAnalysis.cpp
    lib/Analysis/ModelAnalysis.cpp lib/Analysis/HierarchyAnalysis.cpp
    lib/Analysis/ChannelAnalysis.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/FAMEInputChannel.cpp lib/Transforms/FAMEFiredState.cpp)
  target_compile_features(goldengate-fame-channel-clock-domains-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-channel-clock-domains-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-channel-clock-domains-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-channel-clock-domains-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-channel-clock-domains COMMAND goldengate-fame-channel-clock-domains-test)
  add_test(NAME goldengate-fame-clock-gate-collision COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEClockGateCollision.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/clock-gate-collision
    --rewrite-fame-output-valid-from ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.json)
  add_test(NAME goldengate-fame-clock-gate-collision-check COMMAND goldengate-fame-clock-gate-identity-test
    --cli ${CMAKE_CURRENT_BINARY_DIR}/clock-gate-collision/output-valid.mlir)
  set_tests_properties(goldengate-fame-clock-gate-collision PROPERTIES FIXTURES_SETUP fame-clock-gate-collision)
  set_tests_properties(goldengate-fame-clock-gate-collision-check PROPERTIES FIXTURES_REQUIRED fame-clock-gate-collision)
  add_test(NAME goldengate-fame-clock-enable-collision COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEClockEnableCollision.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/clock-enable-collision
    --rewrite-fame-output-valid-from ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.json)
  add_test(NAME goldengate-fame-clock-enable-collision-check COMMAND goldengate-fame-clock-gate-test
    --collision-controls ${CMAKE_CURRENT_BINARY_DIR}/clock-enable-collision/output-valid.mlir)
  set_tests_properties(goldengate-fame-clock-enable-collision PROPERTIES FIXTURES_SETUP fame-clock-enable-collision)
  set_tests_properties(goldengate-fame-clock-enable-collision-check PROPERTIES FIXTURES_REQUIRED fame-clock-enable-collision)
  add_test(NAME goldengate-fame-multiple-virtual-clocks COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEMultipleVirtualClocks.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEMultipleVirtualClocks.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multiple-virtual-clocks
    --rewrite-fame-output-valid-from ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEMultipleVirtualClocks.json)
  add_test(NAME goldengate-fame-multiple-virtual-clocks-check COMMAND goldengate-fame-fired-state-test
    --clock-controls ${CMAKE_CURRENT_BINARY_DIR}/multiple-virtual-clocks/output-valid.mlir)
  set_tests_properties(goldengate-fame-multiple-virtual-clocks PROPERTIES FIXTURES_SETUP fame-multiple-virtual-clocks)
  set_tests_properties(goldengate-fame-multiple-virtual-clocks-check PROPERTIES FIXTURES_REQUIRED fame-multiple-virtual-clocks)
  add_test(NAME goldengate-fame-mixed-clock-models COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEMixedClockModels.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEMixedClockModels.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/mixed-clock-models
    --rewrite-fame-output-valid-from ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEMixedClockModels.json)
  add_test(NAME goldengate-fame-mixed-clock-models-check COMMAND goldengate-fame-fired-state-test
    --mixed-controls ${CMAKE_CURRENT_BINARY_DIR}/mixed-clock-models/output-valid.mlir)
  add_test(NAME goldengate-fame-mixed-clock-gates-check COMMAND goldengate-fame-fired-state-test
    --clock-controls ${CMAKE_CURRENT_BINARY_DIR}/mixed-clock-models/output-valid.mlir)
  set_tests_properties(goldengate-fame-mixed-clock-models PROPERTIES FIXTURES_SETUP fame-mixed-clock-models)
  set_tests_properties(goldengate-fame-mixed-clock-models-check goldengate-fame-mixed-clock-gates-check
    PROPERTIES FIXTURES_REQUIRED fame-mixed-clock-models)
  add_test(NAME goldengate-fame-input-only-models COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEInputOnlyModels.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEInputOnlyModels.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/input-only-models
    --rewrite-fame-output-valid-from ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEInputOnlyModels.json)
  add_test(NAME goldengate-fame-input-only-models-check COMMAND goldengate-fame-fired-state-test
    --input-only-controls ${CMAKE_CURRENT_BINARY_DIR}/input-only-models/output-valid.mlir)
  add_test(NAME goldengate-fame-input-only-clock-gates-check COMMAND goldengate-fame-fired-state-test
    --clock-controls ${CMAKE_CURRENT_BINARY_DIR}/input-only-models/output-valid.mlir)
  set_tests_properties(goldengate-fame-input-only-models PROPERTIES FIXTURES_SETUP fame-input-only-models)
  set_tests_properties(goldengate-fame-input-only-models-check goldengate-fame-input-only-clock-gates-check
    PROPERTIES FIXTURES_REQUIRED fame-input-only-models)
  add_test(NAME goldengate-fame-model-selection COMMAND ${CMAKE_COMMAND}
    -DCOMPILER=$<TARGET_FILE:goldengate-circt>
    -DCHECKER=$<TARGET_FILE:goldengate-fame-fired-state-test>
    -DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/model-selection
    -P ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelSelection.cmake)
  add_executable(goldengate-fame-virtual-clock-port-test
    test/Transforms/FAMEVirtualClockPortTest.cpp lib/Transforms/FAMEInputChannel.cpp)
  target_compile_features(goldengate-fame-virtual-clock-port-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-virtual-clock-port-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-virtual-clock-port-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-virtual-clock-port-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-virtual-clock-port COMMAND goldengate-fame-virtual-clock-port-test)
  add_executable(goldengate-fame-fired-state-test
    test/Transforms/FAMEFiredStateTest.cpp lib/Transforms/FAMEFiredState.cpp
    lib/Transforms/FAMEFinishing.cpp lib/Transforms/FAMEInputReady.cpp
    lib/Transforms/FAMEOutputValid.cpp)
  target_compile_features(goldengate-fame-fired-state-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-fired-state-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-fired-state-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-fired-state-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-fired-state COMMAND goldengate-fame-fired-state-test)
  add_executable(goldengate-fame-virtual-clock-controls-test
    test/Transforms/FAMEVirtualClockControlsTest.cpp lib/Transforms/FAMEInputChannel.cpp
    lib/Transforms/FAMEFiredState.cpp lib/Transforms/FAMEFinishing.cpp
    lib/Transforms/FAMEInputReady.cpp lib/Transforms/FAMEOutputValid.cpp)
  target_compile_features(goldengate-fame-virtual-clock-controls-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-virtual-clock-controls-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-virtual-clock-controls-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-virtual-clock-controls-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-virtual-clock-construction COMMAND goldengate-fame-virtual-clock-controls-test)
  add_test(NAME goldengate-fame-virtual-clock-controls COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/virtual-clock-controls
    --rewrite-fame-output-valid-from ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEVirtualClock.json)
  add_test(NAME goldengate-fame-virtual-clock-controls-check COMMAND goldengate-fame-fired-state-test
    --virtual-controls ${CMAKE_CURRENT_BINARY_DIR}/virtual-clock-controls/output-valid.mlir)
  add_test(NAME goldengate-fame-virtual-clock-gate-check COMMAND goldengate-fame-fired-state-test
    --clock-controls ${CMAKE_CURRENT_BINARY_DIR}/virtual-clock-controls/output-valid.mlir)
  set_tests_properties(goldengate-fame-virtual-clock-controls PROPERTIES FIXTURES_SETUP fame-virtual-controls)
  set_tests_properties(goldengate-fame-virtual-clock-controls-check PROPERTIES FIXTURES_REQUIRED fame-virtual-controls)
  set_tests_properties(goldengate-fame-virtual-clock-gate-check PROPERTIES FIXTURES_REQUIRED fame-virtual-controls)
  add_executable(goldengate-coerce-reset-test
    test/Transforms/CoerceAsyncToSyncResetTest.cpp
    lib/Transforms/CoerceAsyncToSyncReset.cpp lib/Support/SimulatorRTL.cpp)
  target_compile_features(goldengate-coerce-reset-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-coerce-reset-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-coerce-reset-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-coerce-reset-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-coerce-reset COMMAND goldengate-coerce-reset-test
    ${CMAKE_CURRENT_BINARY_DIR}/coerce-reset.sv)
  add_executable(goldengate-fased-header-test
    test/Support/FASEDHeaderTest.cpp
    lib/Support/FASEDHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Transforms/FASEDFRFCFSMMIO.cpp
    lib/Transforms/FASEDFRFCFSBridgeMMIO.cpp
    lib/Transforms/FASEDRequestLimits.cpp
    lib/Support/AnnotationEmission.cpp
    lib/Transforms/FASEDMMIOBank.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/ClockBridgeControl.cpp)
  target_compile_features(goldengate-fased-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-header COMMAND goldengate-fased-header-test)
  if(Python3_Interpreter_FOUND)
    add_test(NAME goldengate-fased-multi-header
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/MultiFASEDHeaderTest.py
        --native-test $<TARGET_FILE:goldengate-fased-header-test>
        --cxx ${CMAKE_CXX_COMPILER}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/Inputs/MultiFASEDHeader
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-header)
    set_tests_properties(goldengate-fased-multi-header PROPERTIES TIMEOUT 900)
    add_test(NAME goldengate-fased-multi-ddr-header
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/MultiFASEDHeaderTest.py
        --native-test $<TARGET_FILE:goldengate-fased-header-test>
        --cxx ${CMAKE_CXX_COMPILER}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/Inputs/MultiFASEDDDRHeader
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-ddr-header)
    set_tests_properties(goldengate-fased-multi-ddr-header PROPERTIES TIMEOUT 900)
  endif()
  add_executable(goldengate-cpu-managed-stream-header-test
    test/Support/CPUManagedStreamHeaderTest.cpp
    lib/Support/CPUManagedStreamHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp
    lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/TracerVStreamQueue.cpp lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/CPUStreamCountBank.cpp lib/Transforms/EmptyCPUStreamWrite.cpp)
  target_compile_features(goldengate-cpu-managed-stream-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-managed-stream-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-managed-stream-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-managed-stream-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-managed-stream-header COMMAND goldengate-cpu-managed-stream-header-test)
  add_executable(goldengate-nic-header-test
    test/Support/NICHeaderTest.cpp lib/Support/NICHeader.cpp
    lib/Support/CPUManagedStreamHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Transforms/NICMMIOBank.cpp
    lib/Transforms/CPUStreamQueue.cpp lib/Transforms/CPUStreamRead.cpp)
  target_compile_features(goldengate-nic-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-header COMMAND goldengate-nic-header-test)
  add_executable(goldengate-tracerv-header-test
    test/Support/TracerVHeaderTest.cpp
    lib/Support/CPUManagedStreamHeader.cpp lib/Support/NICHeader.cpp
    lib/Analysis/BridgeClockInfo.cpp
    lib/Support/TracerVHeader.cpp lib/Support/BlockDevHeader.cpp
    lib/Support/TSIHeader.cpp lib/Support/UARTHeader.cpp
    lib/Support/PeekPokeHeader.cpp lib/Support/LoadMemHeader.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/TracerVTokenEngine.cpp lib/Transforms/TracerVTriggerConfig.cpp
    lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/TracerVStreamQueue.cpp lib/Transforms/CPUStreamRead.cpp)
  target_compile_features(goldengate-tracerv-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tracerv-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tracerv-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-tracerv-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tracerv-header COMMAND goldengate-tracerv-header-test)
  add_executable(goldengate-blockdev-header-test
    test/Support/BlockDevHeaderTest.cpp
    lib/Support/BlockDevHeader.cpp lib/Support/TSIHeader.cpp lib/Support/UARTHeader.cpp lib/Support/PeekPokeHeader.cpp lib/Support/LoadMemHeader.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/BlockDevMMIOBank.cpp)
  target_compile_features(goldengate-blockdev-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-header COMMAND goldengate-blockdev-header-test)
  add_executable(goldengate-tsi-header-test
    test/Support/TSIHeaderTest.cpp
    lib/Support/TSIHeader.cpp lib/Support/UARTHeader.cpp lib/Support/PeekPokeHeader.cpp lib/Support/LoadMemHeader.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/TSITokenEngine.cpp lib/Transforms/TSIWordQueues.cpp lib/Transforms/TSIMMIOBank.cpp)
  target_compile_features(goldengate-tsi-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tsi-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tsi-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-tsi-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tsi-header COMMAND goldengate-tsi-header-test)
  add_executable(goldengate-tsi-multi-header-test
    test/Support/TSIMultiHeaderTest.cpp
    lib/Support/TSIHeader.cpp lib/Support/UARTHeader.cpp lib/Support/PeekPokeHeader.cpp lib/Support/LoadMemHeader.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/TSITokenEngine.cpp lib/Transforms/TSIWordQueues.cpp lib/Transforms/TSIMMIOBank.cpp)
  target_compile_features(goldengate-tsi-multi-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tsi-multi-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tsi-multi-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-tsi-multi-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tsi-multi-header COMMAND goldengate-tsi-multi-header-test)
  add_executable(goldengate-uart-header-test
    test/Support/UARTHeaderTest.cpp
    lib/Support/UARTHeader.cpp lib/Support/PeekPokeHeader.cpp lib/Support/LoadMemHeader.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/UARTSerialEngine.cpp lib/Transforms/UARTByteQueues.cpp lib/Transforms/UARTMMIOBank.cpp)
  target_compile_features(goldengate-uart-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-uart-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-uart-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-uart-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-uart-header COMMAND goldengate-uart-header-test)
  add_executable(goldengate-peek-poke-header-test
    test/Support/PeekPokeHeaderTest.cpp
    lib/Support/PeekPokeHeader.cpp lib/Support/LoadMemHeader.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Support/AnnotationEmission.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/PeekPokeCycleEngine.cpp lib/Transforms/PeekPokeMMIOBank.cpp)
  target_compile_features(goldengate-peek-poke-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-peek-poke-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-peek-poke-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-peek-poke-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-peek-poke-header COMMAND goldengate-peek-poke-header-test)
  add_executable(goldengate-loadmem-header-test
    test/Support/LoadMemHeaderTest.cpp
    lib/Support/LoadMemHeader.cpp lib/Support/ResetPulseHeader.cpp
    lib/Support/ClockBridgeHeader.cpp lib/Support/SimulationMasterHeader.cpp
    lib/Support/MetasimInterfaceHeader.cpp lib/Support/AnnotationEmission.cpp
    lib/Transforms/LoadMemWriter.cpp lib/Transforms/LoadMemRequests.cpp
    lib/Transforms/LoadMemWriteMMIO.cpp lib/Transforms/LoadMemWriteData.cpp
    lib/Transforms/LoadMemReadRequests.cpp lib/Transforms/LoadMemReadData.cpp)
  target_compile_features(goldengate-loadmem-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-header COMMAND goldengate-loadmem-header-test)
  add_executable(goldengate-reset-pulse-header-test
    test/Support/ResetPulseHeaderTest.cpp
    lib/Support/ResetPulseHeader.cpp lib/Support/ClockBridgeHeader.cpp lib/Support/SimulationMasterHeader.cpp
    lib/Support/MetasimInterfaceHeader.cpp lib/Transforms/ResetPulseBridge.cpp
    lib/Support/TargetUtils.cpp lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-reset-pulse-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-reset-pulse-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-reset-pulse-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-reset-pulse-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-reset-pulse-header COMMAND goldengate-reset-pulse-header-test)
  add_executable(goldengate-clock-bridge-header-test
    test/Support/ClockBridgeHeaderTest.cpp
    lib/Support/ClockBridgeHeader.cpp lib/Support/SimulationMasterHeader.cpp
    lib/Support/MetasimInterfaceHeader.cpp lib/Transforms/SingleClockBridge.cpp
    lib/Transforms/RationalClockTokenGenerator.cpp
    lib/Support/TargetUtils.cpp lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-clock-bridge-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-clock-bridge-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-clock-bridge-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-clock-bridge-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-clock-bridge-header COMMAND goldengate-clock-bridge-header-test)
  add_executable(goldengate-simulation-master-header-test
    test/Support/SimulationMasterHeaderTest.cpp
    lib/Support/SimulationMasterHeader.cpp lib/Support/MetasimInterfaceHeader.cpp
    lib/Transforms/SimulationMaster.cpp lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-simulation-master-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-simulation-master-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-simulation-master-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-simulation-master-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-simulation-master-header COMMAND goldengate-simulation-master-header-test)
  add_executable(goldengate-metasim-interface-header-test
    test/Support/MetasimInterfaceHeaderTest.cpp
    lib/Support/MetasimInterfaceHeader.cpp lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-metasim-interface-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-metasim-interface-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-metasim-interface-header-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-metasim-interface-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-metasim-interface-header COMMAND goldengate-metasim-interface-header-test)
  add_executable(goldengate-host-hierarchy-test
    test/Support/HostHierarchyTest.cpp lib/Support/SimulatorRTL.cpp
    lib/Support/XDCEmission.cpp lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-host-hierarchy-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-hierarchy-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-hierarchy-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-hierarchy-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-hierarchy COMMAND goldengate-host-hierarchy-test)
  add_executable(goldengate-simulator-rtl-test
    test/Support/SimulatorRTLTest.cpp lib/Support/SimulatorRTL.cpp
    lib/Transforms/LowerTypes.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-simulator-rtl-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-simulator-rtl-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-simulator-rtl-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-simulator-rtl-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  foreach(output_path absolute relative filename)
    set(rtl_test_dir "${CMAKE_CURRENT_BINARY_DIR}/simulator-rtl-${output_path}")
    file(MAKE_DIRECTORY "${rtl_test_dir}/nested")
    if(output_path STREQUAL "absolute")
      set(rtl_test_output "${rtl_test_dir}/boundary.sv")
    elseif(output_path STREQUAL "relative")
      set(rtl_test_output "nested/boundary.sv")
    else()
      set(rtl_test_output "boundary.sv")
    endif()
    add_test(NAME goldengate-simulator-rtl-${output_path}
      COMMAND goldengate-simulator-rtl-test
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/SimulatorBoundary.mlir
        ${rtl_test_output})
    set_tests_properties(goldengate-simulator-rtl-${output_path} PROPERTIES
      WORKING_DIRECTORY "${rtl_test_dir}")
  endforeach()
  add_executable(goldengate-xilinx-host-specialization-test
    test/Transforms/XilinxHostSpecializationTest.cpp
    lib/Transforms/XilinxHostSpecialization.cpp
    lib/Support/XDCEmission.cpp lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-xilinx-host-specialization-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-xilinx-host-specialization-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-xilinx-host-specialization-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-xilinx-host-specialization-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-xilinx-host-specialization COMMAND goldengate-xilinx-host-specialization-test)
  add_executable(goldengate-xdc-emission-test
    test/Support/XDCEmissionTest.cpp lib/Support/XDCEmission.cpp
    lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-xdc-emission-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-xdc-emission-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-xdc-emission-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-xdc-emission-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-xdc-emission COMMAND goldengate-xdc-emission-test)
  add_executable(goldengate-fased-mmio-bank-test
    test/Transforms/FASEDMMIOBankTest.cpp lib/Transforms/FASEDMMIOBank.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-fased-mmio-bank-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-mmio-bank-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-mmio-bank-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-mmio-bank-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-mmio-bank COMMAND goldengate-fased-mmio-bank-test)
  add_executable(goldengate-fased-histograms-test
    test/Transforms/FASEDHistogramsTest.cpp lib/Transforms/FASEDHistograms.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-histograms-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-histograms-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-histograms-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-histograms-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-histograms COMMAND goldengate-fased-histograms-test)
  add_executable(goldengate-fased-statistics-test
    test/Transforms/FASEDStatisticsTest.cpp lib/Transforms/FASEDStatistics.cpp)
  target_compile_features(goldengate-fased-statistics-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-statistics-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-statistics-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-statistics-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-statistics COMMAND goldengate-fased-statistics-test)
  add_executable(goldengate-fased-response-errors-test
    test/Transforms/FASEDResponseErrorsTest.cpp lib/Transforms/FASEDResponseErrors.cpp)
  target_compile_features(goldengate-fased-response-errors-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-response-errors-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-response-errors-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-response-errors-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-response-errors COMMAND goldengate-fased-response-errors-test)
  add_executable(goldengate-fased-functional-model-register-test
    test/Transforms/FASEDFunctionalModelRegisterTest.cpp lib/Transforms/FASEDFunctionalModelRegister.cpp)
  target_compile_features(goldengate-fased-functional-model-register-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-functional-model-register-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-functional-model-register-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-functional-model-register-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-functional-model-register COMMAND goldengate-fased-functional-model-register-test)
  add_executable(goldengate-fased-latency-registers-test
    test/Transforms/FASEDLatencyRegistersTest.cpp lib/Transforms/FASEDLatencyRegisters.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-fased-latency-registers-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-latency-registers-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-latency-registers-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-latency-registers-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-latency-registers COMMAND goldengate-fased-latency-registers-test)
  add_executable(goldengate-fased-request-profile-test
    test/Transforms/FASEDRequestProfileTest.cpp lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-request-profile-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-request-profile-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-request-profile-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-request-profile-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-request-profile COMMAND goldengate-fased-request-profile-test)
  add_executable(goldengate-fased-optional-edge-test
    test/Transforms/FASEDOptionalEdgeTest.cpp lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-optional-edge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-optional-edge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-optional-edge-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-optional-edge-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-optional-edge COMMAND goldengate-fased-optional-edge-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/FASEDOptionalEdgeReference.json)
  add_executable(goldengate-fased-request-limits-test
    test/Transforms/FASEDRequestLimitsTest.cpp lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-request-limits-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-request-limits-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-request-limits-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-request-limits-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-request-limits COMMAND goldengate-fased-request-limits-test)
  add_executable(goldengate-fased-read-admission-test
    test/Transforms/FASEDReadAdmissionTest.cpp lib/Transforms/FASEDReadAdmission.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-read-admission-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-read-admission-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-read-admission-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-read-admission-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-read-admission COMMAND goldengate-fased-read-admission-test)
  add_executable(goldengate-fased-write-admission-test
    test/Transforms/FASEDWriteAdmissionTest.cpp lib/Transforms/FASEDWriteAdmission.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-write-admission-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-write-admission-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-write-admission-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-write-admission-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-write-admission COMMAND goldengate-fased-write-admission-test)
  add_executable(goldengate-fased-write-retirement-test
    test/Transforms/FASEDWriteRetirementTest.cpp lib/Transforms/FASEDWriteRetirement.cpp)
  target_compile_features(goldengate-fased-write-retirement-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-write-retirement-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-write-retirement-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-write-retirement-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-write-retirement COMMAND goldengate-fased-write-retirement-test)
  add_executable(goldengate-fased-write-pairing-test
    test/Transforms/FASEDWritePairingTest.cpp lib/Transforms/FASEDWritePairing.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-write-pairing-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-write-pairing-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-write-pairing-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-write-pairing-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-write-pairing COMMAND goldengate-fased-write-pairing-test)
  add_executable(goldengate-fased-timing-aw-queue-test
    test/Transforms/FASEDTimingAWQueueTest.cpp lib/Transforms/FASEDTimingAWQueue.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-timing-aw-queue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-timing-aw-queue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-timing-aw-queue-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-timing-aw-queue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-timing-aw-queue COMMAND goldengate-fased-timing-aw-queue-test)
  add_executable(goldengate-fased-write-latency-test
    test/Transforms/FASEDWriteLatencyTest.cpp lib/Transforms/FASEDWriteLatency.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-write-latency-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-write-latency-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-write-latency-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-write-latency-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-write-latency COMMAND goldengate-fased-write-latency-test)
  add_executable(goldengate-fased-bank-state-tracker-test
    test/Transforms/FASEDBankStateTrackerTest.cpp lib/Transforms/FASEDBankStateTracker.cpp)
  target_compile_features(goldengate-fased-bank-state-tracker-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-bank-state-tracker-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-bank-state-tracker-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-bank-state-tracker-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-bank-state-tracker COMMAND goldengate-fased-bank-state-tracker-test)
  add_executable(goldengate-fased-rank-state-tracker-test
    test/Transforms/FASEDRankStateTrackerTest.cpp
    lib/Transforms/FASEDRankStateTracker.cpp lib/Transforms/FASEDBankStateTracker.cpp)
  target_compile_features(goldengate-fased-rank-state-tracker-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-rank-state-tracker-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-rank-state-tracker-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-rank-state-tracker-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-rank-state-tracker COMMAND goldengate-fased-rank-state-tracker-test)
  add_executable(goldengate-fased-read-latency-test
    test/Transforms/FASEDReadLatencyTest.cpp lib/Transforms/FASEDReadLatency.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-read-latency-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-read-latency-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-read-latency-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-read-latency-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-read-latency COMMAND goldengate-fased-read-latency-test)
  add_executable(goldengate-fased-timing-cycle-test
    test/Transforms/FASEDTimingCycleTest.cpp lib/Transforms/FASEDTimingCycle.cpp)
  target_compile_features(goldengate-fased-timing-cycle-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-timing-cycle-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-timing-cycle-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-timing-cycle-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-timing-cycle COMMAND goldengate-fased-timing-cycle-test)
  add_executable(goldengate-fased-response-releaser-test
    test/Transforms/FASEDResponseReleaserTest.cpp lib/Transforms/FASEDResponseReleaser.cpp)
  target_compile_features(goldengate-fased-response-releaser-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-response-releaser-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-response-releaser-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-response-releaser-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-response-releaser COMMAND goldengate-fased-response-releaser-test)
  add_executable(goldengate-fased-write-egress-test
    test/Transforms/FASEDWriteEgressTest.cpp lib/Transforms/FASEDWriteEgress.cpp)
  target_compile_features(goldengate-fased-write-egress-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-write-egress-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-write-egress-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-write-egress-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-write-egress COMMAND goldengate-fased-write-egress-test)
  add_executable(goldengate-fased-read-scheduler-test
    test/Transforms/FASEDReadSchedulerTest.cpp lib/Transforms/FASEDReadScheduler.cpp)
  target_compile_features(goldengate-fased-read-scheduler-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-read-scheduler-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-read-scheduler-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-read-scheduler-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-read-scheduler COMMAND goldengate-fased-read-scheduler-test)
  add_executable(goldengate-fased-read-buffer-test
    test/Transforms/FASEDReadBufferTest.cpp lib/Transforms/FASEDReadBuffer.cpp)
  target_compile_features(goldengate-fased-read-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-read-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-read-buffer-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-read-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-read-buffer COMMAND goldengate-fased-read-buffer-test)
  add_executable(goldengate-fased-ingress-issue-test
    test/Transforms/FASEDIngressIssueTest.cpp lib/Transforms/FASEDIngressIssue.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-ingress-issue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-issue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-issue-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-issue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-issue COMMAND goldengate-fased-ingress-issue-test)
  add_executable(goldengate-fased-ingress-deadlock-test
    test/Transforms/FASEDIngressDeadlockTest.cpp lib/Transforms/FASEDIngressDeadlock.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-ingress-deadlock-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-deadlock-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-deadlock-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-deadlock-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-deadlock COMMAND goldengate-fased-ingress-deadlock-test)
  add_executable(goldengate-fased-ingress-order-test
    test/Transforms/FASEDIngressOrderTest.cpp lib/Transforms/FASEDIngressOrder.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-ingress-order-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-order-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-order-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-order-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-order COMMAND goldengate-fased-ingress-order-test)
  add_executable(goldengate-fased-ingress-credits-test
    test/Transforms/FASEDIngressCreditsTest.cpp lib/Transforms/FASEDIngressCredits.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-ingress-credits-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-credits-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-credits-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-credits-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-credits COMMAND goldengate-fased-ingress-credits-test)
  add_executable(goldengate-fased-ingress-ar-test
    test/Transforms/FASEDIngressARQueueTest.cpp lib/Transforms/FASEDIngressARQueue.cpp)
  target_compile_features(goldengate-fased-ingress-ar-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-ar-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-ar-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-ar-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-ar COMMAND goldengate-fased-ingress-ar-test)
  add_executable(goldengate-fased-ingress-w-test
    test/Transforms/FASEDIngressWQueueTest.cpp lib/Transforms/FASEDIngressWQueue.cpp)
  target_compile_features(goldengate-fased-ingress-w-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-w-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-w-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-w-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-w COMMAND goldengate-fased-ingress-w-test)
  add_executable(goldengate-fased-ingress-aw-test
    test/Transforms/FASEDIngressAWQueueTest.cpp lib/Transforms/FASEDIngressAWQueue.cpp
    lib/Transforms/FASEDRequestLimits.cpp)
  target_compile_features(goldengate-fased-ingress-aw-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-ingress-aw-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-ingress-aw-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-ingress-aw-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-ingress-aw COMMAND goldengate-fased-ingress-aw-test)
  add_executable(goldengate-fased-host-outstanding-test
    test/Transforms/FASEDHostOutstandingTest.cpp lib/Transforms/FASEDHostOutstanding.cpp
    lib/Transforms/FASEDRequestLimits.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fased-host-outstanding-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-host-outstanding-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-host-outstanding-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-host-outstanding-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-host-outstanding COMMAND goldengate-fased-host-outstanding-test)
  add_executable(goldengate-fased-token-test
    test/Transforms/FASEDTokenEngineTest.cpp lib/Transforms/FASEDTokenEngine.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fased-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-token-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-token COMMAND goldengate-fased-token-test)
  add_executable(goldengate-fased-multi-token-test
    test/Transforms/FASEDMultiTokenTest.cpp lib/Transforms/FASEDTokenEngine.cpp
    lib/Transforms/FASEDHostOutstanding.cpp lib/Transforms/FASEDRequestLimits.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fased-multi-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-multi-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-multi-token-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-multi-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-multi-token COMMAND goldengate-fased-multi-token-test)
  add_executable(goldengate-fased-multi-ingress-test
    test/Transforms/FASEDMultiIngressTest.cpp lib/Transforms/FASEDTokenEngine.cpp
    lib/Transforms/FASEDHostOutstanding.cpp lib/Transforms/FASEDRequestLimits.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/FASEDIngressAWQueue.cpp lib/Transforms/FASEDIngressWQueue.cpp
    lib/Transforms/FASEDIngressARQueue.cpp lib/Transforms/FASEDIngressCredits.cpp
    lib/Transforms/FASEDIngressOrder.cpp lib/Transforms/FASEDIngressIssue.cpp
    lib/Transforms/FASEDIngressDeadlock.cpp)
  target_compile_features(goldengate-fased-multi-ingress-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-multi-ingress-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-multi-ingress-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-multi-ingress-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-multi-ingress COMMAND goldengate-fased-multi-ingress-test)
  add_executable(goldengate-fased-multi-egress-test
    test/Transforms/FASEDMultiEgressTest.cpp lib/Transforms/FASEDTokenEngine.cpp
    lib/Transforms/FASEDHostOutstanding.cpp lib/Transforms/FASEDRequestLimits.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/FASEDIngressAWQueue.cpp lib/Transforms/FASEDIngressWQueue.cpp
    lib/Transforms/FASEDIngressARQueue.cpp lib/Transforms/FASEDIngressCredits.cpp
    lib/Transforms/FASEDIngressOrder.cpp lib/Transforms/FASEDIngressIssue.cpp
    lib/Transforms/FASEDIngressDeadlock.cpp
    lib/Transforms/FASEDReadBuffer.cpp lib/Transforms/FASEDReadScheduler.cpp
    lib/Transforms/FASEDWriteEgress.cpp lib/Transforms/FASEDResponseReleaser.cpp
    lib/Support/SimulatorRTL.cpp lib/Transforms/LowerTypes.cpp)
  target_compile_features(goldengate-fased-multi-egress-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-multi-egress-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-multi-egress-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-multi-egress-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-multi-egress COMMAND goldengate-fased-multi-egress-test)
  add_executable(goldengate-fased-multi-timing-test
    test/Transforms/FASEDMultiTimingTest.cpp lib/Transforms/FASEDTokenEngine.cpp
    lib/Transforms/FASEDHostOutstanding.cpp lib/Transforms/FASEDRequestLimits.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/FASEDIngressAWQueue.cpp lib/Transforms/FASEDIngressWQueue.cpp
    lib/Transforms/FASEDIngressARQueue.cpp lib/Transforms/FASEDIngressCredits.cpp
    lib/Transforms/FASEDIngressOrder.cpp lib/Transforms/FASEDIngressIssue.cpp
    lib/Transforms/FASEDIngressDeadlock.cpp
    lib/Transforms/FASEDReadBuffer.cpp lib/Transforms/FASEDReadScheduler.cpp
    lib/Transforms/FASEDWriteEgress.cpp lib/Transforms/FASEDResponseReleaser.cpp
    lib/Transforms/FASEDTimingCycle.cpp lib/Transforms/FASEDReadLatency.cpp
    lib/Transforms/FASEDWriteLatency.cpp lib/Transforms/FASEDTimingAWQueue.cpp
    lib/Transforms/FASEDWritePairing.cpp lib/Transforms/FASEDWriteRetirement.cpp
    lib/Transforms/FASEDWriteAdmission.cpp lib/Transforms/FASEDReadAdmission.cpp
    lib/Support/SimulatorRTL.cpp lib/Transforms/LowerTypes.cpp)
  target_compile_features(goldengate-fased-multi-timing-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-multi-timing-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-multi-timing-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-multi-timing-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-multi-timing COMMAND goldengate-fased-multi-timing-test)
  add_executable(goldengate-fased-multi-mmio-test
    test/Transforms/FASEDMultiMMIOTest.cpp lib/Transforms/FASEDTokenEngine.cpp
    lib/Transforms/FASEDHostOutstanding.cpp lib/Transforms/FASEDRequestLimits.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/FASEDIngressAWQueue.cpp lib/Transforms/FASEDIngressWQueue.cpp
    lib/Transforms/FASEDIngressARQueue.cpp lib/Transforms/FASEDIngressCredits.cpp
    lib/Transforms/FASEDIngressOrder.cpp lib/Transforms/FASEDIngressIssue.cpp
    lib/Transforms/FASEDIngressDeadlock.cpp
    lib/Transforms/FASEDReadBuffer.cpp lib/Transforms/FASEDReadScheduler.cpp
    lib/Transforms/FASEDWriteEgress.cpp lib/Transforms/FASEDResponseReleaser.cpp
    lib/Transforms/FASEDTimingCycle.cpp lib/Transforms/FASEDReadLatency.cpp
    lib/Transforms/FASEDWriteLatency.cpp lib/Transforms/FASEDTimingAWQueue.cpp
    lib/Transforms/FASEDWritePairing.cpp lib/Transforms/FASEDWriteRetirement.cpp
    lib/Transforms/FASEDWriteAdmission.cpp lib/Transforms/FASEDReadAdmission.cpp
    lib/Transforms/FASEDControlBanks.cpp lib/Transforms/FASEDFRFCFSMMIO.cpp
    lib/Transforms/FASEDLatencyRegisters.cpp lib/Transforms/FASEDFunctionalModelRegister.cpp
    lib/Transforms/FASEDResponseErrors.cpp lib/Transforms/FASEDStatistics.cpp
    lib/Transforms/FASEDHistograms.cpp lib/Transforms/FASEDMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/SimulationMasterControl.cpp
    lib/Transforms/ControlAddressDecode.cpp
    lib/Support/SimulatorRTL.cpp lib/Transforms/LowerTypes.cpp)
  target_compile_features(goldengate-fased-multi-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-multi-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-multi-mmio-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-multi-mmio-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-multi-mmio COMMAND goldengate-fased-multi-mmio-test)
  add_executable(goldengate-fased-multi-host-test
    test/Transforms/FASEDMultiHostTest.cpp lib/Support/TargetUtils.cpp
    lib/Transforms/FASEDHostMemory.cpp lib/Transforms/FASEDHostWidthAdapter.cpp
    lib/Transforms/FASEDAddressTranslation.cpp lib/Transforms/FASEDReadDeinterleaver.cpp
    lib/Transforms/FASEDHostMemoryBuffer.cpp
    lib/Transforms/HostMemoryCrossbar.cpp lib/Transforms/HostMemoryCrossbarAttachment.cpp
    lib/Support/SimulatorRTL.cpp lib/Transforms/LowerTypes.cpp)
  target_compile_features(goldengate-fased-multi-host-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-multi-host-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-multi-host-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-multi-host-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-multi-host COMMAND goldengate-fased-multi-host-test)
  add_test(NAME goldengate-fased-multi-crossbar-attachment COMMAND goldengate-fased-multi-host-test --xbar)
  add_executable(goldengate-blockdev-response-scheduler-test
    test/Transforms/BlockDevResponseSchedulerTest.cpp lib/Transforms/BlockDevResponseScheduler.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-blockdev-response-scheduler-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-response-scheduler-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-response-scheduler-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-response-scheduler-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-response-scheduler COMMAND goldengate-blockdev-response-scheduler-test)
  add_executable(goldengate-blockdev-read-latency-test
    test/Transforms/BlockDevReadLatencyTest.cpp lib/Transforms/BlockDevReadLatency.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-blockdev-read-latency-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-read-latency-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-read-latency-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-read-latency-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-read-latency COMMAND goldengate-blockdev-read-latency-test)
  add_executable(goldengate-blockdev-write-latency-test
    test/Transforms/BlockDevWriteLatencyTest.cpp lib/Transforms/BlockDevWriteLatency.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-blockdev-write-latency-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-write-latency-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-write-latency-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-write-latency-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-write-latency COMMAND goldengate-blockdev-write-latency-test)
  add_executable(goldengate-blockdev-mmio-bank-test
    test/Transforms/BlockDevMMIOBankTest.cpp
    lib/Transforms/BlockDevMMIOBank.cpp lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-blockdev-mmio-bank-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-mmio-bank-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-mmio-bank-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-mmio-bank-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-mmio-bank COMMAND goldengate-blockdev-mmio-bank-test)
  add_executable(goldengate-blockdev-write-ack-queue-test
    test/Transforms/BlockDevWriteAckQueueTest.cpp
    lib/Transforms/BlockDevWriteAckQueue.cpp)
  target_compile_features(goldengate-blockdev-write-ack-queue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-write-ack-queue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-write-ack-queue-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-write-ack-queue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-write-ack-queue COMMAND goldengate-blockdev-write-ack-queue-test)
  add_executable(goldengate-blockdev-read-response-queue-test
    test/Transforms/BlockDevReadResponseQueueTest.cpp
    lib/Transforms/BlockDevReadResponseQueue.cpp lib/Transforms/BlockDevDataQueue.cpp)
  target_compile_features(goldengate-blockdev-read-response-queue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-read-response-queue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-read-response-queue-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-read-response-queue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-read-response-queue COMMAND goldengate-blockdev-read-response-queue-test)
  add_executable(goldengate-blockdev-data-queue-test
    test/Transforms/BlockDevDataQueueTest.cpp lib/Transforms/BlockDevDataQueue.cpp)
  target_compile_features(goldengate-blockdev-data-queue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-data-queue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-data-queue-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-data-queue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-data-queue COMMAND goldengate-blockdev-data-queue-test)
  add_executable(goldengate-blockdev-request-queue-test
    test/Transforms/BlockDevRequestQueueTest.cpp lib/Transforms/BlockDevRequestQueue.cpp)
  target_compile_features(goldengate-blockdev-request-queue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-request-queue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-request-queue-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-request-queue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-request-queue COMMAND goldengate-blockdev-request-queue-test)
  add_executable(goldengate-blockdev-token-test
    test/Transforms/BlockDevTokenEngineTest.cpp lib/Transforms/BlockDevTokenEngine.cpp
  lib/Transforms/BlockDevInstances.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-blockdev-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-token-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-token COMMAND goldengate-blockdev-token-test)
  add_executable(goldengate-dmi-binding-test
    test/Transforms/DMIBridgeBindingTest.cpp lib/Transforms/DMIBridge.cpp
    lib/Transforms/DMIBridgeBinding.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-dmi-binding-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-dmi-binding-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-dmi-binding-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-dmi-binding-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-dmi-binding COMMAND goldengate-dmi-binding-test)
  add_executable(goldengate-dmi-bridge-test
    test/Transforms/DMIBridgeTest.cpp lib/Transforms/DMIBridge.cpp)
  target_compile_features(goldengate-dmi-bridge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-dmi-bridge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-dmi-bridge-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-dmi-bridge-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-dmi-bridge COMMAND goldengate-dmi-bridge-test)
  add_executable(goldengate-tsi-mmio-test
    test/Transforms/TSIMMIOBankTest.cpp lib/Transforms/TSIMMIOBank.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-tsi-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tsi-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tsi-mmio-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-tsi-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tsi-mmio COMMAND goldengate-tsi-mmio-test)
  add_executable(goldengate-tsi-word-queues-test
    test/Transforms/TSIWordQueuesTest.cpp lib/Transforms/TSIWordQueues.cpp)
  target_compile_features(goldengate-tsi-word-queues-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tsi-word-queues-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tsi-word-queues-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-tsi-word-queues-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tsi-word-queues COMMAND goldengate-tsi-word-queues-test)
  add_executable(goldengate-tsi-multi-test
    test/Transforms/TSIMultiTest.cpp lib/Transforms/TSITokenEngine.cpp
    lib/Transforms/TSIWordQueues.cpp lib/Transforms/TSIMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-tsi-multi-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tsi-multi-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tsi-multi-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-tsi-multi-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tsi-multi COMMAND goldengate-tsi-multi-test)
  add_executable(goldengate-tsi-token-test
    test/Transforms/TSITokenEngineTest.cpp lib/Transforms/TSITokenEngine.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-tsi-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tsi-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tsi-token-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-tsi-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tsi-token COMMAND goldengate-tsi-token-test)
  add_executable(goldengate-simulation-master-control-test
    test/Transforms/SimulationMasterControlTest.cpp
    lib/Transforms/SimulationMasterControl.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-simulation-master-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-simulation-master-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-simulation-master-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-simulation-master-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-simulation-master-control COMMAND goldengate-simulation-master-control-test)
  add_executable(goldengate-control-master-test
    test/Transforms/ControlMasterTest.cpp lib/Transforms/SimulationMasterControl.cpp)
  target_compile_features(goldengate-control-master-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-master-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-master-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-master-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-master COMMAND goldengate-control-master-test)
  add_executable(goldengate-fased-host-memory-test
    test/Transforms/FASEDHostMemoryTest.cpp lib/Transforms/FASEDHostMemory.cpp lib/Transforms/FASEDHostWidthAdapter.cpp)
  target_compile_features(goldengate-fased-host-memory-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-host-memory-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-host-memory-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-host-memory-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-host-memory COMMAND goldengate-fased-host-memory-test)
  add_executable(goldengate-host-memory-read-responses-test
    test/Transforms/HostMemoryReadResponsesTest.cpp lib/Transforms/HostMemoryReadResponses.cpp
    lib/Transforms/HostMemoryReadArbiter.cpp lib/Transforms/HostMemoryWriteResponses.cpp
    lib/Transforms/HostMemoryWriteArbiter.cpp)
  target_compile_features(goldengate-host-memory-read-responses-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-read-responses-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-read-responses-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-read-responses-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-read-responses COMMAND goldengate-host-memory-read-responses-test)
  add_executable(goldengate-host-memory-read-arbiter-test
    test/Transforms/HostMemoryReadArbiterTest.cpp lib/Transforms/HostMemoryReadArbiter.cpp
    lib/Transforms/HostMemoryWriteResponses.cpp lib/Transforms/HostMemoryWriteArbiter.cpp)
  target_compile_features(goldengate-host-memory-read-arbiter-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-read-arbiter-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-read-arbiter-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-read-arbiter-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-read-arbiter COMMAND goldengate-host-memory-read-arbiter-test)
  add_executable(goldengate-host-memory-write-responses-test
    test/Transforms/HostMemoryWriteResponsesTest.cpp lib/Transforms/HostMemoryWriteResponses.cpp
    lib/Transforms/HostMemoryWriteArbiter.cpp)
  target_compile_features(goldengate-host-memory-write-responses-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-write-responses-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-write-responses-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-write-responses-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-write-responses COMMAND goldengate-host-memory-write-responses-test)
  add_executable(goldengate-host-memory-write-arbiter-test
    test/Transforms/HostMemoryWriteArbiterTest.cpp lib/Transforms/HostMemoryWriteArbiter.cpp)
  target_compile_features(goldengate-host-memory-write-arbiter-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-write-arbiter-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-write-arbiter-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-write-arbiter-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-write-arbiter COMMAND goldengate-host-memory-write-arbiter-test)
  add_executable(goldengate-cpu-stream-port-test
    test/Transforms/CPUStreamPortTest.cpp lib/Transforms/CPUStreamPort.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Transforms/CPUStreamWrite.cpp)
  target_compile_features(goldengate-cpu-stream-port-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-port-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-port-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-port-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-port COMMAND goldengate-cpu-stream-port-test)
  add_executable(goldengate-fpga-top-shell-test
    test/Transforms/FPGATopShellTest.cpp lib/Transforms/FPGATopShell.cpp
    lib/Transforms/CPUStreamRead.cpp)
  target_compile_features(goldengate-fpga-top-shell-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fpga-top-shell-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fpga-top-shell-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fpga-top-shell-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fpga-top-shell COMMAND goldengate-fpga-top-shell-test)
  add_executable(goldengate-f1-shim-test
    test/Transforms/F1ShimTest.cpp lib/Transforms/F1Shim.cpp lib/Transforms/FPGATopShell.cpp
    lib/Support/AnnotationEmission.cpp)
  target_compile_features(goldengate-f1-shim-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-f1-shim-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-f1-shim-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-f1-shim-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-f1-shim COMMAND goldengate-f1-shim-test)
  add_executable(goldengate-vitis-shim-test
    test/Transforms/VitisShimTest.cpp lib/Transforms/VitisShim.cpp)
  target_compile_features(goldengate-vitis-shim-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-vitis-shim-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-vitis-shim-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-vitis-shim-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-vitis-shim COMMAND goldengate-vitis-shim-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Inputs/VitisShim
    ${CMAKE_CURRENT_BINARY_DIR}/vitis-shim-reference)
  add_executable(goldengate-host-memory-port-test
    test/Transforms/HostMemoryPortTest.cpp lib/Transforms/HostMemoryPort.cpp
    lib/Transforms/HostMemoryOutputBuffer.cpp)
  target_compile_features(goldengate-host-memory-port-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-port-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-port-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-port-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-port COMMAND goldengate-host-memory-port-test)
  add_executable(goldengate-host-memory-output-buffer-test
    test/Transforms/HostMemoryOutputBufferTest.cpp lib/Transforms/HostMemoryOutputBuffer.cpp)
  target_compile_features(goldengate-host-memory-output-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-output-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-output-buffer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-output-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-output-buffer COMMAND goldengate-host-memory-output-buffer-test)
  add_executable(goldengate-fased-host-memory-buffer-test
    test/Transforms/FASEDHostMemoryBufferTest.cpp lib/Transforms/FASEDHostMemoryBuffer.cpp
    lib/Transforms/FASEDReadDeinterleaver.cpp lib/Transforms/FASEDAddressTranslation.cpp)
  target_compile_features(goldengate-fased-host-memory-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-host-memory-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-host-memory-buffer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-host-memory-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-host-memory-buffer COMMAND goldengate-fased-host-memory-buffer-test)
  add_executable(goldengate-fased-read-deinterleaver-test
    test/Transforms/FASEDReadDeinterleaverTest.cpp lib/Transforms/FASEDReadDeinterleaver.cpp
    lib/Transforms/FASEDAddressTranslation.cpp)
  target_compile_features(goldengate-fased-read-deinterleaver-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-read-deinterleaver-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-read-deinterleaver-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-read-deinterleaver-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-read-deinterleaver COMMAND goldengate-fased-read-deinterleaver-test)
  add_executable(goldengate-fased-address-translation-test
    test/Transforms/FASEDAddressTranslationTest.cpp lib/Transforms/FASEDAddressTranslation.cpp)
  target_compile_features(goldengate-fased-address-translation-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-address-translation-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-address-translation-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-address-translation-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-address-translation COMMAND goldengate-fased-address-translation-test)
  add_executable(goldengate-fased-read-translation-test
    test/Transforms/FASEDReadTranslationTest.cpp
    lib/Transforms/FASEDReadBuffer.cpp lib/Transforms/FASEDReadScheduler.cpp
    lib/Support/SimulatorRTL.cpp lib/Transforms/LowerTypes.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fased-read-translation-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-read-translation-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-read-translation-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-read-translation-test PRIVATE
    CIRCTFirtool CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-read-translation COMMAND goldengate-fased-read-translation-test)
  add_executable(goldengate-simulation-master-test
    test/Transforms/SimulationMasterTest.cpp lib/Transforms/SimulationMaster.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-simulation-master-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-simulation-master-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-simulation-master-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-simulation-master-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-simulation-master COMMAND goldengate-simulation-master-test)
  add_executable(goldengate-control-write-tracker-test
    test/Transforms/ControlWriteTrackerTest.cpp
    lib/Transforms/ControlWriteTracker.cpp
    lib/Transforms/ControlTransactionTracker.cpp)
  target_compile_features(goldengate-control-write-tracker-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-write-tracker-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-write-tracker-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-write-tracker-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-write-tracker COMMAND goldengate-control-write-tracker-test)
  add_executable(goldengate-control-write-arbiter-test
    test/Transforms/ControlWriteArbiterTest.cpp
    lib/Transforms/ControlWriteArbiter.cpp)
  target_compile_features(goldengate-control-write-arbiter-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-write-arbiter-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-write-arbiter-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-write-arbiter-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-write-arbiter COMMAND goldengate-control-write-arbiter-test)
  add_executable(goldengate-control-read-arbiter-test
    test/Transforms/ControlReadArbiterTest.cpp
    lib/Transforms/ControlReadArbiter.cpp)
  target_compile_features(goldengate-control-read-arbiter-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-read-arbiter-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-read-arbiter-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-read-arbiter-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-read-arbiter COMMAND goldengate-control-read-arbiter-test)
  add_executable(goldengate-control-read-tracker-test
    test/Transforms/ControlReadTrackerTest.cpp
    lib/Transforms/ControlReadTracker.cpp
    lib/Transforms/ControlTransactionTracker.cpp)
  target_compile_features(goldengate-control-read-tracker-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-read-tracker-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-read-tracker-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-read-tracker-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-read-tracker COMMAND goldengate-control-read-tracker-test)
  add_executable(goldengate-control-read-dispatch-test
    test/Transforms/ControlReadDispatchTest.cpp
    lib/Transforms/ControlReadDispatch.cpp)
  target_compile_features(goldengate-control-read-dispatch-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-read-dispatch-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-read-dispatch-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-read-dispatch-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-read-dispatch COMMAND goldengate-control-read-dispatch-test)
  add_executable(goldengate-control-widget-writes-test
    test/Transforms/ControlWidgetWritesTest.cpp
    lib/Transforms/ControlWidgetWrites.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-control-widget-writes-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-widget-writes-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-widget-writes-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-widget-writes-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-widget-writes COMMAND goldengate-control-widget-writes-test)
  add_executable(goldengate-pipe-channel-test
    test/Transforms/FAMEPipeChannelTest.cpp
    lib/Transforms/FAMEPipeChannel.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-pipe-channel-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-pipe-channel-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-pipe-channel-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-pipe-channel-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-pipe-channel COMMAND goldengate-pipe-channel-test)
  if(Python3_Interpreter_FOUND AND GOLDENGATE_ASSERT_FIRTOOL AND GOLDENGATE_ASSERT_VERILATOR)
    add_test(NAME goldengate-dmi-bridge-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/DMIBridgeRTLTest.py
        --native-test $<TARGET_FILE:goldengate-dmi-bridge-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/dmi-bridge-source-rtl)
    set_tests_properties(goldengate-dmi-bridge-source-rtl PROPERTIES TIMEOUT 600)
    add_test(NAME goldengate-bridge-loopback-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEBridgeLoopbackRTLTest.py
        --native-test $<TARGET_FILE:goldengate-pipe-channel-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/bridge-loopback-source-rtl)
    set_tests_properties(goldengate-bridge-loopback-source-rtl PROPERTIES TIMEOUT 600)
  endif()
  add_executable(goldengate-pipe-fanout-test
    test/Transforms/FAMEPipeFanoutTest.cpp
    lib/Transforms/RemainingFanout.cpp
    lib/Transforms/FAMEPipeChannel.cpp
    lib/Transforms/FAMEClockChannel.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-pipe-fanout-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-pipe-fanout-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-pipe-fanout-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-pipe-fanout-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-pipe-fanout COMMAND goldengate-pipe-fanout-test)
  add_test(NAME goldengate-target-pipe-fanout COMMAND goldengate-pipe-fanout-test target)
  add_executable(goldengate-remaining-fanout-test
    test/Transforms/RemainingFanoutTest.cpp
    lib/Transforms/RemainingFanout.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-remaining-fanout-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-remaining-fanout-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-remaining-fanout-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-remaining-fanout-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-remaining-fanout COMMAND goldengate-remaining-fanout-test)
  add_executable(goldengate-ready-valid-channel-test
    test/Transforms/FAMEReadyValidChannelTest.cpp
    lib/Transforms/FAMEReadyValidChannel.cpp
    lib/Transforms/FAMEPipeChannel.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-ready-valid-channel-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-ready-valid-channel-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-ready-valid-channel-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-ready-valid-channel-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-ready-valid-channel COMMAND goldengate-ready-valid-channel-test)
  add_executable(goldengate-clock-channel-test
    test/Transforms/FAMEClockChannelTest.cpp
    lib/Transforms/FAMEClockChannel.cpp
    lib/Transforms/SingleClockBridge.cpp
    lib/Transforms/RationalClockTokenGenerator.cpp
    lib/Transforms/FAMEPipeChannel.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-clock-channel-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-clock-channel-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-clock-channel-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-clock-channel-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-clock-channel COMMAND goldengate-clock-channel-test)
  add_executable(goldengate-rational-clock-token-test
    test/Transforms/RationalClockTokenGeneratorTest.cpp
    lib/Transforms/RationalClockTokenGenerator.cpp)
  target_compile_features(goldengate-rational-clock-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-rational-clock-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-rational-clock-token-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-rational-clock-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-rational-clock-token COMMAND goldengate-rational-clock-token-test)
  add_executable(goldengate-single-clock-bridge-test
    test/Transforms/SingleClockBridgeTest.cpp
    lib/Transforms/SingleClockBridge.cpp
    lib/Transforms/RationalClockTokenGenerator.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-single-clock-bridge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-single-clock-bridge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-single-clock-bridge-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-single-clock-bridge-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-single-clock-bridge COMMAND goldengate-single-clock-bridge-test)
  add_executable(goldengate-clock-bridge-control-test
    test/Transforms/ClockBridgeControlTest.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-clock-bridge-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-clock-bridge-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-clock-bridge-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-clock-bridge-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-clock-bridge-control COMMAND goldengate-clock-bridge-control-test)
  add_executable(goldengate-blockdev-control-test
    test/Transforms/BlockDevControlTest.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-blockdev-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-blockdev-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-blockdev-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-blockdev-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-blockdev-control COMMAND goldengate-blockdev-control-test)
  add_executable(goldengate-fased-control-test
    test/Transforms/FASEDControlTest.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-fased-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-control COMMAND goldengate-fased-control-test)
  add_executable(goldengate-reset-pulse-bridge-test
    test/Transforms/ResetPulseBridgeTest.cpp
    lib/Transforms/ResetPulseBridge.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-reset-pulse-bridge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-reset-pulse-bridge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-reset-pulse-bridge-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-reset-pulse-bridge-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-reset-pulse-bridge COMMAND goldengate-reset-pulse-bridge-test)
  add_executable(goldengate-uart-serial-test
    test/Transforms/UARTSerialEngineTest.cpp
    lib/Transforms/UARTSerialEngine.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-uart-serial-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-uart-serial-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-uart-serial-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-uart-serial-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-uart-serial COMMAND goldengate-uart-serial-test)
  add_executable(goldengate-uart-byte-queues-test
    test/Transforms/UARTByteQueuesTest.cpp
    lib/Transforms/UARTByteQueues.cpp)
  target_compile_features(goldengate-uart-byte-queues-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-uart-byte-queues-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-uart-byte-queues-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-uart-byte-queues-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-uart-byte-queues COMMAND goldengate-uart-byte-queues-test)
  add_executable(goldengate-uart-mmio-test
    test/Transforms/UARTMMIOBankTest.cpp
    lib/Transforms/UARTMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-uart-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-uart-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-uart-mmio-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-uart-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-uart-mmio COMMAND goldengate-uart-mmio-test)
  add_executable(goldengate-uart-multi-test
    test/Transforms/UARTMultiTest.cpp
    lib/Transforms/UARTSerialEngine.cpp lib/Transforms/UARTByteQueues.cpp
    lib/Transforms/UARTMMIOBank.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-uart-multi-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-uart-multi-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-uart-multi-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-uart-multi-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-uart-multi COMMAND goldengate-uart-multi-test)
  add_executable(goldengate-fased-control-banks-test
    test/Transforms/FASEDControlBanksTest.cpp lib/Transforms/FASEDControlBanks.cpp
    lib/Transforms/FASEDLatencyRegisters.cpp lib/Transforms/FASEDRequestLimits.cpp
    lib/Transforms/FASEDFunctionalModelRegister.cpp lib/Transforms/FASEDResponseErrors.cpp
    lib/Transforms/FASEDStatistics.cpp lib/Transforms/FASEDHistograms.cpp
    lib/Transforms/FASEDFRFCFSMMIO.cpp lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-fased-control-banks-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-control-banks-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-control-banks-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-control-banks-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-control-banks COMMAND goldengate-fased-control-banks-test)
  add_executable(goldengate-host-memory-allocation-test test/Transforms/HostMemoryAllocationTest.cpp)
  target_compile_features(goldengate-host-memory-allocation-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-allocation-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-allocation-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-allocation-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-allocation
    COMMAND goldengate-host-memory-allocation-test
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/HostMemoryAllocation/oracle.json)
  add_executable(goldengate-peek-poke-cycle-test
    test/Transforms/PeekPokeCycleEngineTest.cpp
    lib/Transforms/PeekPokeCycleEngine.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-peek-poke-cycle-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-peek-poke-cycle-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-peek-poke-cycle-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-peek-poke-cycle-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-peek-poke-cycle COMMAND goldengate-peek-poke-cycle-test)
  add_executable(goldengate-peek-poke-mmio-test
    test/Transforms/PeekPokeMMIOBankTest.cpp
    lib/Transforms/PeekPokeMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-peek-poke-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-peek-poke-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-peek-poke-mmio-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-peek-poke-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-peek-poke-mmio COMMAND goldengate-peek-poke-mmio-test)
  add_executable(goldengate-cospike-empty-control-test
    test/Transforms/CospikeEmptyControlTest.cpp lib/Transforms/CospikeEmptyControl.cpp)
  target_compile_features(goldengate-cospike-empty-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cospike-empty-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cospike-empty-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cospike-empty-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cospike-empty-control COMMAND goldengate-cospike-empty-control-test)
  add_executable(goldengate-cospike-driver-header-test
    test/Support/CospikeDriverHeaderTest.cpp
    lib/Support/CospikeDriverHeader.cpp lib/Support/CospikeHeader.cpp
    lib/Transforms/CospikeTokenEngine.cpp lib/Transforms/CospikeBoundary.cpp
    lib/Transforms/CospikeStreamQueue.cpp lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/EmptyCPUStreamWrite.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-cospike-driver-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cospike-driver-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cospike-driver-header-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cospike-driver-header-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cospike-driver-header COMMAND goldengate-cospike-driver-header-test)
  add_executable(goldengate-cospike-header-test
    test/Support/CospikeHeaderTest.cpp lib/Support/CospikeHeader.cpp)
  target_compile_features(goldengate-cospike-header-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cospike-header-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cospike-header-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cospike-header-test PRIVATE
    MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cospike-header COMMAND goldengate-cospike-header-test)
  add_executable(goldengate-cospike-boundary-test
    test/Transforms/CospikeBoundaryTest.cpp
    lib/Transforms/CospikeBoundary.cpp
    lib/Transforms/CospikeTokenEngine.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-cospike-boundary-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cospike-boundary-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cospike-boundary-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cospike-boundary-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cospike-boundary COMMAND goldengate-cospike-boundary-test)
  add_executable(goldengate-cospike-token-test
    test/Transforms/CospikeTokenEngineTest.cpp
    lib/Transforms/CospikeTokenEngine.cpp)
  target_compile_features(goldengate-cospike-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cospike-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cospike-token-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cospike-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cospike-token COMMAND goldengate-cospike-token-test)
  add_executable(goldengate-tracerv-token-test
    test/Transforms/TracerVTokenEngineTest.cpp
    lib/Transforms/TracerVTokenEngine.cpp
    lib/Transforms/TracerVTriggerConfig.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-tracerv-token-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tracerv-token-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tracerv-token-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-tracerv-token-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tracerv-token COMMAND goldengate-tracerv-token-test)
  add_executable(goldengate-tracerv-stream-queue-test
    test/Transforms/TracerVStreamQueueTest.cpp
    lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/TracerVStreamQueue.cpp)
  target_compile_features(goldengate-tracerv-stream-queue-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-tracerv-stream-queue-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-tracerv-stream-queue-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-tracerv-stream-queue-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-tracerv-stream-queue COMMAND goldengate-tracerv-stream-queue-test)
  add_executable(goldengate-cpu-stream-read-test
    test/Transforms/CPUStreamReadTest.cpp
    lib/Transforms/CPUStreamRead.cpp)
  target_compile_features(goldengate-cpu-stream-read-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-read-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-read-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-read-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-read COMMAND goldengate-cpu-stream-read-test)
  add_executable(goldengate-f2-cpu-stream-word-read-test
    test/Transforms/F2CPUStreamWordReadTest.cpp
    lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-f2-cpu-stream-word-read-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-f2-cpu-stream-word-read-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-f2-cpu-stream-word-read-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-f2-cpu-stream-word-read-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-f2-cpu-stream-word-read COMMAND goldengate-f2-cpu-stream-word-read-test)
  add_executable(goldengate-empty-cpu-stream-write-test
    test/Transforms/EmptyCPUStreamWriteTest.cpp
    lib/Transforms/EmptyCPUStreamWrite.cpp)
  target_compile_features(goldengate-empty-cpu-stream-write-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-empty-cpu-stream-write-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-empty-cpu-stream-write-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-empty-cpu-stream-write-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-empty-cpu-stream-write COMMAND goldengate-empty-cpu-stream-write-test)
  add_executable(goldengate-cpu-stream-write-buffer-test
    test/Transforms/CPUStreamWriteBufferTest.cpp
    lib/Transforms/CPUStreamWriteBuffer.cpp
    lib/Transforms/CPUStreamReadBuffer.cpp
    lib/Transforms/CPUStreamResponseBuffer.cpp
    lib/Transforms/CPUStreamWriteResponseBuffer.cpp)
  target_compile_features(goldengate-cpu-stream-write-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-write-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-write-buffer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-write-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-write-buffer COMMAND goldengate-cpu-stream-write-buffer-test)
  add_executable(goldengate-cpu-stream-read-buffer-test
    test/Transforms/CPUStreamReadBufferTest.cpp
    lib/Transforms/CPUStreamReadBuffer.cpp
    lib/Transforms/CPUStreamWriteBuffer.cpp)
  target_compile_features(goldengate-cpu-stream-read-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-read-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-read-buffer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-read-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-read-buffer COMMAND goldengate-cpu-stream-read-buffer-test)
  add_executable(goldengate-cpu-stream-response-buffer-test
    test/Transforms/CPUStreamResponseBufferTest.cpp
    lib/Transforms/CPUStreamResponseBuffer.cpp)
  target_compile_features(goldengate-cpu-stream-response-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-response-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-response-buffer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-response-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-response-buffer COMMAND goldengate-cpu-stream-response-buffer-test)
  add_executable(goldengate-cpu-stream-write-response-buffer-test
    test/Transforms/CPUStreamWriteResponseBufferTest.cpp
    lib/Transforms/CPUStreamWriteResponseBuffer.cpp)
  target_compile_features(goldengate-cpu-stream-write-response-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-write-response-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-write-response-buffer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-write-response-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-write-response-buffer COMMAND goldengate-cpu-stream-write-response-buffer-test)
  add_executable(goldengate-loadmem-writer-test
    test/Transforms/LoadMemWriterTest.cpp
    lib/Transforms/LoadMemWriter.cpp)
  target_compile_features(goldengate-loadmem-writer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-writer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-writer-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-writer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-writer COMMAND goldengate-loadmem-writer-test)
  add_executable(goldengate-loadmem-requests-test
    test/Transforms/LoadMemRequestsTest.cpp
    lib/Transforms/LoadMemRequests.cpp)
  target_compile_features(goldengate-loadmem-requests-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-requests-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-requests-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-requests-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-requests COMMAND goldengate-loadmem-requests-test)
  add_executable(goldengate-loadmem-write-mmio-test
    test/Transforms/LoadMemWriteMMIOTest.cpp
    lib/Transforms/LoadMemWriteMMIO.cpp)
  target_compile_features(goldengate-loadmem-write-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-write-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-write-mmio-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-write-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-write-mmio COMMAND goldengate-loadmem-write-mmio-test)
  add_executable(goldengate-loadmem-write-data-test
    test/Transforms/LoadMemWriteDataTest.cpp
    lib/Transforms/LoadMemWriteData.cpp)
  target_compile_features(goldengate-loadmem-write-data-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-write-data-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-write-data-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-write-data-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-write-data COMMAND goldengate-loadmem-write-data-test)
  add_executable(goldengate-loadmem-read-requests-test
    test/Transforms/LoadMemReadRequestsTest.cpp
    lib/Transforms/LoadMemReadRequests.cpp)
  target_compile_features(goldengate-loadmem-read-requests-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-read-requests-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-read-requests-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-read-requests-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-read-requests COMMAND goldengate-loadmem-read-requests-test)
  add_executable(goldengate-loadmem-read-data-test
    test/Transforms/LoadMemReadDataTest.cpp
    lib/Transforms/LoadMemReadData.cpp)
  target_compile_features(goldengate-loadmem-read-data-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-loadmem-read-data-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-loadmem-read-data-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-loadmem-read-data-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-loadmem-read-data COMMAND goldengate-loadmem-read-data-test)
  add_executable(goldengate-control-error-slave-test
    test/Transforms/ControlErrorSlaveTest.cpp
    lib/Transforms/ControlErrorSlave.cpp)
  target_compile_features(goldengate-control-error-slave-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-error-slave-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-error-slave-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-error-slave-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-error-slave COMMAND goldengate-control-error-slave-test)
  add_executable(goldengate-control-region-geometry-test
    test/Transforms/ControlRegionGeometryTest.cpp
    lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/ControlErrorSlave.cpp
    lib/Transforms/ControlWriteRoute.cpp
    lib/Transforms/ControlWriteDispatch.cpp
    lib/Transforms/ControlReadDispatch.cpp
    lib/Transforms/ControlReadTracker.cpp
    lib/Transforms/ControlReadArbiter.cpp
    lib/Transforms/ControlWriteArbiter.cpp
    lib/Transforms/ControlWriteTracker.cpp
    lib/Transforms/ControlTransactionTracker.cpp)
  target_compile_features(goldengate-control-region-geometry-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-region-geometry-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-region-geometry-test PRIVATE
    ${CIRCT_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(goldengate-control-region-geometry-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport)
  add_test(NAME goldengate-control-region-geometry COMMAND goldengate-control-region-geometry-test)
  add_executable(goldengate-control-address-decode-test
    test/Transforms/ControlAddressDecodeTest.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-control-address-decode-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-address-decode-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-address-decode-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-address-decode-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-address-decode COMMAND goldengate-control-address-decode-test)
  add_executable(goldengate-control-write-route-test
    test/Transforms/ControlWriteRouteTest.cpp
    lib/Transforms/ControlWriteRoute.cpp)
  target_compile_features(goldengate-control-write-route-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-write-route-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-write-route-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-write-route-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-write-route COMMAND goldengate-control-write-route-test)
  add_executable(goldengate-control-write-dispatch-test
    test/Transforms/ControlWriteDispatchTest.cpp
    lib/Transforms/ControlWriteDispatch.cpp)
  target_compile_features(goldengate-control-write-dispatch-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-write-dispatch-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-write-dispatch-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-write-dispatch-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-write-dispatch COMMAND goldengate-control-write-dispatch-test)
  add_executable(goldengate-cpu-stream-count-bank-test
    test/Transforms/CPUStreamCountBankTest.cpp
    lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-cpu-stream-count-bank-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-count-bank-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-count-bank-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-count-bank-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-count-bank COMMAND goldengate-cpu-stream-count-bank-test)
  add_executable(goldengate-cpu-stream-multi-read-test
    test/Transforms/CPUStreamMultiReadTest.cpp
    lib/Transforms/CPUStreamRead.cpp)
  target_compile_features(goldengate-cpu-stream-multi-read-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-multi-read-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-multi-read-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-multi-read-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-multi-read COMMAND goldengate-cpu-stream-multi-read-test)
  add_executable(goldengate-annotation-target-index-test
    test/Analysis/AnnotationTargetIndexTest.cpp
    lib/Analysis/ChannelAnalysis.cpp lib/Analysis/ModelAnalysis.cpp
    lib/Analysis/HierarchyAnalysis.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-annotation-target-index-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-annotation-target-index-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-annotation-target-index-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-annotation-target-index-test PRIVATE
    CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-annotation-target-index COMMAND goldengate-annotation-target-index-test)
  add_executable(goldengate-fame-output-selection-test
    test/Analysis/FAMEOutputSelectionTest.cpp
    lib/Analysis/FAMEOutputSelection.cpp lib/Analysis/FAMEPortAnalysis.cpp
    lib/Analysis/ChannelAnalysis.cpp lib/Analysis/ModelAnalysis.cpp
    lib/Analysis/HierarchyAnalysis.cpp lib/Analysis/CombDependencyAnalysis.cpp
    lib/Transforms/FAMEOutputChannel.cpp
    lib/Transforms/WrapTop.cpp lib/Transforms/LowerTypes.cpp
    lib/Transforms/InferModelPorts.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fame-output-selection-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-output-selection-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-output-selection-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-output-selection-test PRIVATE
    CIRCTFIRRTL CIRCTFIRRTLTransforms CIRCTHW CIRCTSupport
    MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fame-output-selection COMMAND goldengate-fame-output-selection-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-token-queues-test
    test/Transforms/NICTokenQueuesTest.cpp lib/Transforms/NICTokenQueues.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-nic-token-queues-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-token-queues-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-token-queues-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-token-queues-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-token-queues COMMAND goldengate-nic-token-queues-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-packet-adapters-test
    test/Transforms/NICPacketAdaptersTest.cpp lib/Transforms/NICPacketAdapters.cpp)
  target_compile_features(goldengate-nic-packet-adapters-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-packet-adapters-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-packet-adapters-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-packet-adapters-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-packet-adapters COMMAND goldengate-nic-packet-adapters-test)
  add_executable(goldengate-nic-multi-widget-pipeline-test
    test/Transforms/NICMultiWidgetPipelineTest.cpp lib/Transforms/NICPacketAdapters.cpp
    lib/Transforms/NICCPUStreamQueues.cpp lib/Transforms/CPUStreamQueue.cpp)
  target_compile_features(goldengate-nic-multi-widget-pipeline-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-multi-widget-pipeline-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-multi-widget-pipeline-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-multi-widget-pipeline-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-multi-widget-pipeline COMMAND goldengate-nic-multi-widget-pipeline-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-cpu-stream-queues-test
    test/Transforms/NICCPUStreamQueuesTest.cpp lib/Transforms/NICCPUStreamQueues.cpp
    lib/Transforms/CPUStreamQueue.cpp)
  target_compile_features(goldengate-nic-cpu-stream-queues-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-cpu-stream-queues-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-cpu-stream-queues-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-cpu-stream-queues-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-cpu-stream-queues COMMAND goldengate-nic-cpu-stream-queues-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-cpu-stream-catalog-test
    test/Transforms/CPUStreamCatalogTest.cpp lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/CospikeStreamQueue.cpp
    lib/Transforms/EmptyCPUStreamWrite.cpp
    lib/Transforms/CPUStreamWrite.cpp
    lib/Transforms/CPUStreamCountBank.cpp lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/NICCPUStreamQueues.cpp)
  target_compile_features(goldengate-cpu-stream-catalog-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-catalog-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-catalog-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-catalog-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-catalog COMMAND goldengate-cpu-stream-catalog-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-mmio-test
    test/Transforms/NICMMIOBankTest.cpp lib/Transforms/NICMMIOBank.cpp)
  target_compile_features(goldengate-nic-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-mmio-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-mmio COMMAND goldengate-nic-mmio-test)
  add_executable(goldengate-nic-multi-mmio-test
    test/Transforms/NICMultiMMIOTest.cpp lib/Transforms/NICMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-nic-multi-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-multi-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-multi-mmio-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-multi-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-multi-mmio COMMAND goldengate-nic-multi-mmio-test)
  add_executable(goldengate-nic-control-test
    test/Transforms/NICControlTest.cpp lib/Transforms/NICMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-nic-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-control COMMAND goldengate-nic-control-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-cpu-stream-write-test
    test/Transforms/CPUStreamWriteTest.cpp lib/Transforms/CPUStreamWrite.cpp)
  target_compile_features(goldengate-cpu-stream-write-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-cpu-stream-write-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-cpu-stream-write-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-cpu-stream-write-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-cpu-stream-write COMMAND goldengate-cpu-stream-write-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-cpu-stream-control-test
    test/Transforms/NICCPUStreamControlTest.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/CPUStreamCountBank.cpp lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-nic-cpu-stream-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-cpu-stream-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-cpu-stream-control-test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-cpu-stream-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-cpu-stream-control COMMAND goldengate-nic-cpu-stream-control-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fased-refresh-unit-test
    test/Transforms/FASEDRefreshUnitTest.cpp lib/Transforms/FASEDRefreshUnit.cpp)
  target_compile_features(goldengate-fased-refresh-unit-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-refresh-unit-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-refresh-unit-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-refresh-unit-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-refresh-unit COMMAND goldengate-fased-refresh-unit-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fased-collapsing-buffer-test
    test/Transforms/FASEDCollapsingBufferTest.cpp lib/Transforms/FASEDCollapsingBuffer.cpp)
  target_compile_features(goldengate-fased-collapsing-buffer-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-collapsing-buffer-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-collapsing-buffer-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-collapsing-buffer-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-collapsing-buffer COMMAND goldengate-fased-collapsing-buffer-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fased-frfcfs-command-scheduler-test
    test/Transforms/FASEDFRFCFSCommandSchedulerTest.cpp
    lib/Transforms/FASEDFRFCFSCommandScheduler.cpp
    lib/Transforms/FASEDRankStateTracker.cpp lib/Transforms/FASEDBankStateTracker.cpp
    lib/Transforms/FASEDRefreshUnit.cpp lib/Transforms/FASEDCollapsingBuffer.cpp)
  target_compile_features(goldengate-fased-frfcfs-command-scheduler-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-frfcfs-command-scheduler-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-frfcfs-command-scheduler-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-frfcfs-command-scheduler-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-frfcfs-command-scheduler COMMAND goldengate-fased-frfcfs-command-scheduler-test)
  foreach(component IN ITEMS dram-backend unified-transaction-scheduler frfcfs-controller)
    if(component STREQUAL "dram-backend")
      set(component_source FASEDDRAMBackend)
      set(component_dependencies "")
    elseif(component STREQUAL "unified-transaction-scheduler")
      set(component_source FASEDUnifiedTransactionScheduler)
      set(component_dependencies "")
    else()
      set(component_source FASEDFRFCFSController)
      set(component_dependencies
        lib/Transforms/FASEDDRAMBackend.cpp
        lib/Transforms/FASEDUnifiedTransactionScheduler.cpp
        lib/Transforms/FASEDFRFCFSCommandScheduler.cpp
        lib/Transforms/FASEDRankStateTracker.cpp lib/Transforms/FASEDBankStateTracker.cpp
        lib/Transforms/FASEDRefreshUnit.cpp lib/Transforms/FASEDCollapsingBuffer.cpp)
    endif()
    add_executable(goldengate-fased-${component}-test
      test/Transforms/${component_source}Test.cpp
      lib/Transforms/${component_source}.cpp ${component_dependencies})
    target_compile_features(goldengate-fased-${component}-test PRIVATE cxx_std_17)
    target_compile_options(goldengate-fased-${component}-test PRIVATE -fno-rtti)
    target_include_directories(goldengate-fased-${component}-test PRIVATE
      include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
    target_link_libraries(goldengate-fased-${component}-test PRIVATE
      CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport)
    add_test(NAME goldengate-fased-${component}
      COMMAND goldengate-fased-${component}-test)
  endforeach()

endif()

if(BUILD_TESTING)
  add_executable(goldengate-fased-latency-pipe-timing-model-test
    test/Transforms/FASEDLatencyPipeTimingModelTest.cpp
    lib/Transforms/FASEDLatencyPipeTimingModel.cpp
    lib/Transforms/FASEDAXI4Releaser.cpp lib/Transforms/FASEDLLCModel.cpp
    lib/Transforms/FASEDLLCMetadata.cpp lib/Transforms/FASEDLLCMSHRTable.cpp)
  target_compile_features(goldengate-fased-latency-pipe-timing-model-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-latency-pipe-timing-model-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-latency-pipe-timing-model-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-latency-pipe-timing-model-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-latency-pipe-timing-model
    COMMAND goldengate-fased-latency-pipe-timing-model-test)
  foreach(component IN ITEMS llc-metadata llc-mshr-table llc-model axi4-releaser timing-monitor frfcfs-timing-model)
    if(component STREQUAL "llc-metadata")
      set(component_source FASEDLLCMetadata)
      set(component_dependencies "")
    elseif(component STREQUAL "llc-mshr-table")
      set(component_source FASEDLLCMSHRTable)
      set(component_dependencies "")
    elseif(component STREQUAL "llc-model")
      set(component_source FASEDLLCModel)
      set(component_dependencies lib/Transforms/FASEDLLCMetadata.cpp lib/Transforms/FASEDLLCMSHRTable.cpp)
    elseif(component STREQUAL "axi4-releaser")
      set(component_source FASEDAXI4Releaser)
      set(component_dependencies "")
    elseif(component STREQUAL "timing-monitor")
      set(component_source FASEDTimingMonitor)
      set(component_dependencies "")
    else()
      set(component_source FASEDFRFCFSTimingModel)
      set(component_dependencies
        lib/Transforms/FASEDAXI4Releaser.cpp lib/Transforms/FASEDTimingMonitor.cpp
        lib/Transforms/FASEDLLCModel.cpp lib/Transforms/FASEDBankedLLCModel.cpp lib/Transforms/FASEDLLCMetadata.cpp
        lib/Transforms/FASEDLLCMSHRTable.cpp lib/Transforms/FASEDFRFCFSController.cpp
        lib/Transforms/FASEDDRAMBackend.cpp lib/Transforms/FASEDUnifiedTransactionScheduler.cpp
        lib/Transforms/FASEDFRFCFSCommandScheduler.cpp
        lib/Transforms/FASEDRankStateTracker.cpp lib/Transforms/FASEDBankStateTracker.cpp
        lib/Transforms/FASEDRefreshUnit.cpp lib/Transforms/FASEDCollapsingBuffer.cpp)
    endif()
    add_executable(goldengate-fased-${component}-test
      test/Transforms/${component_source}Test.cpp
      lib/Transforms/${component_source}.cpp ${component_dependencies})
    target_compile_features(goldengate-fased-${component}-test PRIVATE cxx_std_17)
    target_compile_options(goldengate-fased-${component}-test PRIVATE -fno-rtti)
    target_include_directories(goldengate-fased-${component}-test PRIVATE
      include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
    target_link_libraries(goldengate-fased-${component}-test PRIVATE
      CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
    add_test(NAME goldengate-fased-${component} COMMAND goldengate-fased-${component}-test)
  endforeach()
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fased-host-width-adapter-test
    test/Transforms/FASEDHostWidthAdapterTest.cpp lib/Transforms/FASEDHostWidthAdapter.cpp)
  target_compile_features(goldengate-fased-host-width-adapter-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-host-width-adapter-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-host-width-adapter-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-host-width-adapter-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
endif()

if(BUILD_TESTING)
  set(frfcfs_bridge_dependencies
    lib/Transforms/FASEDFRFCFSBridge.cpp lib/Transforms/FASEDFRFCFSTimingModel.cpp
    lib/Transforms/FASEDLatencyPipeTimingModel.cpp
    lib/Transforms/FASEDAXI4Releaser.cpp lib/Transforms/FASEDTimingMonitor.cpp
    lib/Transforms/FASEDLLCModel.cpp lib/Transforms/FASEDBankedLLCModel.cpp lib/Transforms/FASEDLLCMetadata.cpp
    lib/Transforms/FASEDLLCMSHRTable.cpp lib/Transforms/FASEDFRFCFSController.cpp
    lib/Transforms/FASEDDRAMBackend.cpp lib/Transforms/FASEDUnifiedTransactionScheduler.cpp
    lib/Transforms/FASEDFRFCFSCommandScheduler.cpp lib/Transforms/FASEDRankStateTracker.cpp
    lib/Transforms/FASEDBankStateTracker.cpp lib/Transforms/FASEDRefreshUnit.cpp
    lib/Transforms/FASEDCollapsingBuffer.cpp)
  foreach(component IN ITEMS mmio bridge integration pipeline)
    if(component STREQUAL "mmio")
      set(frfcfs_test_source FASEDFRFCFSMMIOTest)
      set(frfcfs_test_dependencies lib/Transforms/FASEDFRFCFSMMIO.cpp)
    elseif(component STREQUAL "bridge")
      set(frfcfs_test_source FASEDFRFCFSBridgeTest)
      set(frfcfs_test_dependencies ${frfcfs_bridge_dependencies})
    else()
      set(frfcfs_test_source FASEDFRFCFSIntegrationTest)
      set(frfcfs_test_dependencies ${frfcfs_bridge_dependencies}
        lib/Transforms/FASEDFRFCFSMMIO.cpp lib/Transforms/FASEDFRFCFSBridgeMMIO.cpp
        lib/Transforms/FASEDRequestLimits.cpp lib/Transforms/ControlAddressDecode.cpp
        lib/Transforms/ClockBridgeControl.cpp)
      if(component STREQUAL "pipeline")
        set(frfcfs_test_source FASEDFRFCFSPipelineTest)
        list(APPEND frfcfs_test_dependencies
          lib/Support/TargetUtils.cpp lib/Transforms/FASEDTokenEngine.cpp
          lib/Transforms/FASEDHostOutstanding.cpp lib/Transforms/FASEDIngressAWQueue.cpp
          lib/Transforms/FASEDIngressWQueue.cpp lib/Transforms/FASEDIngressARQueue.cpp
          lib/Transforms/FASEDIngressCredits.cpp lib/Transforms/FASEDIngressOrder.cpp
          lib/Transforms/FASEDIngressIssue.cpp lib/Transforms/FASEDIngressDeadlock.cpp
          lib/Transforms/FASEDReadBuffer.cpp lib/Transforms/FASEDReadScheduler.cpp
          lib/Transforms/FASEDWriteEgress.cpp)
      endif()
    endif()
    add_executable(goldengate-fased-frfcfs-${component}-test
      test/Transforms/${frfcfs_test_source}.cpp ${frfcfs_test_dependencies})
    target_compile_features(goldengate-fased-frfcfs-${component}-test PRIVATE cxx_std_17)
    target_compile_options(goldengate-fased-frfcfs-${component}-test PRIVATE -fno-rtti)
    target_include_directories(goldengate-fased-frfcfs-${component}-test PRIVATE
      include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
    target_link_libraries(goldengate-fased-frfcfs-${component}-test PRIVATE
      CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
    add_test(NAME goldengate-fased-frfcfs-${component}
      COMMAND goldengate-fased-frfcfs-${component}-test)
  endforeach()
  add_executable(goldengate-fased-frfcfs-multi-test
    test/Transforms/FASEDMultiDDRTest.cpp ${frfcfs_bridge_dependencies})
  target_compile_features(goldengate-fased-frfcfs-multi-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-frfcfs-multi-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-frfcfs-multi-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-frfcfs-multi-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-frfcfs-multi COMMAND goldengate-fased-frfcfs-multi-test)
  add_executable(goldengate-fased-frfcfs-multi-mmio-test
    test/Transforms/FASEDMultiDDRMMIOTest.cpp ${frfcfs_bridge_dependencies}
    lib/Transforms/FASEDControlBanks.cpp lib/Transforms/FASEDFRFCFSMMIO.cpp
    lib/Transforms/FASEDFRFCFSBridgeMMIO.cpp lib/Transforms/FASEDRequestLimits.cpp
    lib/Transforms/FASEDLatencyRegisters.cpp lib/Transforms/FASEDFunctionalModelRegister.cpp
    lib/Transforms/FASEDResponseErrors.cpp lib/Transforms/FASEDStatistics.cpp
    lib/Transforms/FASEDHistograms.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/ClockBridgeControl.cpp)
  target_compile_features(goldengate-fased-frfcfs-multi-mmio-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-frfcfs-multi-mmio-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-frfcfs-multi-mmio-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-frfcfs-multi-mmio-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-frfcfs-multi-mmio COMMAND goldengate-fased-frfcfs-multi-mmio-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fame-model-controls-test
    test/Transforms/FAMEModelControlsTest.cpp
    lib/Transforms/FAMEModelControls.cpp lib/Transforms/FAMEInputChannel.cpp
    lib/Transforms/FAMEHubClockControls.cpp lib/Transforms/FAMEFiredState.cpp
    lib/Transforms/FAMEFinishing.cpp lib/Transforms/FAMEInputReady.cpp
    lib/Transforms/FAMEOutputValid.cpp lib/Support/XDCEmission.cpp)
  add_executable(goldengate-fame5-grouped-models-test
    test/Transforms/FAME5GroupedModelsTest.cpp lib/Transforms/FAME5Models.cpp
    lib/Transforms/XilinxHostSpecialization.cpp
    lib/Transforms/FAME5ThreadedState.cpp)
  foreach(feature_target goldengate-fame-model-controls-test goldengate-fame5-grouped-models-test)
    target_compile_features(${feature_target} PRIVATE cxx_std_17)
    target_compile_options(${feature_target} PRIVATE -fno-rtti)
    target_include_directories(${feature_target} PRIVATE
      include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
    target_link_libraries(${feature_target} PRIVATE
      CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  endforeach()
  add_test(NAME goldengate-fame-model-controls COMMAND goldengate-fame-model-controls-test)
  add_test(NAME goldengate-fame5-grouped-models COMMAND goldengate-fame5-grouped-models-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAME5GroupedModels.fir)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-autocounter-bridge-test
    test/Transforms/AutoCounterBridgeTest.cpp lib/Transforms/AutoCounterBridge.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-autocounter-bridge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autocounter-bridge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autocounter-bridge-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-autocounter-bridge-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autocounter-bridge COMMAND goldengate-autocounter-bridge-test)
endif()

if(BUILD_TESTING)
  add_test(NAME goldengate-fame5-grouped-models-cli
    COMMAND goldengate-circt
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAME5GroupedModels.fir
      --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAME5GroupedModels.anno.json
      --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fame5-grouped-models-cli
      --multi-thread-fame5-models)
  set_tests_properties(goldengate-fame5-grouped-models-cli PROPERTIES
    PASS_REGULAR_EXPRESSION "Materialized 1 feature modules")
  add_test(NAME goldengate-autocounter-hosts-cli
    COMMAND goldengate-circt
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridge.fir
      --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridge.anno.json
      --output-dir ${CMAKE_CURRENT_BINARY_DIR}/autocounter-hosts-cli
      --materialize-autocounter-hosts)
  set_tests_properties(goldengate-autocounter-hosts-cli PROPERTIES
    PASS_REGULAR_EXPRESSION "Materialized 1 feature modules")
endif()

if(BUILD_TESTING)
  add_executable(goldengate-autocounter-control-test
    test/Transforms/AutoCounterControlTest.cpp
    lib/Transforms/AutoCounterBridge.cpp lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AutoCounterControl.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp lib/Transforms/ControlErrorSlave.cpp
    lib/Transforms/ControlWriteRoute.cpp lib/Transforms/ControlWriteDispatch.cpp
    lib/Transforms/ControlWidgetWrites.cpp lib/Transforms/ControlReadDispatch.cpp
    lib/Transforms/ControlReadTracker.cpp lib/Transforms/ControlReadArbiter.cpp
    lib/Transforms/ControlTransactionTracker.cpp
    lib/Transforms/ControlWriteArbiter.cpp lib/Transforms/ControlWriteTracker.cpp
    lib/Transforms/SimulationMasterControl.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autocounter-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autocounter-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autocounter-control-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-autocounter-control-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autocounter-control COMMAND goldengate-autocounter-control-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridgeBinding)
  add_executable(goldengate-autocounter-binding-test
    test/Transforms/AutoCounterBridgeBindingTest.cpp
    lib/Transforms/AutoCounterBridge.cpp lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autocounter-binding-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autocounter-binding-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autocounter-binding-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-autocounter-binding-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autocounter-binding COMMAND goldengate-autocounter-binding-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridgeBinding)
  add_test(NAME goldengate-autocounter-binding-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridgeBinding.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridgeBinding.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/autocounter-binding-cli --bind-autocounter-hosts)
  set_tests_properties(goldengate-autocounter-binding-cli PROPERTIES
    PASS_REGULAR_EXPRESSION "Materialized 2 feature modules")
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fame-model-graph-test
    test/Transforms/FAMEModelGraphTest.cpp
    lib/Transforms/FindDefaultClocks.cpp
    lib/Transforms/RAMModelAdapter.cpp
    lib/Transforms/AsyncRAMModel.cpp
    lib/Transforms/FAMEModelGraph.cpp
    lib/Transforms/FAMEModelControls.cpp
    lib/Transforms/FAMEInputChannel.cpp
    lib/Transforms/FAMEOutputChannel.cpp
    lib/Transforms/FAMEHubClockChannel.cpp
    lib/Transforms/FAMEHubClockControls.cpp
    lib/Transforms/FAMEHostControl.cpp
    lib/Transforms/FAMEAnnotations.cpp
    lib/Transforms/FAMEFiredState.cpp
    lib/Transforms/FAMEFinishing.cpp
    lib/Transforms/FAMEInputReady.cpp
    lib/Transforms/FAMEOutputValid.cpp
    lib/Transforms/RemainingFanout.cpp
    lib/Transforms/FAMEPipeChannel.cpp
    lib/Transforms/FAMEReadyValidChannel.cpp
    lib/Transforms/FAMEClockChannel.cpp
    lib/Analysis/HierarchyAnalysis.cpp
    lib/Analysis/ModelAnalysis.cpp
    lib/Analysis/ChannelAnalysis.cpp
    lib/Analysis/FAMEPortAnalysis.cpp
    lib/Analysis/FAMEOutputSelection.cpp
    lib/Analysis/FAMEChannelClockDomains.cpp
    lib/Analysis/CombDependencyAnalysis.cpp
    lib/Support/TargetUtils.cpp
    lib/Support/XDCEmission.cpp
    lib/Transforms/FAME5Models.cpp
    lib/Transforms/FAME5ThreadedState.cpp
    lib/Transforms/XilinxHostSpecialization.cpp)
  target_compile_features(goldengate-fame-model-graph-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fame-model-graph-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fame-model-graph-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-fame-model-graph-test PRIVATE
    CIRCTExportFIRRTL CIRCTImportFIRFile CIRCTFIRRTLTransforms CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRPass MLIRIR MLIRSupport LLVMSupport)
  if(Python3_Interpreter_FOUND)
    add_test(NAME goldengate-multicycle-ram-model-graph
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiCycleRAMGraphTest.py
        $<TARGET_FILE:goldengate-circt> $<TARGET_FILE:goldengate-fame-model-graph-test>
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms)
  endif()
  add_test(NAME goldengate-fame-model-graph-clock-aliases
    COMMAND goldengate-fame-model-graph-test --clock-aliases
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms
      ${CMAKE_CURRENT_BINARY_DIR}/fame-model-graph-clock-aliases)
  add_test(NAME goldengate-fame-model-graph COMMAND goldengate-fame-model-graph-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraph.fir
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraph.anno.json)
  add_test(NAME goldengate-fame-model-graph-ready-valid
    COMMAND goldengate-fame-model-graph-test
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphReadyValid.fir
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphReadyValid.anno.json
      ${CMAKE_CURRENT_BINARY_DIR}/fame-model-graph-ready-valid.mlir ready-valid)
  foreach(graph_mode graph graph-boundary)
    add_test(NAME goldengate-fame-model-${graph_mode}-cli COMMAND goldengate-circt
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraph.fir
      --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraph.anno.json
      --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fame-model-${graph_mode}-cli
      --rewrite-fame-model-${graph_mode})
    set_tests_properties(goldengate-fame-model-${graph_mode}-cli PROPERTIES
      PASS_REGULAR_EXPRESSION "Composed 2 FAME definitions, 3 instances and 2 domains")
    add_test(NAME goldengate-fame-model-ready-valid-${graph_mode}-cli
      COMMAND goldengate-circt
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphReadyValid.fir
        --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphReadyValid.anno.json
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fame-model-ready-valid-${graph_mode}-cli
        --rewrite-fame-model-${graph_mode})
    set_tests_properties(goldengate-fame-model-ready-valid-${graph_mode}-cli PROPERTIES
      PASS_REGULAR_EXPRESSION "Composed 2 FAME definitions, 2 instances and 2 domains")
  endforeach()
endif()

if(BUILD_TESTING)
  add_executable(goldengate-autocounter-synthesis-test
    test/Transforms/AutoCounterSynthesisTest.cpp
    lib/Transforms/AutoCounterSynthesis.cpp lib/Analysis/AutoCounterAnalysis.cpp
    lib/Transforms/AutoCounterResetGate.cpp lib/Analysis/PrintClockSources.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-autocounter-synthesis-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-autocounter-synthesis-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-autocounter-synthesis-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-autocounter-synthesis-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-autocounter-synthesis COMMAND goldengate-autocounter-synthesis-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterSynthesis)
  add_test(NAME goldengate-autocounter-csv-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterSynthesis.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterSynthesis.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/autocounter-csv-cli --synthesize-autocounter-csv)
  set_tests_properties(goldengate-autocounter-csv-cli PROPERTIES
    PASS_REGULAR_EXPRESSION "Synthesized 2 AutoCounter CSV clock domains")
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-loopback-test
    test/Transforms/NICLoopbackTest.cpp
    lib/Transforms/NICTokenQueues.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-nic-loopback-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-loopback-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-loopback-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-loopback-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-loopback COMMAND goldengate-nic-loopback-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-loopback-control-test
    test/Transforms/NICLoopbackControlTest.cpp
    lib/Transforms/NICTokenQueues.cpp lib/Transforms/NICMMIOBank.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-nic-loopback-control-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-loopback-control-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-loopback-control-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-loopback-control-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-loopback-control COMMAND goldengate-nic-loopback-control-test)
endif()

if(BUILD_TESTING)
  add_test(NAME goldengate-fame-model-graph-shared-grouped
    COMMAND goldengate-fame-model-graph-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphSharedGrouped.fir
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphSharedGrouped.anno.json
    ${CMAKE_CURRENT_BINARY_DIR}/test-fame-model-graph-shared-grouped.mlir)
endif()

if(BUILD_TESTING)
  add_test(NAME goldengate-autocounter-csv-hosts-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterSynthesis.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterSynthesis.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/autocounter-csv-hosts-cli
    --synthesize-autocounter-csv-hosts)
  set_tests_properties(goldengate-autocounter-csv-hosts-cli PROPERTIES
    PASS_REGULAR_EXPRESSION "2 ordered local F2 AXI hosts")
endif()

if(BUILD_TESTING)
  add_executable(goldengate-nic-loopback-composition-test
    test/Transforms/NICLoopbackCompositionTest.cpp
    lib/Transforms/NICLoopbackControl.cpp
    lib/Support/NICHeader.cpp lib/Support/CPUManagedStreamHeader.cpp
    lib/Support/TargetUtils.cpp lib/Transforms/NICTokenQueues.cpp
    lib/Transforms/NICCPUStreamQueues.cpp lib/Transforms/CPUStreamQueue.cpp
    lib/Transforms/NICMMIOBank.cpp lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/CPUStreamWrite.cpp lib/Transforms/CPUStreamCountBank.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/ControlErrorSlave.cpp lib/Transforms/ControlWriteRoute.cpp
    lib/Transforms/ControlWriteDispatch.cpp lib/Transforms/ControlWidgetWrites.cpp
    lib/Transforms/ControlReadDispatch.cpp lib/Transforms/ControlReadTracker.cpp
    lib/Transforms/ControlTransactionTracker.cpp
    lib/Transforms/ControlReadArbiter.cpp lib/Transforms/ControlWriteArbiter.cpp
    lib/Transforms/ControlWriteTracker.cpp lib/Transforms/SimulationMasterControl.cpp
    lib/Transforms/CPUStreamWriteBuffer.cpp lib/Transforms/CPUStreamReadBuffer.cpp
    lib/Transforms/CPUStreamResponseBuffer.cpp lib/Transforms/CPUStreamWriteResponseBuffer.cpp
    lib/Transforms/CPUStreamPort.cpp)
  target_compile_features(goldengate-nic-loopback-composition-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-loopback-composition-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-loopback-composition-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-loopback-composition-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-loopback-composition COMMAND goldengate-nic-loopback-composition-test)

  add_executable(goldengate-nic-loopback-cpu-streams-test
    test/Transforms/NICLoopbackCPUStreamsTest.cpp
    lib/Support/NICHeader.cpp lib/Transforms/NICTokenQueues.cpp
    lib/Support/TargetUtils.cpp lib/Transforms/NICCPUStreamQueues.cpp
    lib/Transforms/CPUStreamQueue.cpp lib/Transforms/CPUStreamRead.cpp
    lib/Transforms/NICMMIOBank.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/ControlAddressDecode.cpp)
  target_compile_features(goldengate-nic-loopback-cpu-streams-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-nic-loopback-cpu-streams-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-nic-loopback-cpu-streams-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-nic-loopback-cpu-streams-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-nic-loopback-cpu-streams COMMAND goldengate-nic-loopback-cpu-streams-test)
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test/Transforms/AutoCounterPipeline)
  add_test(NAME goldengate-autocounter-csv-bindings-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterPipeline.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterPipeline.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/test/Transforms/AutoCounterPipeline
    --synthesize-autocounter-csv-bindings)
  add_test(NAME goldengate-autocounter-csv-control-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterPipeline.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterPipeline.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/test/Transforms/AutoCounterControlPipeline
    --synthesize-autocounter-csv-control)
  add_test(NAME goldengate-autocounter-control-cli COMMAND goldengate-circt
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridgeBinding.fir
    --annotation-file ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AutoCounterBridgeBinding.anno.json
    --output-dir ${CMAKE_CURRENT_BINARY_DIR}/test/Transforms/AutoCounterControl
    --bind-autocounter-control)
  add_test(NAME goldengate-fame-model-graph-memory COMMAND goldengate-fame-model-graph-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphMemory.fir
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphMemory.anno.json
    ${CMAKE_CURRENT_BINARY_DIR}/fame-model-memory.mlir memory aliases)
  add_test(NAME goldengate-fame-model-graph-repeated-aliases COMMAND goldengate-fame-model-graph-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphRepeatedAliases.fir
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphRepeatedAliases.anno.json
    ${CMAKE_CURRENT_BINARY_DIR}/fame-model-repeated-aliases.mlir repeated aliases all)

endif()

if(BUILD_TESTING)
  add_test(NAME goldengate-fame-model-graph-virtual COMMAND goldengate-fame-model-graph-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphVirtual.fir
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEModelGraphVirtual.anno.json
    ${CMAKE_CURRENT_BINARY_DIR}/fame-model-virtual.mlir virtual graph boundary only)
  add_test(NAME goldengate-enabled-instrumentation-source-cli
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/EnabledInstrumentationPipelineCLI.py
      $<TARGET_FILE:goldengate-circt>
      ${CMAKE_CURRENT_BINARY_DIR}/enabled-instrumentation-source-cli)
  set_tests_properties(goldengate-enabled-instrumentation-source-cli PROPERTIES
    PASS_REGULAR_EXPRESSION "PASS enabled source-to-FAME/shared-control/CPU compiler")
endif()

# Production control allocation/request binding now validates the shared CSV
# catalog. Standalone test executables compile these implementation files
# directly, so retain their transitive CSV/target-resolution dependencies too.
# Add each source once; source-list fixtures with CSV already linked are unchanged.
if(BUILD_TESTING)
  get_property(goldengate_control_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(goldengate_control_target IN LISTS goldengate_control_targets)
    get_target_property(goldengate_control_sources ${goldengate_control_target} SOURCES)
    if("lib/Transforms/ControlAddressDecode.cpp" IN_LIST goldengate_control_sources OR
       "lib/Transforms/ControlWidgetWrites.cpp" IN_LIST goldengate_control_sources OR
       "lib/Support/RocketDriverHeader.cpp" IN_LIST goldengate_control_sources)
      foreach(goldengate_control_dependency IN ITEMS
          lib/Transforms/ControlAddressDecode.cpp
          lib/Transforms/CPUStreamRead.cpp
          lib/Transforms/AutoCounterBridgeBinding.cpp
          lib/Transforms/AssertionBridgeBinding.cpp
          lib/Support/TargetUtils.cpp)
        if(NOT goldengate_control_dependency IN_LIST goldengate_control_sources)
          target_sources(${goldengate_control_target} PRIVATE ${goldengate_control_dependency})
          list(APPEND goldengate_control_sources ${goldengate_control_dependency})
        endif()
      endforeach()
    endif()
    if("lib/Support/RocketDriverHeader.cpp" IN_LIST goldengate_control_sources)
      foreach(goldengate_cospike_dependency IN ITEMS
          lib/Support/CospikeHeader.cpp lib/Support/CospikeDriverHeader.cpp
          lib/Transforms/CospikeTokenEngine.cpp lib/Transforms/CPUStreamQueue.cpp)
        if(NOT goldengate_cospike_dependency IN_LIST goldengate_control_sources)
          target_sources(${goldengate_control_target} PRIVATE ${goldengate_cospike_dependency})
          list(APPEND goldengate_control_sources ${goldengate_cospike_dependency})
        endif()
      endforeach()
    endif()
  endforeach()
endif()

if(BUILD_TESTING)
  add_executable(goldengate-assertion-synthesis-test
    test/Transforms/AssertionSynthesisTest.cpp
    lib/Transforms/AssertionSynthesis.cpp lib/Analysis/PrintClockSources.cpp)
  target_compile_features(goldengate-assertion-synthesis-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-assertion-synthesis-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-assertion-synthesis-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-assertion-synthesis-test PRIVATE
    CIRCTImportFIRFile CIRCTFIRRTL CIRCTHW CIRCTSupport MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-assertion-synthesis COMMAND goldengate-assertion-synthesis-test
    ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AssertionSynthesis)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-assertion-bridge-test
    test/Transforms/AssertionBridgeTest.cpp lib/Transforms/AssertionBridge.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/AutoCounterBridgeBinding.cpp lib/Transforms/AssertionBridgeBinding.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-assertion-bridge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-assertion-bridge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-assertion-bridge-test PRIVATE
    include ${MLIR_INCLUDE_DIRS} ${CIRCT_INCLUDE_DIRS})
  target_link_libraries(goldengate-assertion-bridge-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-assertion-bridge COMMAND goldengate-assertion-bridge-test)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND)
  find_program(GOLDENGATE_ASSERT_FIRTOOL NAMES firtool
    HINTS "${CIRCT_DIR}/../../../bin")
  if(GOLDENGATE_ASSERT_FIRTOOL)
    add_test(NAME goldengate-fame-clock-aliases-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAMEClockAliasesRTLTest.py
        --graph-test $<TARGET_FILE:goldengate-fame-model-graph-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --fixtures ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fame-clock-aliases-rtl)
  endif()
  find_program(GOLDENGATE_ASSERT_VERILATOR NAMES verilator
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.conda-env/bin")
  if(GOLDENGATE_ASSERT_VERILATOR)
    add_test(NAME goldengate-verilator-source-dependencies
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/VerilatorSourceDependenciesTest.py
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/verilator-source-dependencies)
    set_tests_properties(goldengate-verilator-source-dependencies PROPERTIES
      TIMEOUT 900 RUN_SERIAL TRUE)
  endif()
  if(GOLDENGATE_ASSERT_FIRTOOL AND GOLDENGATE_ASSERT_VERILATOR)
    add_test(NAME goldengate-retained-donttouch-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Support/RetainedDontTouchRTLTest.py
        --emitter $<TARGET_FILE:goldengate-simulator-rtl-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/retained-donttouch-rtl)
    set_tests_properties(goldengate-retained-donttouch-rtl PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
    add_test(NAME goldengate-cpu-managed-narrow-streams-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/CPUManagedNarrowStreamsRTLTest.py
        --read-test $<TARGET_FILE:goldengate-cpu-stream-multi-read-test>
        --write-test $<TARGET_FILE:goldengate-cpu-stream-write-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/CPUManagedNarrowStreams
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/cpu-managed-narrow-streams-source-rtl)
    set_tests_properties(goldengate-cpu-managed-narrow-streams-source-rtl PROPERTIES TIMEOUT 900)
    add_test(NAME goldengate-fcfs-llc-programming-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FCFSLLCProgrammingRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-frfcfs-mmio-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/FCFSLLCProgramming
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fcfs-llc-programming-source-rtl)
    set_tests_properties(goldengate-fcfs-llc-programming-source-rtl PROPERTIES TIMEOUT 360)
    add_test(NAME goldengate-multi-uart-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiUARTRTLTest.py
        --native-test $<TARGET_FILE:goldengate-uart-multi-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiUART
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-uart-source-rtl)
    set_tests_properties(goldengate-multi-uart-source-rtl PROPERTIES TIMEOUT 1800)
    add_test(NAME goldengate-multi-tsi-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiTSIRTLTest.py
        --native-test $<TARGET_FILE:goldengate-tsi-multi-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiTSI
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-tsi-source-rtl)
    set_tests_properties(goldengate-multi-tsi-source-rtl PROPERTIES TIMEOUT 1800)

    add_test(NAME goldengate-multi-fased-token-counters-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDTokenCountersRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-token-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDTokenCounters
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-token-counters-source-rtl)
    set_tests_properties(goldengate-multi-fased-token-counters-source-rtl PROPERTIES TIMEOUT 1800)
    add_test(NAME goldengate-multi-fased-ingress-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDIngressRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-ingress-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDIngress
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-ingress-source-rtl)
    set_tests_properties(goldengate-multi-fased-ingress-source-rtl PROPERTIES TIMEOUT 1800)
    add_test(NAME goldengate-multi-fased-egress-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDEgressRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-egress-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDEgress
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-egress-source-rtl)
    set_tests_properties(goldengate-multi-fased-egress-source-rtl PROPERTIES TIMEOUT 1800)
    add_test(NAME goldengate-multi-fased-timing-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDTimingRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-timing-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDTiming
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-timing-source-rtl)
    set_tests_properties(goldengate-multi-fased-timing-source-rtl PROPERTIES TIMEOUT 1800)
    add_test(NAME goldengate-multi-fased-mmio-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDMMIORTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-mmio-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDMMIO
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-mmio-source-rtl)
    set_tests_properties(goldengate-multi-fased-mmio-source-rtl PROPERTIES TIMEOUT 1800)

    add_test(NAME goldengate-multi-fased-crossbar-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDXbarRTLTest.py
        --native-test $<TARGET_FILE:goldengate-host-memory-crossbar-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDXbar
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-crossbar-source-rtl)
    set_tests_properties(goldengate-multi-fased-crossbar-source-rtl PROPERTIES TIMEOUT 1800)

    add_test(NAME goldengate-multi-fased-host-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDHostRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-host-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDHost
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-host-source-rtl)
    set_tests_properties(goldengate-multi-fased-host-source-rtl PROPERTIES TIMEOUT 1800)

    add_test(NAME goldengate-multi-fased-host-postwidth-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDHostRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-multi-host-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDHost
        --post-width
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-host-postwidth-source-rtl)
    set_tests_properties(goldengate-multi-fased-host-postwidth-source-rtl PROPERTIES TIMEOUT 1800)

    foreach(kind IN ITEMS bank programming timing)
      add_test(NAME goldengate-dram-organization-${kind}-source-rtl
        COMMAND ${Python3_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/DRAMOrganizationRTLTest.py
          --kind ${kind}
          --bank-test $<TARGET_FILE:goldengate-fased-bank-state-tracker-test>
          --mmio-test $<TARGET_FILE:goldengate-fased-frfcfs-mmio-test>
          --timing-test $<TARGET_FILE:goldengate-fased-frfcfs-timing-model-test>
          --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
          --verilator ${GOLDENGATE_ASSERT_VERILATOR}
          --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/DRAMOrganization
          --output-dir ${CMAKE_CURRENT_BINARY_DIR}/dram-organization-${kind}-source-rtl)
      set_tests_properties(goldengate-dram-organization-${kind}-source-rtl PROPERTIES TIMEOUT 1200)
    endforeach()
    add_test(NAME goldengate-fased-latency-pipe-limits-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FASEDLatencyPipeLimitsRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-request-limits-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/FASEDLatencyPipeLimits
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fased-latency-pipe-limits-source-rtl)
    set_tests_properties(goldengate-fased-latency-pipe-limits-source-rtl PROPERTIES TIMEOUT 600)
    add_test(NAME goldengate-fased-read-translation-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FASEDReadTranslationRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-read-translation-test>
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/FASEDReadTranslation
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fased-read-translation-rtl)
    set_tests_properties(goldengate-fased-read-translation-rtl PROPERTIES TIMEOUT 1200)
    add_test(NAME goldengate-tracerv-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/TracerVRTLTest.py
        --native-test $<TARGET_FILE:goldengate-tracerv-token-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/TracerV
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/tracerv-source-rtl)
    add_test(NAME goldengate-loadmem-address-source-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/LoadMemAddressSourceRTLTest.py
        --native-test $<TARGET_FILE:goldengate-loadmem-read-requests-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/LoadMemAddress
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/loadmem-address-source-rtl)
    add_test(NAME goldengate-loadmem-address-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/LoadMemAddressRTLTest.py
        --read-test $<TARGET_FILE:goldengate-loadmem-read-requests-test>
        --write-test $<TARGET_FILE:goldengate-loadmem-write-mmio-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/loadmem-address-rtl)
    add_test(NAME goldengate-fased-host-width-adapter-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FASEDHostWidthAdapterRTLTest.py
        --fixture $<TARGET_FILE:goldengate-fased-host-width-adapter-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/host-width-adapter-rtl)
    add_test(NAME goldengate-fased-dram-profiles-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FASEDDRAMProfilesRTLTest.py
        --fixture $<TARGET_FILE:goldengate-fased-frfcfs-pipeline-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/dram-profiles-rtl)
    add_test(NAME goldengate-fame5-memory-64-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAME5Memory64RTLTest.py
        --compiler $<TARGET_FILE:goldengate-circt>
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --fixtures ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fame5-memory-64-rtl)
    add_test(NAME goldengate-fame5-grouped-64-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/FAME5Grouped64RTLTest.py
        --compiler $<TARGET_FILE:goldengate-circt>
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --fixtures ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/fame5-grouped-64-rtl)
    add_test(NAME goldengate-multicycle-ram-sharing
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiCycleRAMSharingTest.py
        --compiler $<TARGET_FILE:goldengate-circt>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multicycle-ram-sharing)
    add_test(NAME goldengate-multicycle-ram-response-join
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiCycleRAMResponseJoinTest.py
        --compiler $<TARGET_FILE:goldengate-circt>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multicycle-ram-response-join)
    add_test(NAME goldengate-assertion-bridge-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/AssertionBridgeRTLTest.py
        $<TARGET_FILE:goldengate-assertion-bridge-test>
        ${CMAKE_CURRENT_BINARY_DIR}/assertion-bridge-rtl
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --cxx ${CMAKE_CXX_COMPILER}
        --runtime-include ${CMAKE_CURRENT_SOURCE_DIR}/../midas/src/main/cc)
  endif()
endif()

if(BUILD_TESTING)
  add_executable(goldengate-groundtest-bridge-test
    test/Transforms/GroundTestBridgeTest.cpp lib/Transforms/GroundTestBridge.cpp
    lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-groundtest-bridge-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-groundtest-bridge-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-groundtest-bridge-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-groundtest-bridge-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-groundtest-bridge COMMAND goldengate-groundtest-bridge-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-host-memory-crossbar-test
    test/Transforms/HostMemoryCrossbarTest.cpp lib/Transforms/HostMemoryCrossbar.cpp)
  target_compile_features(goldengate-host-memory-crossbar-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-crossbar-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-crossbar-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-crossbar-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-crossbar COMMAND goldengate-host-memory-crossbar-test)
  add_executable(goldengate-host-memory-platform-geometry-test
    test/Transforms/HostMemoryPlatformGeometryTest.cpp)
  target_compile_features(goldengate-host-memory-platform-geometry-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-platform-geometry-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-platform-geometry-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-platform-geometry-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-platform-geometry COMMAND goldengate-host-memory-platform-geometry-test)
  add_executable(goldengate-host-memory-crossbar-attachment-test
    test/Transforms/HostMemoryCrossbarAttachmentTest.cpp
    lib/Transforms/HostMemoryCrossbar.cpp lib/Transforms/HostMemoryCrossbarAttachment.cpp)
  target_compile_features(goldengate-host-memory-crossbar-attachment-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-host-memory-crossbar-attachment-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-host-memory-crossbar-attachment-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-host-memory-crossbar-attachment-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-host-memory-crossbar-attachment COMMAND goldengate-host-memory-crossbar-attachment-test)
  if(Python3_Interpreter_FOUND AND GOLDENGATE_ASSERT_FIRTOOL AND GOLDENGATE_ASSERT_VERILATOR)
    foreach(reuse_case IN ITEMS
        quad-2ch-index4-cap8 quad-1ch-index0-cap3 hetero-3ch-index4-cap8
        noecho-1ch-index4-cap3 quad-2ch-index1-cap1 quad-4ch-index0-cap2
        quad-2ch-index2-cap7)
      add_test(NAME goldengate-host-id-reuse-${reuse_case}-rtl
        COMMAND ${Python3_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/HostIDReuseRTLTest.py
          --native-test $<TARGET_FILE:goldengate-host-memory-crossbar-test>
          --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
          --verilator ${GOLDENGATE_ASSERT_VERILATOR}
          --case ${reuse_case}
          --output-dir ${CMAKE_CURRENT_BINARY_DIR}/host-id-reuse-${reuse_case}-rtl)
      set_tests_properties(goldengate-host-id-reuse-${reuse_case}-rtl PROPERTIES TIMEOUT 900)
    endforeach()
    add_test(NAME goldengate-host-memory-crossbar-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/HostMemoryCrossbarRTLTest.py
        --native-test $<TARGET_FILE:goldengate-host-memory-crossbar-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/host-memory-crossbar-rtl)
    set_tests_properties(goldengate-host-memory-crossbar-rtl PROPERTIES TIMEOUT 600)
    add_test(NAME goldengate-host-memory-crossbar-flight64-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/HostMemoryCrossbarRTLTest.py
        --native-test $<TARGET_FILE:goldengate-host-memory-crossbar-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --channel-set 2 --flight-set 64
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/host-memory-crossbar-flight64-rtl)
    set_tests_properties(goldengate-host-memory-crossbar-flight64-rtl PROPERTIES TIMEOUT 600)
    add_test(NAME goldengate-host-memory-crossbar-f1-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/HostMemoryCrossbarRTLTest.py
        --native-test $<TARGET_FILE:goldengate-host-memory-crossbar-test>
        --firtool ${GOLDENGATE_ASSERT_FIRTOOL}
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --f1-geometry --channel-set 1 2 3 4
        --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/HostMemoryCrossbarF1
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/host-memory-crossbar-f1-rtl)
    set_tests_properties(goldengate-host-memory-crossbar-f1-rtl PROPERTIES TIMEOUT 900)
  endif()
endif()

if(BUILD_TESTING AND Python3_Interpreter_FOUND AND GOLDENGATE_ASSERT_VERILATOR)
  foreach(size IN ITEMS 34 36)
    add_test(NAME goldengate-banked-fased-ddr-${size}-rtl
      COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/BankedFASEDDDRRTLTest.py
        --native-test $<TARGET_FILE:goldengate-fased-frfcfs-multi-test>
        --rtl-emitter $<TARGET_FILE:goldengate-simulator-rtl-test>
        --verilator ${GOLDENGATE_ASSERT_VERILATOR}
        --reference ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/BankedFASEDDDR/timing-${size}.v.gz
        --size-bits ${size}
        --output-dir ${CMAKE_CURRENT_BINARY_DIR}/banked-fased-ddr-${size}-rtl)
    set_tests_properties(goldengate-banked-fased-ddr-${size}-rtl PROPERTIES TIMEOUT 900)
  endforeach()
  add_test(NAME goldengate-multi-fased-ddr-source-rtl
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDDDRRTLTest.py
      --native-test $<TARGET_FILE:goldengate-fased-frfcfs-multi-test>
      --rtl-emitter $<TARGET_FILE:goldengate-simulator-rtl-test>
      --verilator ${GOLDENGATE_ASSERT_VERILATOR}
      --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDDDR
      --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-ddr-source-rtl)
  set_tests_properties(goldengate-multi-fased-ddr-source-rtl PROPERTIES TIMEOUT 1800)
  add_test(NAME goldengate-multi-fased-ddr-mmio-source-rtl
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/MultiFASEDDDRMMIORTLTest.py
      --native-test $<TARGET_FILE:goldengate-fased-frfcfs-multi-mmio-test>
      --rtl-emitter $<TARGET_FILE:goldengate-simulator-rtl-test>
      --verilator ${GOLDENGATE_ASSERT_VERILATOR}
      --reference-dir ${CMAKE_CURRENT_SOURCE_DIR}/test/Transforms/Inputs/MultiFASEDDDRMMIO
      --output-dir ${CMAKE_CURRENT_BINARY_DIR}/multi-fased-ddr-mmio-source-rtl)
  set_tests_properties(goldengate-multi-fased-ddr-mmio-source-rtl PROPERTIES TIMEOUT 2400)
  add_executable(goldengate-fpga-managed-stream-test
    test/Transforms/FPGAManagedStreamTest.cpp
    lib/Transforms/FPGAManagedStream.cpp)
  target_compile_features(goldengate-fpga-managed-stream-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fpga-managed-stream-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fpga-managed-stream-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fpga-managed-stream-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fpga-managed-stream COMMAND goldengate-fpga-managed-stream-test)
  add_executable(goldengate-fpga-managed-stream-engine-test
    test/Transforms/FPGAManagedStreamEngineTest.cpp
    lib/Transforms/FPGAManagedStreamEngine.cpp lib/Transforms/FPGAManagedStream.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AssertionBridgeBinding.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fpga-managed-stream-engine-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fpga-managed-stream-engine-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fpga-managed-stream-engine-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fpga-managed-stream-engine-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fpga-managed-stream-engine COMMAND goldengate-fpga-managed-stream-engine-test)
  add_executable(goldengate-fpga-managed-stream-fabric-test
    test/Transforms/FPGAManagedStreamFabricTest.cpp lib/Transforms/FPGAManagedStreamFabric.cpp
    lib/Transforms/FPGAManagedStreamEngine.cpp lib/Transforms/FPGAManagedStream.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AssertionBridgeBinding.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fpga-managed-stream-fabric-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fpga-managed-stream-fabric-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fpga-managed-stream-fabric-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fpga-managed-stream-fabric-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fpga-managed-stream-fabric COMMAND goldengate-fpga-managed-stream-fabric-test)
  add_executable(goldengate-fpga-managed-control-router-test
    test/Transforms/FPGAManagedControlRouterTest.cpp
    lib/Transforms/FPGAManagedControlRouter.cpp lib/Transforms/ControlErrorSlave.cpp)
  target_compile_features(goldengate-fpga-managed-control-router-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fpga-managed-control-router-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fpga-managed-control-router-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fpga-managed-control-router-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fpga-managed-control-router COMMAND goldengate-fpga-managed-control-router-test)
  add_executable(goldengate-fpga-managed-control-routing-test
    test/Transforms/FPGAManagedControlRoutingTest.cpp
    lib/Transforms/FPGAManagedControlRouting.cpp lib/Transforms/FPGAManagedControlRouter.cpp
    lib/Transforms/ControlErrorSlave.cpp lib/Transforms/FPGAManagedStreamFabric.cpp
    lib/Transforms/FPGAManagedStreamEngine.cpp lib/Transforms/FPGAManagedStream.cpp
    lib/Transforms/ClockBridgeControl.cpp lib/Transforms/ControlAddressDecode.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AssertionBridgeBinding.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-fpga-managed-control-routing-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fpga-managed-control-routing-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fpga-managed-control-routing-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fpga-managed-control-routing-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fpga-managed-control-routing COMMAND goldengate-fpga-managed-control-routing-test)
  add_executable(goldengate-control-catalog-test
    test/Transforms/ControlCatalogTest.cpp lib/Transforms/ControlCatalog.cpp
    lib/Transforms/ControlAddressDecode.cpp lib/Transforms/ClockBridgeControl.cpp
    lib/Transforms/CPUStreamRead.cpp lib/Transforms/AutoCounterBridgeBinding.cpp
    lib/Transforms/AssertionBridgeBinding.cpp lib/Support/TargetUtils.cpp)
  target_compile_features(goldengate-control-catalog-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-control-catalog-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-control-catalog-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-control-catalog-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRParser MLIRIR MLIRSupport LLVMSupport)
  add_test(NAME goldengate-control-catalog COMMAND goldengate-control-catalog-test)
endif()

if(BUILD_TESTING)
  add_executable(goldengate-fased-banked-llc-test
    test/Transforms/FASEDBankedLLCModelTest.cpp
    lib/Transforms/FASEDBankedLLCModel.cpp lib/Transforms/FASEDLLCModel.cpp
    lib/Transforms/FASEDLLCMetadata.cpp lib/Transforms/FASEDLLCMSHRTable.cpp)
  target_compile_features(goldengate-fased-banked-llc-test PRIVATE cxx_std_17)
  target_compile_options(goldengate-fased-banked-llc-test PRIVATE -fno-rtti)
  target_include_directories(goldengate-fased-banked-llc-test PRIVATE
    include ${CIRCT_INCLUDE_DIRS} ${LLVM_INCLUDE_DIRS} ${MLIR_INCLUDE_DIRS})
  target_link_libraries(goldengate-fased-banked-llc-test PRIVATE
    CIRCTFIRRTL CIRCTHW MLIRIR MLIRParser MLIRSupport LLVMSupport)
  add_test(NAME goldengate-fased-banked-llc COMMAND goldengate-fased-banked-llc-test)
endif()

# Driver and ordinary-platform fixtures compile the same production emitters.
# Keep their DMI dependencies complete without duplicating each fixture list.
get_property(GOLDENGATE_DMI_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(GOLDENGATE_DMI_TARGET IN LISTS GOLDENGATE_DMI_TARGETS)
  get_target_property(GOLDENGATE_DMI_SOURCES ${GOLDENGATE_DMI_TARGET} SOURCES)
  set(GOLDENGATE_DMI_EXTRA_SOURCES)
  if(GOLDENGATE_DMI_SOURCES MATCHES "(RocketDriverHeader|FPGAManagedWidgetHeaders)\\.cpp")
    list(APPEND GOLDENGATE_DMI_EXTRA_SOURCES lib/Support/DMIHeader.cpp lib/Transforms/DMIBridge.cpp)
  endif()
  if(GOLDENGATE_DMI_SOURCES MATCHES "VitisSimulator\\.cpp")
    list(APPEND GOLDENGATE_DMI_EXTRA_SOURCES lib/Transforms/DMIBridge.cpp lib/Transforms/DMIBridgeBinding.cpp)
  endif()
  foreach(GOLDENGATE_DMI_SOURCE IN LISTS GOLDENGATE_DMI_EXTRA_SOURCES)
    if(NOT GOLDENGATE_DMI_SOURCE IN_LIST GOLDENGATE_DMI_SOURCES)
      target_sources(${GOLDENGATE_DMI_TARGET} PRIVATE ${GOLDENGATE_DMI_SOURCE})
      list(APPEND GOLDENGATE_DMI_SOURCES ${GOLDENGATE_DMI_SOURCE})
    endif()
  endforeach()
endforeach()

# Complete Cospike definitions are shared by CPU-buffered and raw FPGA stream
# validation. Standalone fixtures compile those consumers directly as well.
get_property(GOLDENGATE_COSPIKE_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(GOLDENGATE_COSPIKE_TARGET IN LISTS GOLDENGATE_COSPIKE_TARGETS)
  get_target_property(GOLDENGATE_COSPIKE_SOURCES ${GOLDENGATE_COSPIKE_TARGET} SOURCES)
  set(GOLDENGATE_COSPIKE_EXTRA_SOURCES)
  if(GOLDENGATE_COSPIKE_SOURCES MATCHES "(CospikeDriverHeader|FPGAManagedBridgeCatalog|FPGAManagedControl)\\.cpp")
    list(APPEND GOLDENGATE_COSPIKE_EXTRA_SOURCES
      lib/Support/CospikeValidation.cpp lib/Transforms/CospikeTokenEngine.cpp
      lib/Support/TargetUtils.cpp)
  endif()
  if(GOLDENGATE_COSPIKE_SOURCES MATCHES "FPGAManagedDriverHeader\\.cpp")
    list(APPEND GOLDENGATE_COSPIKE_EXTRA_SOURCES
      lib/Support/FPGAManagedCospikeHeader.cpp lib/Support/CospikeHeader.cpp)
  endif()
  if(GOLDENGATE_COSPIKE_SOURCES MATCHES "VitisSimulator\\.cpp")
    list(APPEND GOLDENGATE_COSPIKE_EXTRA_SOURCES
      lib/Transforms/CospikeBoundary.cpp lib/Transforms/CospikeTokenEngine.cpp)
  endif()
  foreach(GOLDENGATE_COSPIKE_SOURCE IN LISTS GOLDENGATE_COSPIKE_EXTRA_SOURCES)
    if(NOT GOLDENGATE_COSPIKE_SOURCE IN_LIST GOLDENGATE_COSPIKE_SOURCES)
      target_sources(${GOLDENGATE_COSPIKE_TARGET} PRIVATE ${GOLDENGATE_COSPIKE_SOURCE})
      list(APPEND GOLDENGATE_COSPIKE_SOURCES ${GOLDENGATE_COSPIKE_SOURCE})
    endif()
  endforeach()
endforeach()

# Exact empty Cospike endpoints participate in both control fabrics. Keep
# discovery independent of packet validation for register-only fixtures.
get_property(GOLDENGATE_EMPTY_CONTROL_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(GOLDENGATE_EMPTY_CONTROL_TARGET IN LISTS GOLDENGATE_EMPTY_CONTROL_TARGETS)
  get_target_property(GOLDENGATE_EMPTY_CONTROL_SOURCES ${GOLDENGATE_EMPTY_CONTROL_TARGET} SOURCES)
  set(GOLDENGATE_EMPTY_CONTROL_EXTRA)
  if(GOLDENGATE_EMPTY_CONTROL_SOURCES MATCHES "(ControlAddressDecode|ControlWidgetWrites|CospikeDriverHeader|FPGAManagedCospikeHeader)\\.cpp")
    list(APPEND GOLDENGATE_EMPTY_CONTROL_EXTRA lib/Transforms/CospikeEmptyControl.cpp lib/Transforms/CospikeControlBinding.cpp)
  endif()
  if(GOLDENGATE_EMPTY_CONTROL_SOURCES MATCHES "VitisSimulator\\.cpp")
    list(APPEND GOLDENGATE_EMPTY_CONTROL_EXTRA lib/Transforms/CospikeControlAttachment.cpp lib/Transforms/CospikeEmptyControl.cpp lib/Transforms/CospikeControlBinding.cpp)
  endif()
  if(GOLDENGATE_EMPTY_CONTROL_TARGET STREQUAL "goldengate-cospike-driver-header-test")
    list(APPEND GOLDENGATE_EMPTY_CONTROL_EXTRA lib/Transforms/CospikeControlAttachment.cpp)
  endif()
  foreach(GOLDENGATE_EMPTY_CONTROL_SOURCE IN LISTS GOLDENGATE_EMPTY_CONTROL_EXTRA)
    if(NOT GOLDENGATE_EMPTY_CONTROL_SOURCE IN_LIST GOLDENGATE_EMPTY_CONTROL_SOURCES)
      target_sources(${GOLDENGATE_EMPTY_CONTROL_TARGET} PRIVATE ${GOLDENGATE_EMPTY_CONTROL_SOURCE})
    endif()
  endforeach()
endforeach()
