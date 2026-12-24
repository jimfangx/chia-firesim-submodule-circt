FIRRTL version 1.2.0
circuit VitisShim :
  extmodule FPGATop :
    input clock : Clock
    input reset : UInt<1>
    input ctrl : { aw : { flip ready : UInt<1>, valid : UInt<1>, bits : { addr : UInt<12>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, region : UInt<4>, id : UInt<1>, user : UInt<1>}}, w : { flip ready : UInt<1>, valid : UInt<1>, bits : { data : UInt<32>, last : UInt<1>, id : UInt<1>, strb : UInt<4>, user : UInt<1>}}, flip b : { flip ready : UInt<1>, valid : UInt<1>, bits : { resp : UInt<2>, id : UInt<1>, user : UInt<1>}}, ar : { flip ready : UInt<1>, valid : UInt<1>, bits : { addr : UInt<12>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, region : UInt<4>, id : UInt<1>, user : UInt<1>}}, flip r : { flip ready : UInt<1>, valid : UInt<1>, bits : { resp : UInt<2>, data : UInt<32>, last : UInt<1>, id : UInt<1>, user : UInt<1>}}}
    output mem_0 : { aw : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<16>, addr : UInt<34>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, user : { }, echo : { }}}, w : { flip ready : UInt<1>, valid : UInt<1>, bits : { data : UInt<64>, strb : UInt<8>, last : UInt<1>, user : { }}}, flip b : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<16>, resp : UInt<2>, user : { }, echo : { }}}, ar : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<16>, addr : UInt<34>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, user : { }, echo : { }}}, flip r : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<16>, data : UInt<64>, resp : UInt<2>, user : { }, echo : { }, last : UInt<1>}}}
    output fpga_managed_axi4 : { aw : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<4>, addr : UInt<22>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, user : { }, echo : { }}}, w : { flip ready : UInt<1>, valid : UInt<1>, bits : { data : UInt<512>, strb : UInt<64>, last : UInt<1>, user : { }}}, flip b : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<4>, resp : UInt<2>, user : { }, echo : { }}}, ar : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<4>, addr : UInt<22>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, user : { }, echo : { }}}, flip r : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<4>, data : UInt<512>, resp : UInt<2>, user : { }, echo : { }, last : UInt<1>}}}
    defname = FPGATop


  extmodule firesim_clocking :
    input clk_in1 : Clock
    output clk_out1 : Clock
    input reset : AsyncReset
    output locked : UInt<1>
    defname = firesim_clocking


  extmodule xpm_cdc_sync_rst :
    input dest_clk : Clock
    output dest_rst : UInt<1>
    input src_rst : UInt<1>
    defname = xpm_cdc_sync_rst
    parameter DEST_SYNC_FF = 4
    parameter INIT = 1
    parameter INIT_SYNC_FF = 1


  extmodule ctrl_cdc :
    input s_axi_aclk : Clock
    input s_axi_aresetn : AsyncReset
    input s_axi : { awaddr : UInt<12>, awprot : UInt<3>, awvalid : UInt<1>, flip awready : UInt<1>, wdata : UInt<32>, wstrb : UInt<4>, wvalid : UInt<1>, flip wready : UInt<1>, flip bresp : UInt<2>, flip bvalid : UInt<1>, bready : UInt<1>, araddr : UInt<12>, arprot : UInt<3>, arvalid : UInt<1>, flip arready : UInt<1>, flip rdata : UInt<32>, flip rresp : UInt<2>, flip rvalid : UInt<1>, rready : UInt<1>}
    input m_axi_aclk : Clock
    input m_axi_aresetn : AsyncReset
    output m_axi : { awaddr : UInt<12>, awprot : UInt<3>, awvalid : UInt<1>, flip awready : UInt<1>, wdata : UInt<32>, wstrb : UInt<4>, wvalid : UInt<1>, flip wready : UInt<1>, flip bresp : UInt<2>, flip bvalid : UInt<1>, bready : UInt<1>, araddr : UInt<12>, arprot : UInt<3>, arvalid : UInt<1>, flip arready : UInt<1>, flip rdata : UInt<32>, flip rresp : UInt<2>, flip rvalid : UInt<1>, rready : UInt<1>}
    defname = ctrl_cdc


  module AXI42NastiIdentityModule :
    output io : { flip axi4 : { aw : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<1>, addr : UInt<12>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, user : { }, echo : { }}}, w : { flip ready : UInt<1>, valid : UInt<1>, bits : { data : UInt<32>, strb : UInt<4>, last : UInt<1>, user : { }}}, flip b : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<1>, resp : UInt<2>, user : { }, echo : { }}}, ar : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<1>, addr : UInt<12>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, user : { }, echo : { }}}, flip r : { flip ready : UInt<1>, valid : UInt<1>, bits : { id : UInt<1>, data : UInt<32>, resp : UInt<2>, user : { }, echo : { }, last : UInt<1>}}}, nasti : { aw : { flip ready : UInt<1>, valid : UInt<1>, bits : { addr : UInt<12>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, region : UInt<4>, id : UInt<1>, user : UInt<1>}}, w : { flip ready : UInt<1>, valid : UInt<1>, bits : { data : UInt<32>, last : UInt<1>, id : UInt<1>, strb : UInt<4>, user : UInt<1>}}, flip b : { flip ready : UInt<1>, valid : UInt<1>, bits : { resp : UInt<2>, id : UInt<1>, user : UInt<1>}}, ar : { flip ready : UInt<1>, valid : UInt<1>, bits : { addr : UInt<12>, len : UInt<8>, size : UInt<3>, burst : UInt<2>, lock : UInt<1>, cache : UInt<4>, prot : UInt<3>, qos : UInt<4>, region : UInt<4>, id : UInt<1>, user : UInt<1>}}, flip r : { flip ready : UInt<1>, valid : UInt<1>, bits : { resp : UInt<2>, data : UInt<32>, last : UInt<1>, id : UInt<1>, user : UInt<1>}}}}

    io.nasti.aw.valid <= io.axi4.aw.valid
    io.nasti.aw.bits.id <= io.axi4.aw.bits.id
    io.nasti.aw.bits.addr <= io.axi4.aw.bits.addr
    io.nasti.aw.bits.len <= io.axi4.aw.bits.len
    io.nasti.aw.bits.size <= io.axi4.aw.bits.size
    io.nasti.aw.bits.burst <= io.axi4.aw.bits.burst
    io.nasti.aw.bits.lock <= io.axi4.aw.bits.lock
    io.nasti.aw.bits.cache <= io.axi4.aw.bits.cache
    io.nasti.aw.bits.prot <= io.axi4.aw.bits.prot
    io.nasti.aw.bits.qos <= io.axi4.aw.bits.qos
    io.nasti.aw.bits.user is invalid
    io.nasti.aw.bits.region <= UInt<1>("h0")
    io.axi4.aw.ready <= io.nasti.aw.ready
    io.nasti.ar.valid <= io.axi4.ar.valid
    io.nasti.ar.bits.id <= io.axi4.ar.bits.id
    io.nasti.ar.bits.addr <= io.axi4.ar.bits.addr
    io.nasti.ar.bits.len <= io.axi4.ar.bits.len
    io.nasti.ar.bits.size <= io.axi4.ar.bits.size
    io.nasti.ar.bits.burst <= io.axi4.ar.bits.burst
    io.nasti.ar.bits.lock <= io.axi4.ar.bits.lock
    io.nasti.ar.bits.cache <= io.axi4.ar.bits.cache
    io.nasti.ar.bits.prot <= io.axi4.ar.bits.prot
    io.nasti.ar.bits.qos <= io.axi4.ar.bits.qos
    io.nasti.ar.bits.user is invalid
    io.nasti.ar.bits.region <= UInt<1>("h0")
    io.axi4.ar.ready <= io.nasti.ar.ready
    io.nasti.w.valid <= io.axi4.w.valid
    io.nasti.w.bits.data <= io.axi4.w.bits.data
    io.nasti.w.bits.strb <= io.axi4.w.bits.strb
    io.nasti.w.bits.last <= io.axi4.w.bits.last
    io.nasti.w.bits.user is invalid
    io.nasti.w.bits.id is invalid
    io.axi4.w.ready <= io.nasti.w.ready
    io.axi4.r.valid <= io.nasti.r.valid
    io.axi4.r.bits.id <= io.nasti.r.bits.id
    io.axi4.r.bits.data <= io.nasti.r.bits.data
    io.axi4.r.bits.resp <= io.nasti.r.bits.resp
    io.axi4.r.bits.last <= io.nasti.r.bits.last
    io.nasti.r.ready <= io.axi4.r.ready
    io.axi4.b.valid <= io.nasti.b.valid
    io.axi4.b.bits.id <= io.nasti.b.bits.id
    io.axi4.b.bits.resp <= io.nasti.b.bits.resp
    io.nasti.b.ready <= io.axi4.b.ready


  extmodule host_mem_cdc :
    input s_axi_aclk : Clock
    input s_axi_aresetn : AsyncReset
    input s_axi : { awid : UInt<16>, awaddr : UInt<64>, awlen : UInt<8>, awsize : UInt<3>, awburst : UInt<2>, awlock : UInt<1>, awcache : UInt<4>, awprot : UInt<3>, awqos : UInt<4>, awvalid : UInt<1>, flip awready : UInt<1>, wdata : UInt<64>, wstrb : UInt<8>, wlast : UInt<1>, wvalid : UInt<1>, flip wready : UInt<1>, flip bid : UInt<16>, flip bresp : UInt<2>, flip bvalid : UInt<1>, bready : UInt<1>, arid : UInt<16>, araddr : UInt<64>, arlen : UInt<8>, arsize : UInt<3>, arburst : UInt<2>, arlock : UInt<1>, arcache : UInt<4>, arprot : UInt<3>, arqos : UInt<4>, arvalid : UInt<1>, flip arready : UInt<1>, flip rid : UInt<16>, flip rdata : UInt<64>, flip rresp : UInt<2>, flip rlast : UInt<1>, flip rvalid : UInt<1>, rready : UInt<1>}
    input m_axi_aclk : Clock
    input m_axi_aresetn : AsyncReset
    output m_axi : { awid : UInt<16>, awaddr : UInt<64>, awlen : UInt<8>, awsize : UInt<3>, awburst : UInt<2>, awlock : UInt<1>, awcache : UInt<4>, awprot : UInt<3>, awqos : UInt<4>, awvalid : UInt<1>, flip awready : UInt<1>, wdata : UInt<64>, wstrb : UInt<8>, wlast : UInt<1>, wvalid : UInt<1>, flip wready : UInt<1>, flip bid : UInt<16>, flip bresp : UInt<2>, flip bvalid : UInt<1>, bready : UInt<1>, arid : UInt<16>, araddr : UInt<64>, arlen : UInt<8>, arsize : UInt<3>, arburst : UInt<2>, arlock : UInt<1>, arcache : UInt<4>, arprot : UInt<3>, arqos : UInt<4>, arvalid : UInt<1>, flip arready : UInt<1>, flip rid : UInt<16>, flip rdata : UInt<64>, flip rresp : UInt<2>, flip rlast : UInt<1>, flip rvalid : UInt<1>, rready : UInt<1>}
    defname = host_mem_cdc


  module VitisShim :
    input ap_rst_n : AsyncReset
    input ap_clk : Clock
    input s_axi_lite : { awaddr : UInt<12>, awprot : UInt<3>, awvalid : UInt<1>, flip awready : UInt<1>, wdata : UInt<32>, wstrb : UInt<4>, wvalid : UInt<1>, flip wready : UInt<1>, flip bresp : UInt<2>, flip bvalid : UInt<1>, bready : UInt<1>, araddr : UInt<12>, arprot : UInt<3>, arvalid : UInt<1>, flip arready : UInt<1>, flip rdata : UInt<32>, flip rresp : UInt<2>, flip rvalid : UInt<1>, rready : UInt<1>}
    output host_mem_0 : { awid : UInt<16>, awaddr : UInt<64>, awlen : UInt<8>, awsize : UInt<3>, awburst : UInt<2>, awlock : UInt<1>, awcache : UInt<4>, awprot : UInt<3>, awqos : UInt<4>, awvalid : UInt<1>, flip awready : UInt<1>, wdata : UInt<64>, wstrb : UInt<8>, wlast : UInt<1>, wvalid : UInt<1>, flip wready : UInt<1>, flip bid : UInt<16>, flip bresp : UInt<2>, flip bvalid : UInt<1>, bready : UInt<1>, arid : UInt<16>, araddr : UInt<64>, arlen : UInt<8>, arsize : UInt<3>, arburst : UInt<2>, arlock : UInt<1>, arcache : UInt<4>, arprot : UInt<3>, arqos : UInt<4>, arvalid : UInt<1>, flip arready : UInt<1>, flip rid : UInt<16>, flip rdata : UInt<64>, flip rresp : UInt<2>, flip rlast : UInt<1>, flip rvalid : UInt<1>, rready : UInt<1>}

    wire childClock : Clock
    wire childReset : Reset
    node _childClock_T = asClock(UInt<1>("h0"))
    childClock <= _childClock_T
    childReset is invalid
    inst top of FPGATop
    top.clock <= childClock
    top.reset <= childReset
    node _ap_rst_T = asUInt(ap_rst_n)
    node ap_rst = eq(_ap_rst_T, UInt<1>("h0"))
    inst firesimMMCM of firesim_clocking
    firesimMMCM.clk_in1 <= ap_clk
    node _firesimMMCM_io_reset_T = asAsyncReset(ap_rst)
    firesimMMCM.reset <= _firesimMMCM_io_reset_T
    node _hostSyncReset_T = eq(firesimMMCM.locked, UInt<1>("h0"))
    node _hostSyncReset_T_1 = or(ap_rst, _hostSyncReset_T)
    inst hostSyncReset_xpm_sync of xpm_cdc_sync_rst
    hostSyncReset_xpm_sync.src_rst <= _hostSyncReset_T_1
    hostSyncReset_xpm_sync.dest_clk <= firesimMMCM.clk_out1
    top.reset <= hostSyncReset_xpm_sync.dest_rst
    top.clock <= firesimMMCM.clk_out1
    top.mem_0.ar.ready <= UInt<1>("h0")
    top.mem_0.aw.ready <= UInt<1>("h0")
    top.mem_0.w.ready <= UInt<1>("h0")
    top.mem_0.r.valid <= UInt<1>("h0")
    top.mem_0.b.valid <= UInt<1>("h0")
    inst ctrl_cdc of ctrl_cdc
    ctrl_cdc.s_axi.rready <= s_axi_lite.rready
    s_axi_lite.rvalid <= ctrl_cdc.s_axi.rvalid
    s_axi_lite.rresp <= ctrl_cdc.s_axi.rresp
    s_axi_lite.rdata <= ctrl_cdc.s_axi.rdata
    s_axi_lite.arready <= ctrl_cdc.s_axi.arready
    ctrl_cdc.s_axi.arvalid <= s_axi_lite.arvalid
    ctrl_cdc.s_axi.arprot <= s_axi_lite.arprot
    ctrl_cdc.s_axi.araddr <= s_axi_lite.araddr
    ctrl_cdc.s_axi.bready <= s_axi_lite.bready
    s_axi_lite.bvalid <= ctrl_cdc.s_axi.bvalid
    s_axi_lite.bresp <= ctrl_cdc.s_axi.bresp
    s_axi_lite.wready <= ctrl_cdc.s_axi.wready
    ctrl_cdc.s_axi.wvalid <= s_axi_lite.wvalid
    ctrl_cdc.s_axi.wstrb <= s_axi_lite.wstrb
    ctrl_cdc.s_axi.wdata <= s_axi_lite.wdata
    s_axi_lite.awready <= ctrl_cdc.s_axi.awready
    ctrl_cdc.s_axi.awvalid <= s_axi_lite.awvalid
    ctrl_cdc.s_axi.awprot <= s_axi_lite.awprot
    ctrl_cdc.s_axi.awaddr <= s_axi_lite.awaddr
    ctrl_cdc.s_axi_aclk <= ap_clk
    node _ctrl_cdc_io_s_axi_aresetn_T = eq(ap_rst, UInt<1>("h0"))
    node _ctrl_cdc_io_s_axi_aresetn_T_1 = asAsyncReset(_ctrl_cdc_io_s_axi_aresetn_T)
    ctrl_cdc.s_axi_aresetn <= _ctrl_cdc_io_s_axi_aresetn_T_1
    ctrl_cdc.m_axi_aclk <= firesimMMCM.clk_out1
    node _ctrl_cdc_io_m_axi_aresetn_T = eq(hostSyncReset_xpm_sync.dest_rst, UInt<1>("h0"))
    node _ctrl_cdc_io_m_axi_aresetn_T_1 = asAsyncReset(_ctrl_cdc_io_m_axi_aresetn_T)
    ctrl_cdc.m_axi_aresetn <= _ctrl_cdc_io_m_axi_aresetn_T_1
    inst axi4ToNasti of AXI42NastiIdentityModule
    axi4ToNasti.io.axi4.aw.bits.id <= UInt<1>("h0")
    axi4ToNasti.io.axi4.aw.bits.addr <= ctrl_cdc.m_axi.awaddr
    axi4ToNasti.io.axi4.aw.bits.len <= UInt<1>("h0")
    axi4ToNasti.io.axi4.aw.bits.size <= UInt<2>("h2")
    axi4ToNasti.io.axi4.aw.bits.burst <= UInt<2>("h1")
    axi4ToNasti.io.axi4.aw.bits.lock <= UInt<1>("h0")
    axi4ToNasti.io.axi4.aw.bits.cache <= UInt<1>("h0")
    axi4ToNasti.io.axi4.aw.bits.prot <= ctrl_cdc.m_axi.awprot
    axi4ToNasti.io.axi4.aw.bits.qos <= UInt<1>("h0")
    axi4ToNasti.io.axi4.aw.valid <= ctrl_cdc.m_axi.awvalid
    ctrl_cdc.m_axi.awready <= axi4ToNasti.io.axi4.aw.ready
    axi4ToNasti.io.axi4.w.bits.data <= ctrl_cdc.m_axi.wdata
    axi4ToNasti.io.axi4.w.bits.strb <= ctrl_cdc.m_axi.wstrb
    axi4ToNasti.io.axi4.w.bits.last <= UInt<1>("h1")
    axi4ToNasti.io.axi4.w.valid <= ctrl_cdc.m_axi.wvalid
    ctrl_cdc.m_axi.wready <= axi4ToNasti.io.axi4.w.ready
    ctrl_cdc.m_axi.bresp <= axi4ToNasti.io.axi4.b.bits.resp
    ctrl_cdc.m_axi.bvalid <= axi4ToNasti.io.axi4.b.valid
    axi4ToNasti.io.axi4.b.ready <= ctrl_cdc.m_axi.bready
    axi4ToNasti.io.axi4.ar.bits.id <= UInt<1>("h0")
    axi4ToNasti.io.axi4.ar.bits.addr <= ctrl_cdc.m_axi.araddr
    axi4ToNasti.io.axi4.ar.bits.len <= UInt<1>("h0")
    axi4ToNasti.io.axi4.ar.bits.size <= UInt<2>("h2")
    axi4ToNasti.io.axi4.ar.bits.burst <= UInt<2>("h1")
    axi4ToNasti.io.axi4.ar.bits.lock <= UInt<1>("h0")
    axi4ToNasti.io.axi4.ar.bits.cache <= UInt<1>("h0")
    axi4ToNasti.io.axi4.ar.bits.prot <= ctrl_cdc.m_axi.arprot
    axi4ToNasti.io.axi4.ar.bits.qos <= UInt<1>("h0")
    axi4ToNasti.io.axi4.ar.valid <= ctrl_cdc.m_axi.arvalid
    ctrl_cdc.m_axi.arready <= axi4ToNasti.io.axi4.ar.ready
    ctrl_cdc.m_axi.rdata <= axi4ToNasti.io.axi4.r.bits.data
    ctrl_cdc.m_axi.rresp <= axi4ToNasti.io.axi4.r.bits.resp
    ctrl_cdc.m_axi.rvalid <= axi4ToNasti.io.axi4.r.valid
    axi4ToNasti.io.axi4.r.ready <= ctrl_cdc.m_axi.rready
    node _T = eq(axi4ToNasti.io.axi4.r.valid, UInt<1>("h0"))
    node _T_1 = or(_T, axi4ToNasti.io.axi4.r.bits.last)
    node _T_2 = eq(hostSyncReset_xpm_sync.dest_rst, UInt<1>("h0"))
    when _T_2 :
      node _T_3 = eq(_T_1, UInt<1>("h0"))
      when _T_3 :
        printf(firesimMMCM.clk_out1, UInt<1>("h1"), "Assertion failed\n    at AXI4Crossing.scala:111 assert(!axi4.r.valid || axi4.r.bits.last)\n") : printf
      assert(firesimMMCM.clk_out1, _T_1, UInt<1>("h1"), "") : assert
    top.ctrl <= axi4ToNasti.io.nasti
    inst host_mem_cdc of host_mem_cdc
    host_mem_cdc.s_axi.awid <= top.mem_0.aw.bits.id
    host_mem_cdc.s_axi.awaddr <= top.mem_0.aw.bits.addr
    host_mem_cdc.s_axi.awlen <= top.mem_0.aw.bits.len
    host_mem_cdc.s_axi.awsize <= top.mem_0.aw.bits.size
    host_mem_cdc.s_axi.awburst <= top.mem_0.aw.bits.burst
    host_mem_cdc.s_axi.awlock <= top.mem_0.aw.bits.lock
    host_mem_cdc.s_axi.awcache <= top.mem_0.aw.bits.cache
    host_mem_cdc.s_axi.awprot <= top.mem_0.aw.bits.prot
    host_mem_cdc.s_axi.awqos <= top.mem_0.aw.bits.qos
    host_mem_cdc.s_axi.awvalid <= top.mem_0.aw.valid
    top.mem_0.aw.ready <= host_mem_cdc.s_axi.awready
    host_mem_cdc.s_axi.wdata <= top.mem_0.w.bits.data
    host_mem_cdc.s_axi.wstrb <= top.mem_0.w.bits.strb
    host_mem_cdc.s_axi.wlast <= top.mem_0.w.bits.last
    host_mem_cdc.s_axi.wvalid <= top.mem_0.w.valid
    top.mem_0.w.ready <= host_mem_cdc.s_axi.wready
    top.mem_0.b.bits.id <= host_mem_cdc.s_axi.bid
    top.mem_0.b.bits.resp <= host_mem_cdc.s_axi.bresp
    top.mem_0.b.valid <= host_mem_cdc.s_axi.bvalid
    host_mem_cdc.s_axi.bready <= top.mem_0.b.ready
    host_mem_cdc.s_axi.arid <= top.mem_0.ar.bits.id
    host_mem_cdc.s_axi.araddr <= top.mem_0.ar.bits.addr
    host_mem_cdc.s_axi.arlen <= top.mem_0.ar.bits.len
    host_mem_cdc.s_axi.arsize <= top.mem_0.ar.bits.size
    host_mem_cdc.s_axi.arburst <= top.mem_0.ar.bits.burst
    host_mem_cdc.s_axi.arlock <= top.mem_0.ar.bits.lock
    host_mem_cdc.s_axi.arcache <= top.mem_0.ar.bits.cache
    host_mem_cdc.s_axi.arprot <= top.mem_0.ar.bits.prot
    host_mem_cdc.s_axi.arqos <= top.mem_0.ar.bits.qos
    host_mem_cdc.s_axi.arvalid <= top.mem_0.ar.valid
    top.mem_0.ar.ready <= host_mem_cdc.s_axi.arready
    top.mem_0.r.bits.id <= host_mem_cdc.s_axi.rid
    top.mem_0.r.bits.data <= host_mem_cdc.s_axi.rdata
    top.mem_0.r.bits.resp <= host_mem_cdc.s_axi.rresp
    top.mem_0.r.bits.last <= host_mem_cdc.s_axi.rlast
    top.mem_0.r.valid <= host_mem_cdc.s_axi.rvalid
    host_mem_cdc.s_axi.rready <= top.mem_0.r.ready
    host_mem_cdc.s_axi_aclk <= firesimMMCM.clk_out1
    node _host_mem_cdc_io_s_axi_aresetn_T = eq(hostSyncReset_xpm_sync.dest_rst, UInt<1>("h0"))
    node _host_mem_cdc_io_s_axi_aresetn_T_1 = asAsyncReset(_host_mem_cdc_io_s_axi_aresetn_T)
    host_mem_cdc.s_axi_aresetn <= _host_mem_cdc_io_s_axi_aresetn_T_1
    node _host_mem_cdc_io_s_axi_araddr_T = add(UInt<64>("h4000000000"), top.mem_0.ar.bits.addr)
    node _host_mem_cdc_io_s_axi_araddr_T_1 = tail(_host_mem_cdc_io_s_axi_araddr_T, 1)
    host_mem_cdc.s_axi.araddr <= _host_mem_cdc_io_s_axi_araddr_T_1
    node _host_mem_cdc_io_s_axi_awaddr_T = add(UInt<64>("h4000000000"), top.mem_0.aw.bits.addr)
    node _host_mem_cdc_io_s_axi_awaddr_T_1 = tail(_host_mem_cdc_io_s_axi_awaddr_T, 1)
    host_mem_cdc.s_axi.awaddr <= _host_mem_cdc_io_s_axi_awaddr_T_1
    host_mem_cdc.s_axi.arcache <= UInt<4>("h2")
    host_mem_cdc.s_axi.awcache <= UInt<4>("h2")
    host_mem_0.rready <= host_mem_cdc.m_axi.rready
    host_mem_cdc.m_axi.rvalid <= host_mem_0.rvalid
    host_mem_cdc.m_axi.rlast <= host_mem_0.rlast
    host_mem_cdc.m_axi.rresp <= host_mem_0.rresp
    host_mem_cdc.m_axi.rdata <= host_mem_0.rdata
    host_mem_cdc.m_axi.rid <= host_mem_0.rid
    host_mem_cdc.m_axi.arready <= host_mem_0.arready
    host_mem_0.arvalid <= host_mem_cdc.m_axi.arvalid
    host_mem_0.arqos <= host_mem_cdc.m_axi.arqos
    host_mem_0.arprot <= host_mem_cdc.m_axi.arprot
    host_mem_0.arcache <= host_mem_cdc.m_axi.arcache
    host_mem_0.arlock <= host_mem_cdc.m_axi.arlock
    host_mem_0.arburst <= host_mem_cdc.m_axi.arburst
    host_mem_0.arsize <= host_mem_cdc.m_axi.arsize
    host_mem_0.arlen <= host_mem_cdc.m_axi.arlen
    host_mem_0.araddr <= host_mem_cdc.m_axi.araddr
    host_mem_0.arid <= host_mem_cdc.m_axi.arid
    host_mem_0.bready <= host_mem_cdc.m_axi.bready
    host_mem_cdc.m_axi.bvalid <= host_mem_0.bvalid
    host_mem_cdc.m_axi.bresp <= host_mem_0.bresp
    host_mem_cdc.m_axi.bid <= host_mem_0.bid
    host_mem_cdc.m_axi.wready <= host_mem_0.wready
    host_mem_0.wvalid <= host_mem_cdc.m_axi.wvalid
    host_mem_0.wlast <= host_mem_cdc.m_axi.wlast
    host_mem_0.wstrb <= host_mem_cdc.m_axi.wstrb
    host_mem_0.wdata <= host_mem_cdc.m_axi.wdata
    host_mem_cdc.m_axi.awready <= host_mem_0.awready
    host_mem_0.awvalid <= host_mem_cdc.m_axi.awvalid
    host_mem_0.awqos <= host_mem_cdc.m_axi.awqos
    host_mem_0.awprot <= host_mem_cdc.m_axi.awprot
    host_mem_0.awcache <= host_mem_cdc.m_axi.awcache
    host_mem_0.awlock <= host_mem_cdc.m_axi.awlock
    host_mem_0.awburst <= host_mem_cdc.m_axi.awburst
    host_mem_0.awsize <= host_mem_cdc.m_axi.awsize
    host_mem_0.awlen <= host_mem_cdc.m_axi.awlen
    host_mem_0.awaddr <= host_mem_cdc.m_axi.awaddr
    host_mem_0.awid <= host_mem_cdc.m_axi.awid
    host_mem_cdc.m_axi_aclk <= ap_clk
    host_mem_cdc.m_axi_aresetn <= ap_rst_n
    top.fpga_managed_axi4.ar.ready <= UInt<1>("h0")
    top.fpga_managed_axi4.aw.ready <= UInt<1>("h0")
    top.fpga_managed_axi4.w.ready <= UInt<1>("h0")
    top.fpga_managed_axi4.r.bits.last is invalid
    top.fpga_managed_axi4.r.bits.resp is invalid
    top.fpga_managed_axi4.r.bits.data is invalid
    top.fpga_managed_axi4.r.bits.id is invalid
    top.fpga_managed_axi4.r.valid is invalid
    top.fpga_managed_axi4.r.ready is invalid
    top.fpga_managed_axi4.b.bits.resp is invalid
    top.fpga_managed_axi4.b.bits.id is invalid
    top.fpga_managed_axi4.b.valid is invalid
    top.fpga_managed_axi4.b.ready is invalid
    top.fpga_managed_axi4.r.valid <= UInt<1>("h0")
    top.fpga_managed_axi4.b.valid <= UInt<1>("h0")

