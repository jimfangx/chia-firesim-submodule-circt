// See LICENSE for license details.
// Two emitted RTL implementations plus a transaction-order/data scoreboard.
#include "VCompare.h"
#include "verilated.h"
#include <array>
#include <deque>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>
struct Transaction {
  unsigned id,length,sent=0,received=0;
  uint64_t serial;
  bool scheduled=false;
};
struct Test {
  VCompare dut;
  unsigned capacity,dataBits,maxBeats;
  std::mt19937_64 random;
  std::array<std::deque<Transaction *>,16> host,logical;
  std::vector<std::unique_ptr<Transaction>> storage;
  Transaction *sending=nullptr,*active=nullptr;
  uint64_t cycle=0,serial=0,retired=0,hostBeats=0,retries=0,exhausted=0,chained=0,
      collisions=0,resets=0;
  unsigned live=0;
  Test(unsigned n,unsigned d,unsigned b):capacity(n),dataBits(d),maxBeats(b),random(0xc01d0e9ULL+n+d+b){}
  void require(bool value,const char *message) {
    if(!value)throw std::runtime_error(std::string(message)+" cycle="+std::to_string(cycle)+
        " active="+std::to_string(active?active->serial:0)+" sending="+
        std::to_string(sending?sending->serial:0));
  }
  uint32_t word(Transaction *t,unsigned beat,unsigned i) {
    uint64_t x=t->serial*0x9e3779b97f4a7c15ULL+beat*0xd1b54a32d192ed03ULL+i*0x94d049bb133111ebULL;
    x^=x>>31;x*=0xbf58476d1ce4e5b9ULL;x^=x>>27;
    return uint32_t(x^(x>>32));
  }
  Transaction *add(unsigned id,unsigned length) {
    require(live<capacity,"scoreboard overcommitted physical request limit");
    auto p=std::make_unique<Transaction>();p->id=id;p->length=length;p->serial=++serial;
    auto *t=p.get();storage.push_back(std::move(p));host[id].push_back(t);logical[id].push_back(t);++live;return t;
  }
  void settle() {dut.clock=0;dut.eval();}
  void compare() {
    require(dut.n_enqReady==dut.s_enqReady,"host readiness differs from source");
    require(dut.n_hValid==dut.s_hValid,"target token readiness differs from source");
    if(active&&dut.s_hValid&&!dut.reset) {
      require(dut.n_id==dut.s_id&&dut.s_id==active->id,"response ID or ordering differs");
      require(dut.n_last==dut.s_last&&bool(dut.s_last)==(active->received+1==active->length),"response last differs");
      require(dut.n_resp==0&&dut.s_resp==0&&dut.n_user==0&&dut.s_user==0,"response defaults differ");
      for(unsigned i=0;i<32;++i) {
        uint32_t expected=i*32<dataBits?word(active,active->received,i):0;
        if(dataBits<32&&i==0)expected&=(uint32_t(1)<<dataBits)-1;
        require(dut.n_data[i]==dut.s_data[i]&&dut.s_data[i]==expected,"response data or per-ID FIFO order differs");
      }
    }
  }
  void tick() {dut.clock=1;dut.eval();dut.clock=0;dut.eval();++cycle;}
  void reset() {
    for(auto &q:host)q.clear();for(auto &q:logical)q.clear();
    active=sending=nullptr;live=0;++resets;
    dut.reset=1;dut.hostValid=0;dut.fire=0;dut.reqValid=0;dut.targetReady=0;
    for(unsigned i=0;i<3;++i){settle();compare();tick();}
    dut.reset=0;settle();
  }
  Transaction *next(bool done,unsigned pick) {
    for(unsigned offset=0;offset<16;++offset) {
      auto &q=logical[(pick+offset)%16];size_t index=0;
      if(active&&done&&!q.empty()&&q.front()==active)index=1;
      if(index<q.size()&&!q[index]->scheduled)return q[index];
    }
    return nullptr;
  }
  void step(bool allowFire,bool allowReady,bool send,bool create=false,bool allHot=false) {
    if(create&&live<capacity&&random()%3==0)add(allHot?15:(random()%3?15:random()%16),1+random()%maxBeats);
    dut.reset=0;dut.hostValid=0;dut.fire=0;dut.reqValid=0;
    dut.reqId=random()%16;dut.hostId=random()%16;dut.hostLast=random()&1;
    dut.targetReady=allowReady;dut.hostResp=random()%4;dut.hostUser=random()&1;
    settle();compare();
    if(!sending&&dut.s_enqReady) {
      unsigned pick=random()%16;
      for(unsigned i=0;i<16;++i)if(!host[(pick+i)%16].empty()) {sending=host[(pick+i)%16].front();break;}
    }
    if(sending&&send) {
      dut.hostValid=1;dut.hostId=sending->id;dut.hostLast=sending->sent+1==sending->length;
      for(unsigned i=0;i<32;++i)dut.hostData[i]=word(sending,sending->sent,i);
    }
    settle();compare();
    dut.fire=allowFire&&dut.s_hValid;
    bool done=active&&dut.fire&&dut.targetReady&&dut.s_last;
    Transaction *requested=(!active||done)?next(done,random()%16):nullptr;
    if(requested){dut.reqValid=1;dut.reqId=requested->id;}
    settle();compare();
    bool acceptRequest=dut.fire&&dut.reqValid;
    bool acceptHost=dut.hostValid&&dut.s_enqReady;
    bool pop=active&&dut.fire&&dut.targetReady;
    if(active&&!dut.s_hValid)++retries;
    if(!dut.s_enqReady)++exhausted;
    if(done&&acceptRequest)++chained;
    if(acceptRequest&&acceptHost&&sending->sent==0&&sending!=requested&&sending->id==requested->id)++collisions;
    Transaction *old=active;
    if(pop)++old->received;
    if(acceptHost) {
      ++hostBeats;
      if(++sending->sent==sending->length){host[sending->id].pop_front();sending=nullptr;}
    }
    if(done) {require(old->received==old->length,"premature transaction retirement");logical[old->id].pop_front();active=nullptr;--live;++retired;}
    if(acceptRequest){requested->scheduled=true;active=requested;}
    tick();
  }
  void run() {
    reset();
    // Saturate the pool with one hot virtual ID, then drain and chain requests.
    for(unsigned i=0;i<capacity;++i)add(15,maxBeats);
    for(unsigned i=0;i<capacity*maxBeats*2+32;++i)step(false,false,true);
    require(!dut.s_enqReady,"directed fill did not exhaust the physical pool");
    for(unsigned i=0;i<capacity*maxBeats*2+64;++i)step(true,true,true);
    require(live==0,"directed hot-ID drain failed");
    if(capacity>1) {
      // The sole head/tail is translated as a new same-ID response allocates.
      auto *a=add(7,1);
      while(a->sent!=1)step(false,false,true);
      add(7,1);step(true,true,true);
      for(unsigned i=0;i<32;++i)step(true,true,true);
      require(live==0&&collisions>0,"allocation/head-pop collision was not exercised");
    }
    for(unsigned i=0;i<40000;++i) {
      if(i&&i%7901==0)reset();
      step(random()%5!=0,random()%4!=0,random()%4!=0,true);
    }
    for(unsigned i=0;i<capacity*maxBeats*8+256;++i)step(true,true,true);
    require(live==0,"random traffic did not drain");
    require(retired>100&&hostBeats>100&&retries>0&&exhausted>0,"insufficient protocol coverage");
    std::cout<<"{\"cycles\":"<<cycle<<",\"retired\":"<<retired<<",\"host_beats\":"<<hostBeats
      <<",\"retry_stalls\":"<<retries<<",\"pool_exhausted\":"<<exhausted<<",\"chained\":"<<chained
      <<",\"allocation_lookup_collisions\":"<<collisions<<",\"resets\":"<<resets<<"}\n";
  }
};
int main(int argc,char **argv) {
  Verilated::commandArgs(argc,argv);
  try {if(argc!=4)throw std::runtime_error("capacity dataBits maxBeats required");Test t(std::stoul(argv[1]),std::stoul(argv[2]),std::stoul(argv[3]));t.run();return 0;}
  catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
