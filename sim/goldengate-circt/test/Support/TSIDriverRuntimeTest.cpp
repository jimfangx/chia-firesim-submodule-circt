// See LICENSE for license details.
#include "bridges/tsibridge.h"
#include "bridges/loadmem.h"
#include "core/simif.h"
#include <stdexcept>
#include <cstdio>
// The harness supplies MMIO only. Bridge, queues, FESVR and LoadMem code are real.
simif_t::simif_t(const TargetConfig &c) : config(c) {}
simif_t::~simif_t() = default;
CPUManagedStreamIO &simif_t::get_cpu_managed_stream_io() { throw std::runtime_error("unexpected CPU stream"); }
FPGAManagedStreamIO &simif_t::get_fpga_managed_stream_io() { throw std::runtime_error("unexpected FPGA stream"); }
int simif_t::run(simulation_t &) { throw std::runtime_error("unexpected simulation loop"); }
struct Mock : simif_t {
  unsigned writes=0;
  std::map<size_t,uint32_t> values;
  Mock(const TargetConfig &c):simif_t(c){}
  void write(size_t a,uint32_t d) override { values[a]=d;++writes; }
  uint32_t read(size_t) override {throw std::runtime_error("unexpected MMIO read");}
};
#ifdef TSI_SOURCE_NONE_HEADER
void generatedNone(simif_t &simif, widget_registry_t &registry,
                   const std::vector<std::string> &args) {
#define GET_BRIDGE_CONSTRUCTOR
#include TSI_SOURCE_NONE_HEADER
#undef GET_BRIDGE_CONSTRUCTOR
}
void generatedSome(simif_t &simif, widget_registry_t &registry,
                   const std::vector<std::string> &args) {
#define GET_BRIDGE_CONSTRUCTOR
#include TSI_SOURCE_SOME_HEADER
#undef GET_BRIDGE_CONSTRUCTOR
}
#endif
int main() {
 TargetConfig c{{12,25,32},{16,34,64},0,std::nullopt,std::nullopt,{256,0},"no-dram"};Mock s(c);
 TSIBRIDGEMODULE_struct mmio{0,1,2,3,4,5,6,7,8};
 std::vector<std::string> args{"none"};
 { tsibridge_t t(s,mmio,0,args,false,0); }
 { tsibridge_t t(s,mmio,0,args,false,0); t.init(); }
 if(s.writes!=2)throw std::runtime_error("no-memory init did not start serial bridge");
 LOADMEMWIDGET_struct lm{};loadmem_t load(s,lm,0,args,c.mem,2);
 { tsibridge_t t(s,load,mmio,0,args,true,0);t.init(); }
 if(s.writes!=4)throw std::runtime_error("existing memory init changed");
#ifdef TSI_SOURCE_NONE_HEADER
 { widget_registry_t registry;generatedNone(s,registry,args);
   if(registry.get_widget_opt<loadmem_t>())throw std::runtime_error("unexpected LoadMem widget");
   auto bridges=registry.get_bridges<tsibridge_t>();
   if(bridges.size()!=1)throw std::runtime_error("missing generated TSI");
   bridges.front()->init(); }
 { widget_registry_t registry;
   registry.add_widget(new loadmem_t(s,lm,0,args,c.mem,2));
   generatedSome(s,registry,args);registry.get_bridges<tsibridge_t>().front()->init(); }
 if(s.writes!=8||s.values[280]!=2004765||s.values[288]!=1)
   throw std::runtime_error("generated constructor initialized wrong MMIO");
#endif
 puts("PASS real TSI driver and FESVR: no-LoadMem construction, destruction, init and existing memory constructor");
}
