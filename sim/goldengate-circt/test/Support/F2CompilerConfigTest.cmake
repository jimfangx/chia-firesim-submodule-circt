# Test configuration selection before opening a target. In particular, an
# FRFCFS selection must reach import without falling back to latency-pipe RTL.
if(NOT DEFINED COMPILER OR NOT DEFINED WORK)
  message(FATAL_ERROR "COMPILER and WORK are required")
endif()
file(MAKE_DIRECTORY "${WORK}")
function(check_config config expected)
  execute_process(
    COMMAND "${COMPILER}" "${WORK}/absent-input.fir"
      --annotation-file "${WORK}/absent-input.json" --output-dir "${WORK}"
      --compile-baseline --platform-config "${config}" ${ARGN}
    RESULT_VARIABLE result ERROR_VARIABLE error OUTPUT_VARIABLE output
    TIMEOUT 10)
  if(NOT result EQUAL 1 OR NOT error MATCHES "${expected}")
    message(FATAL_ERROR "${config}: exit ${result}\n${output}\n${error}")
  endif()
endfunction()
check_config(BaseF2Config "cannot read FIRRTL")
foreach(reuse IN ITEMS "0,2" "4,8" "16,2147483647")
  check_config(BaseF2Config "cannot read FIRRTL" "--host-memory-id-reuse=${reuse}")
endforeach()
foreach(reuse IN ITEMS "" "4" ",8" "4," "4,0" "4,-1" "17,8" "-1,8" "4,2147483648" "4,8,2")
  check_config(BaseF2Config "--host-memory-id-reuse requires" "--host-memory-id-reuse=${reuse}")
endforeach()
check_config(BaseF2Config "duplicate --host-memory-id-reuse"
  "--host-memory-id-reuse=0,2" "--host-memory-id-reuse=4,8")
check_config(BaseXilinxVCU118Config "cannot read FIRRTL"
  "--host-memory-id-reuse=7,8")
check_config(LBP32R32W_BaseF2Config "cannot read FIRRTL")
check_config(LBP32R32W_BaseXilinxAlveoU250Config "cannot read FIRRTL")
check_config(LBP32R32W_BaseCorigineMimicTurboGTConfig "cannot read FIRRTL")
check_config(LBP32R32W_LBP32R32W_BaseF2Config "duplicate LBP32R32W")
check_config(LBP32R32W_FCFS16GBQuadRank_BaseF2Config "conflicting memory")
check_config(FRFCFS16GBQuadRank_LBP32R32W_BaseF2Config "conflicting memory")
check_config(DefaultF2Config "cannot read FIRRTL")
check_config(DefaultF2FRFCFS16GBQuadRankConfig "cannot read FIRRTL")
check_config(DefaultF2FRFCFS64GBQuadRankConfig "cannot read FIRRTL")
check_config(DefaultF2LLCConfig "cannot read FIRRTL")
check_config(WithAutoCounterPrintf_DefaultF2LLCConfig "cannot read FIRRTL")
check_config(DefaultF2LLCConfig_BaseF2Config "duplicate or conflicting base")
check_config(DefaultF2FRFCFS64GBQuadRankConfig_FCFS8GBQuadRank "conflicting memory")
check_config(DefaultF2BankedLLCConfig "unsupported Golden Gate platform configuration")
foreach(profile IN ITEMS FCFS8GBQuadRank FCFS8GBQuadRankLLC4MB
    FRFCFS8GBQuadRank FRFCFS8GBQuadRankLLC4MB FRFCFS64GBQuadRank FRFCFS64GBQuadRankLLC4MB
    FRFCFS16GBQuadRankBankedLLC4MB FRFCFS64GBQuadRankBankedLLC4MB)
  check_config(${profile}_BaseF2Config "cannot read FIRRTL")
  check_config(${profile}_BaseCorigineMimicTurboGTConfig "cannot read FIRRTL")
  check_config(${profile}_${profile}_BaseF2Config "duplicate ${profile}")
