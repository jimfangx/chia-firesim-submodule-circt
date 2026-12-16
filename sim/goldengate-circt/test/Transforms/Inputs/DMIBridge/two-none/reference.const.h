#ifdef GET_INCLUDES
#include "bridges/dmibridge.h"
#endif // GET_INCLUDES
#ifdef GET_SUBSTRUCT_CHECKS
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_bits_addr) == 0 * sizeof(uint64_t), "invalid in_bits_addr");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_bits_data) == 1 * sizeof(uint64_t), "invalid in_bits_data");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_bits_op) == 2 * sizeof(uint64_t), "invalid in_bits_op");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_valid) == 3 * sizeof(uint64_t), "invalid in_valid");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_ready) == 4 * sizeof(uint64_t), "invalid in_ready");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_bits_data) == 5 * sizeof(uint64_t), "invalid out_bits_data");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_bits_resp) == 6 * sizeof(uint64_t), "invalid out_bits_resp");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_valid) == 7 * sizeof(uint64_t), "invalid out_valid");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_ready) == 8 * sizeof(uint64_t), "invalid out_ready");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, step_size) == 9 * sizeof(uint64_t), "invalid step_size");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, done) == 10 * sizeof(uint64_t), "invalid done");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, start) == 11 * sizeof(uint64_t), "invalid start");\
static_assert(sizeof(DMIBRIDGEMODULE_struct) == 12 * sizeof(uint64_t), "invalid structure"); \

#endif // DMIBRIDGEMODULE_checks
#ifdef GET_BRIDGE_CONSTRUCTOR
registry.add_widget(new dmibridge_t(
  simif,
  registry.get_widget<loadmem_t>(),
DMIBRIDGEMODULE_struct{
    .in_bits_addr = 4096,
    .in_bits_data = 4100,
    .in_bits_op = 4104,
    .in_valid = 4108,
    .in_ready = 4112,
    .out_bits_data = 4116,
    .out_bits_resp = 4120,
    .out_valid = 4124,
    .out_ready = 4128,
    .step_size = 4132,
    .done = 4136,
    .start = 4140,
},
  0,
  args
  ,  false
,  0ULL
));
#endif // GET_BRIDGE_CONSTRUCTOR
#ifdef GET_INCLUDES
#include "bridges/dmibridge.h"
#endif // GET_INCLUDES
#ifdef GET_SUBSTRUCT_CHECKS
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_bits_addr) == 0 * sizeof(uint64_t), "invalid in_bits_addr");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_bits_data) == 1 * sizeof(uint64_t), "invalid in_bits_data");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_bits_op) == 2 * sizeof(uint64_t), "invalid in_bits_op");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_valid) == 3 * sizeof(uint64_t), "invalid in_valid");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, in_ready) == 4 * sizeof(uint64_t), "invalid in_ready");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_bits_data) == 5 * sizeof(uint64_t), "invalid out_bits_data");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_bits_resp) == 6 * sizeof(uint64_t), "invalid out_bits_resp");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_valid) == 7 * sizeof(uint64_t), "invalid out_valid");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, out_ready) == 8 * sizeof(uint64_t), "invalid out_ready");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, step_size) == 9 * sizeof(uint64_t), "invalid step_size");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, done) == 10 * sizeof(uint64_t), "invalid done");\
static_assert(offsetof(DMIBRIDGEMODULE_struct, start) == 11 * sizeof(uint64_t), "invalid start");\
static_assert(sizeof(DMIBRIDGEMODULE_struct) == 12 * sizeof(uint64_t), "invalid structure"); \

#endif // DMIBRIDGEMODULE_checks
#ifdef GET_BRIDGE_CONSTRUCTOR
registry.add_widget(new dmibridge_t(
  simif,
  registry.get_widget<loadmem_t>(),
DMIBRIDGEMODULE_struct{
    .in_bits_addr = 4160,
    .in_bits_data = 4164,
    .in_bits_op = 4168,
    .in_valid = 4172,
    .in_ready = 4176,
    .out_bits_data = 4180,
    .out_bits_resp = 4184,
    .out_valid = 4188,
    .out_ready = 4192,
    .step_size = 4196,
    .done = 4200,
    .start = 4204,
},
  1,
  args
  ,  false
,  0ULL
));
#endif // GET_BRIDGE_CONSTRUCTOR