endforeach()
check_config(FCFS16GBQuadRank_DefaultF2Config "cannot read FIRRTL")
check_config(FCFS16GBQuadRank_BaseF2Config "cannot read FIRRTL")
check_config(FCFS16GBQuadRankLLC4MB_BaseF2Config "cannot read FIRRTL")
check_config(FCFS16GBQuadRankLLC4MB_BaseCorigineMimicTurboGTConfig "cannot read FIRRTL")
check_config(FCFS16GBQuadRankLLC4MB_FCFS16GBQuadRankLLC4MB_BaseF2Config "duplicate FCFS16GBQuadRankLLC4MB")
check_config(FCFS16GBQuadRankLLC4MB_FCFS16GBQuadRank_BaseF2Config "conflicting memory")
check_config(FRFCFS16GBQuadRank_BaseF2Config "cannot read FIRRTL")
check_config(FRFCFS16GBQuadRank_DefaultF2Config "cannot read FIRRTL")
check_config(FCFS16GBQuadRank_FCFS16GBQuadRank_BaseF2Config "duplicate FCFS16GBQuadRank")
check_config(FRFCFS16GBQuadRank_FCFS16GBQuadRank_BaseF2Config "conflicting memory")
check_config(FRFCFS16GBQuadRankLLC4MB_FRFCFS16GBQuadRank_BaseF2Config "conflicting memory")
check_config(FCFS16GBQuadRank_BaseXilinxAlveoU250Config "cannot read FIRRTL")
check_config(FRFCFS16GBQuadRank_BaseXilinxAlveoU250Config "cannot read FIRRTL")
check_config(DefaultF2Config_BaseF2Config "duplicate or conflicting base")
check_config(BaseF2Config "cannot read FIRRTL" --emit-debug-snapshots)
check_config(BaseF2Config "duplicate --emit-debug-snapshots"
  --emit-debug-snapshots --emit-debug-snapshots)
check_config(BaseXilinxAlveoU250Config "cannot read FIRRTL")
check_config(BaseXilinxAlveoU200Config "cannot read FIRRTL")
check_config(BaseCorigineMimicTurboGTConfig "cannot read FIRRTL")
check_config(BaseXilinxAlveoV80Config "cannot read FIRRTL")
check_config(BaseNitefuryConfig "cannot read FIRRTL")
check_config(FCFS16GBQuadRankLLC4MB_BaseNitefuryConfig "cannot read FIRRTL")
check_config(WithAutoCounter_LBP32R32W_BaseNitefuryConfig "cannot read FIRRTL")
check_config(BaseNitefuryConfig_BaseF2Config "duplicate or conflicting base")
check_config(BaseXilinxVCU118Config "cannot read FIRRTL")
check_config(BaseF1Config "cannot read FIRRTL")
check_config(FRFCFS16GBQuadRankLLC4MB_BaseF1Config "cannot read FIRRTL")
check_config(BaseF1Config_BaseXilinxVCU118Config "duplicate or conflicting base")
check_config(FRFCFS16GBQuadRankLLC4MB_BaseXilinxVCU118Config "cannot read FIRRTL")
check_config(BaseXilinxVCU118Config_BaseXilinxAlveoV80Config "duplicate or conflicting base")
check_config(FRFCFS16GBQuadRankLLC4MB_BaseXilinxAlveoV80Config "cannot read FIRRTL")
check_config(BaseXilinxAlveoV80Config_BaseCorigineMimicTurboGTConfig "duplicate or conflicting base")
check_config(FRFCFS16GBQuadRankLLC4MB_BaseCorigineMimicTurboGTConfig "cannot read FIRRTL")
check_config(WithAutoCounter_BaseCorigineMimicTurboGTConfig "cannot read FIRRTL")
check_config(BaseCorigineMimicTurboGTConfig_BaseF2Config "duplicate or conflicting base")
check_config(BaseXilinxAlveoU250Config_BaseCorigineMimicTurboGTConfig "duplicate or conflicting base")
check_config(BaseXilinxAlveoU280Config "cannot read FIRRTL")
check_config(WithAutoILA_BaseXilinxAlveoU200Config "cannot read FIRRTL")
check_config(WithAutoCounter_BaseXilinxAlveoU280Config "cannot read FIRRTL")
check_config(BaseXilinxAlveoU200Config_BaseXilinxAlveoU250Config "duplicate or conflicting base")
check_config(BaseXilinxAlveoU280Config_BaseF2Config "duplicate or conflicting base")
check_config(FRFCFS16GBQuadRank_BaseXilinxAlveoU200Config "cannot read FIRRTL")
check_config(WithAutoILA_BaseF2Config "cannot read FIRRTL")
check_config(BaseF2Config_BaseXilinxAlveoU250Config "duplicate or conflicting base")
check_config(BaseF2Config_BaseF2Config "duplicate or conflicting base")
check_config(WithAutoILA "requires a supported base platform configuration")
check_config(WithAutoILA_FRFCFS16GBQuadRankLLC4MB_BaseF2Config
  "cannot read FIRRTL")
check_config(FRFCFS16GBQuadRankLLC4MB_BaseF2Config "cannot read FIRRTL")
check_config(FRFCFS16GBQuadRankLLC4MB_BaseXilinxAlveoU250Config
  "cannot read FIRRTL")
check_config(FRFCFS16GBQuadRankLLC4MB_FRFCFS16GBQuadRankLLC4MB_BaseF2Config
  "duplicate FRFCFS16GBQuadRankLLC4MB")
check_config(BaseF2Config "cannot read FIRRTL"
  --stop-after-print-host-binding)
check_config(BaseXilinxAlveoU250Config "cannot read FIRRTL"
  --enable-autocounter-printf)
check_config(BaseXilinxAlveoU250Config "cannot read FIRRTL"
  --enable-autocounter-printf --stop-after-print-host-binding)
check_config(BaseXilinxAlveoU250Config "duplicate --enable-autocounter-printf"
  --enable-autocounter-printf --enable-autocounter-printf)
check_config(BaseF2Config "cannot read FIRRTL"
  --enable-autocounter-printf --stop-after-print-host-binding)
check_config(WithPrintfSynthesis_BaseF2Config "cannot read FIRRTL")
check_config(WithAutoCounterPrintf_BaseF2Config "cannot read FIRRTL")
check_config(WithAutoCounter_WithPrintfSynthesis_BaseF2Config "cannot read FIRRTL")
check_config(BaseF2Config "cannot read FIRRTL" --enable-autocounter-csv)
check_config(BaseF2Config "duplicate --enable-autocounter-csv" --enable-autocounter-csv --enable-autocounter-csv)
check_config(WithAutoCounterPrintf_BaseF2Config "mutually exclusive" --enable-autocounter-csv)
check_config(MTModels_BaseF2Config "cannot read FIRRTL")
check_config(WithModelMultiThreading_BaseF2Config "cannot read FIRRTL")
check_config(BaseF2Config "cannot read FIRRTL" --enable-synth-prints)
check_config(BaseF2Config "duplicate --enable-synth-prints" --enable-synth-prints --enable-synth-prints)
check_config(BaseF2Config "cannot read FIRRTL" --enable-multithreading)
check_config(BaseF2Config "duplicate --enable-multithreading" --enable-multithreading --enable-multithreading)
check_config(BaseF2Config "cannot read FIRRTL" --nic-mode=normal)
check_config(BaseF2Config "cannot read FIRRTL" --nic-mode=loopback)
check_config(BaseF2Config "--nic-mode must be normal or loopback" --nic-mode=invalid)
check_config(BaseF2Config "duplicate --nic-mode" --nic-mode=normal --nic-mode=loopback)
message(STATUS "F2/U250 and enabled Print/threading production configuration selection passed")

# A small diagnostic reaches the real importer and early transformations. Inspect
# the explicit platform handoff before functional materialization, without
# elaborating a target or running a long acceptance job.
file(WRITE "${WORK}/profile.fir" "FIRRTL version 1.2.0\ncircuit Profile:\n  module Profile:\n    input clock : Clock\n    skip\n")
file(WRITE "${WORK}/profile.json" [=[
[{"class":"midas.passes.fame.FAMEChannelConnectionAnnotation",
  "globalName":"clocks","sinks":["~Profile|Profile>clock"],
  "channelInfo":{"class":"midas.passes.fame.TargetClockChannel",
    "clockInfo":[{"name":"base","multiplier":1,"divisor":1}],
    "perClockMFMR":[1]}}]
]=])
foreach(config IN ITEMS BaseF2Config DefaultF2Config
    DefaultF2FRFCFS16GBQuadRankConfig DefaultF2FRFCFS64GBQuadRankConfig DefaultF2LLCConfig
    FCFS8GBQuadRank_BaseF2Config FCFS8GBQuadRankLLC4MB_BaseCorigineMimicTurboGTConfig
    FRFCFS8GBQuadRank_BaseXilinxAlveoU250Config FRFCFS8GBQuadRankLLC4MB_BaseXilinxAlveoV80Config
    FRFCFS64GBQuadRank_BaseF2Config FRFCFS64GBQuadRankLLC4MB_BaseXilinxAlveoU250Config
    FRFCFS16GBQuadRankBankedLLC4MB_BaseF2Config
    FRFCFS64GBQuadRankBankedLLC4MB_BaseCorigineMimicTurboGTConfig
    BaseXilinxAlveoV80Config FRFCFS16GBQuadRankLLC4MB_BaseXilinxAlveoV80Config
    BaseCorigineMimicTurboGTConfig FRFCFS16GBQuadRankLLC4MB_BaseCorigineMimicTurboGTConfig
    FCFS16GBQuadRank_BaseXilinxAlveoU200Config
    FRFCFS16GBQuadRank_BaseXilinxAlveoU250Config
    FRFCFS16GBQuadRankLLC4MB_BaseXilinxAlveoU280Config
    FCFS16GBQuadRank_DefaultF2Config FCFS16GBQuadRank_BaseF2Config
    FRFCFS16GBQuadRank_BaseF2Config WithAutoILA_FRFCFS16GBQuadRankLLC4MB_BaseF2Config)
  if(config MATCHES "FRFCFS|DefaultF2LLCConfig")
    set(capacity 32)
  else()
    set(capacity 16)
  endif()
  set(profile_dir "${WORK}/profile-${config}")
  # Configuration switches can omit a pass whose snapshot existed in an
  # earlier invocation. Inspect only snapshots from this invocation.
  file(REMOVE_RECURSE "${profile_dir}")
  execute_process(COMMAND "${COMPILER}" "${WORK}/profile.fir"
    --annotation-file "${WORK}/profile.json" --output-dir "${profile_dir}"
    --compile-baseline --emit-debug-snapshots --platform-config "${config}"
    RESULT_VARIABLE result ERROR_VARIABLE error OUTPUT_VARIABLE output TIMEOUT 15)
  if(NOT result EQUAL 1 OR NOT error MATCHES "(FAME model has no data channels|model has no data channels)")
    message(FATAL_ERROR "${config} did not reach expected FAME boundary: ${result}\n${output}\n${error}")
  endif()
  file(GLOB snapshots "${profile_dir}/*.mlir")
  if(NOT snapshots)
    message(FATAL_ERROR "${config} emitted no diagnostic snapshots")
  endif()
  if(config MATCHES "F2")
    set(host_bits 36)
  elseif(config MATCHES "V80")
    set(host_bits 35)
  elseif(config MATCHES "Corigine")
    set(host_bits 33)
  else()
    set(host_bits 34)
  endif()
  if(config MATCHES "V80")
    set(cpu_bits 6)
  else()
    set(cpu_bits 16)
  endif()
  if(config MATCHES "V80|F2")
    set(qsfp false)
  else()
    set(qsfp true)
  endif()
  foreach(snapshot IN LISTS snapshots)
    file(READ "${snapshot}" ir)
    if(config MATCHES "BankedLLC")
      if(NOT ir MATCHES "goldengate.fasedLLCBanks = 2 : i32" OR
          NOT ir MATCHES "goldengate.fasedDRAMProfile = \"frfcfs-llc\"")
        message(FATAL_ERROR "${snapshot}: missing banked LLC profile selection")
      endif()
    elseif(ir MATCHES "goldengate.fasedLLCBanks")
      message(FATAL_ERROR "${snapshot}: single-bank profile changed its legacy attribute handoff")
    endif()
    if(config MATCHES "8GB")
      set(dram_bits 33)
    elseif(config MATCHES "64GB|DefaultF2LLCConfig")
      set(dram_bits 36)
    else()
      set(dram_bits 34)
    endif()
    if(dram_bits EQUAL 34)
      if(ir MATCHES "goldengate.fasedDRAMSizeBits")
        message(FATAL_ERROR "${snapshot}: default DDR organization should retain the legacy attribute handoff")
      endif()
    elseif(NOT ir MATCHES "goldengate.fasedDRAMSizeBits = ${dram_bits} : i32")
      message(FATAL_ERROR "${snapshot}: missing independent DDR size ${dram_bits}")
    endif()
    if(NOT ir MATCHES "goldengate.cpuManagedIDBits = ${cpu_bits} : i32" OR
        NOT ir MATCHES "goldengate.platformHasQSFP = ${qsfp}")
      message(FATAL_ERROR "${snapshot}: missing explicit CPU ID/QSFP geometry")
    endif()
    if(NOT ir MATCHES "goldengate.hostMemoryAddressBits = ${host_bits} : i32")
      message(FATAL_ERROR "${snapshot}: missing physical host address width ${host_bits}")
    endif()
    if(config MATCHES "DefaultF2Config" AND
        (ir MATCHES "goldengate.f2PCIM = false" OR
         ir MATCHES "goldengate.tokenIrrevocabilityAssertions = true"))
      message(FATAL_ERROR "${snapshot}: DefaultF2 selected legacy example debug/platform settings")
    endif()
    if(NOT ir MATCHES "goldengate.fasedBaseCapacity = ${capacity} : i32")
      message(FATAL_ERROR "${snapshot}: missing explicit platform capacity ${capacity}")
    endif()
  endforeach()
endforeach()
message(STATUS "Actual F2 importer preserves explicit LBP16 / FRFCFS32 capacity handoff")
