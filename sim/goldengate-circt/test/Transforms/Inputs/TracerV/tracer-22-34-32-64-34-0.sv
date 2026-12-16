// See LICENSE for license details.
// Generated from current TracerVBridge.scala; see provenance.json.
`ifndef STOP_COND_
  `ifdef STOP_COND
    `define STOP_COND_ (`STOP_COND)
  `else
    `define STOP_COND_ 1
  `endif
`endif
`ifndef ASSERT_VERBOSE_COND_
  `ifdef ASSERT_VERBOSE_COND
    `define ASSERT_VERBOSE_COND_ (`ASSERT_VERBOSE_COND)
  `else
    `define ASSERT_VERBOSE_COND_ 1
  `endif
`endif
module MCRFile(
  input         clock,
                reset,
  output        io_nasti_aw_ready,
  input         io_nasti_aw_valid,
  input  [24:0] io_nasti_aw_bits_addr,
  input  [7:0]  io_nasti_aw_bits_len,
  input  [11:0] io_nasti_aw_bits_id,
  output        io_nasti_w_ready,
  input         io_nasti_w_valid,
  input  [31:0] io_nasti_w_bits_data,
  input         io_nasti_b_ready,
  output        io_nasti_b_valid,
  output [11:0] io_nasti_b_bits_id,
  output        io_nasti_ar_ready,
  input         io_nasti_ar_valid,
  input  [24:0] io_nasti_ar_bits_addr,
  input  [7:0]  io_nasti_ar_bits_len,
  input  [11:0] io_nasti_ar_bits_id,
  input         io_nasti_r_ready,
  output        io_nasti_r_valid,
  output [31:0] io_nasti_r_bits_data,
  output [11:0] io_nasti_r_bits_id,
  input  [31:0] io_mcr_read_0_bits,
                io_mcr_read_1_bits,
  output        io_mcr_read_2_ready,
                io_mcr_read_3_ready,
                io_mcr_read_4_ready,
                io_mcr_read_5_ready,
                io_mcr_read_6_ready,
                io_mcr_read_7_ready,
                io_mcr_read_8_ready,
                io_mcr_read_9_ready,
                io_mcr_read_10_ready,
                io_mcr_read_11_ready,
                io_mcr_read_12_ready,
                io_mcr_read_13_ready,
                io_mcr_read_14_ready,
                io_mcr_write_0_valid,
  output [31:0] io_mcr_write_0_bits,
  output        io_mcr_write_1_valid,
  output [31:0] io_mcr_write_1_bits,
  output        io_mcr_write_2_valid,
  output [31:0] io_mcr_write_2_bits,
  output        io_mcr_write_3_valid,
  output [31:0] io_mcr_write_3_bits,
  output        io_mcr_write_4_valid,
  output [31:0] io_mcr_write_4_bits,
  output        io_mcr_write_5_valid,
  output [31:0] io_mcr_write_5_bits,
  output        io_mcr_write_6_valid,
  output [31:0] io_mcr_write_6_bits,
  output        io_mcr_write_7_valid,
  output [31:0] io_mcr_write_7_bits,
  output        io_mcr_write_8_valid,
  output [31:0] io_mcr_write_8_bits,
  output        io_mcr_write_9_valid,
  output [31:0] io_mcr_write_9_bits,
  output        io_mcr_write_10_valid,
  output [31:0] io_mcr_write_10_bits,
  output        io_mcr_write_11_valid,
  output [31:0] io_mcr_write_11_bits,
  output        io_mcr_write_12_valid,
  output [31:0] io_mcr_write_12_bits,
  output        io_mcr_write_13_valid,
  output [31:0] io_mcr_write_13_bits,
  output        io_mcr_write_14_valid,
  output [31:0] io_mcr_write_14_bits
);
  reg               arFired;
  reg               awFired;
  reg               wFired;
  reg               wCommited;
  reg  [11:0]       bId;
  reg  [11:0]       rId;
  reg  [31:0]       wData;
  reg  [3:0]        wIndex;
  reg  [3:0]        rIndex;
  wire              _GEN = ~awFired & io_nasti_aw_valid;
  wire              _GEN_0 = ~arFired & io_nasti_ar_valid;
  `ifndef SYNTHESIS
    always @(posedge clock) begin
      if (_GEN & ~reset & (|io_nasti_aw_bits_len)) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed\n    at Lib.scala:335 assert(io.nasti.aw.bits.len === 0.U)\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (_GEN_0 & ~reset & (|io_nasti_ar_bits_len)) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: MCRFile only support single beat reads\n    at Lib.scala:348 assert(io.nasti.ar.bits.len === 0.U, \"MCRFile only support single beat reads\")\n");
        if (`STOP_COND_)
          $fatal;
      end
    end
  `endif
  wire              _io_nasti_b_valid_T = awFired & wFired;
  wire              _io_mcr_write_valid_T_2 = _io_nasti_b_valid_T & ~wCommited;
  wire              io_mcr_write_0_valid_0 = wIndex == 4'h0 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_1_valid_0 = wIndex == 4'h1 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_2_valid_0 = wIndex == 4'h2 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_3_valid_0 = wIndex == 4'h3 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_4_valid_0 = wIndex == 4'h4 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_5_valid_0 = wIndex == 4'h5 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_6_valid_0 = wIndex == 4'h6 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_7_valid_0 = wIndex == 4'h7 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_8_valid_0 = wIndex == 4'h8 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_9_valid_0 = wIndex == 4'h9 & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_10_valid_0 = wIndex == 4'hA & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_11_valid_0 = wIndex == 4'hB & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_12_valid_0 = wIndex == 4'hC & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_13_valid_0 = wIndex == 4'hD & _io_mcr_write_valid_T_2;
  wire              io_mcr_write_14_valid_0 = wIndex == 4'hE & _io_mcr_write_valid_T_2;
  wire [15:0][31:0] _GEN_1 =
    {{io_mcr_read_0_bits},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {32'h0},
     {io_mcr_read_1_bits},
     {io_mcr_read_0_bits}};
  wire              io_nasti_b_valid_0 = _io_nasti_b_valid_T & wCommited;
  always @(posedge clock) begin
    automatic logic _GEN_2;
    _GEN_2 = ~wFired & io_nasti_w_valid;
    if (reset) begin
      arFired <= 1'h0;
      awFired <= 1'h0;
      wFired <= 1'h0;
      wCommited <= 1'h0;
    end
    else begin
      automatic logic        _GEN_3 = io_nasti_b_ready & io_nasti_b_valid_0;
      automatic logic [15:0] _GEN_4 =
        {{io_mcr_write_0_valid_0},
         {io_mcr_write_14_valid_0},
         {io_mcr_write_13_valid_0},
         {io_mcr_write_12_valid_0},
         {io_mcr_write_11_valid_0},
         {io_mcr_write_10_valid_0},
         {io_mcr_write_9_valid_0},
         {io_mcr_write_8_valid_0},
         {io_mcr_write_7_valid_0},
         {io_mcr_write_6_valid_0},
         {io_mcr_write_5_valid_0},
         {io_mcr_write_4_valid_0},
         {io_mcr_write_3_valid_0},
         {io_mcr_write_2_valid_0},
         {io_mcr_write_1_valid_0},
         {io_mcr_write_0_valid_0}};
      arFired <= ~(io_nasti_r_ready & arFired) & (_GEN_0 | arFired);
      awFired <= ~_GEN_3 & (_GEN | awFired);
      wFired <= ~_GEN_3 & (_GEN_2 | wFired);
      wCommited <= _GEN_4[wIndex] | ~_GEN_3 & wCommited;
    end
    if (_GEN) begin
      bId <= io_nasti_aw_bits_id;
      wIndex <= io_nasti_aw_bits_addr[5:2];
    end
    if (_GEN_0) begin
      rId <= io_nasti_ar_bits_id;
      rIndex <= io_nasti_ar_bits_addr[5:2];
    end
    if (_GEN_2)
      wData <= io_nasti_w_bits_data;
  end
  assign io_nasti_aw_ready = ~awFired;
  assign io_nasti_w_ready = ~wFired;
  assign io_nasti_b_valid = io_nasti_b_valid_0;
  assign io_nasti_b_bits_id = bId;
  assign io_nasti_ar_ready = ~arFired;
  assign io_nasti_r_valid = arFired;
  assign io_nasti_r_bits_data = _GEN_1[rIndex];
  assign io_nasti_r_bits_id = rId;
  assign io_mcr_read_2_ready = rIndex == 4'h2 & arFired & io_nasti_r_ready;
  assign io_mcr_read_3_ready = rIndex == 4'h3 & arFired & io_nasti_r_ready;
  assign io_mcr_read_4_ready = rIndex == 4'h4 & arFired & io_nasti_r_ready;
  assign io_mcr_read_5_ready = rIndex == 4'h5 & arFired & io_nasti_r_ready;
  assign io_mcr_read_6_ready = rIndex == 4'h6 & arFired & io_nasti_r_ready;
  assign io_mcr_read_7_ready = rIndex == 4'h7 & arFired & io_nasti_r_ready;
  assign io_mcr_read_8_ready = rIndex == 4'h8 & arFired & io_nasti_r_ready;
  assign io_mcr_read_9_ready = rIndex == 4'h9 & arFired & io_nasti_r_ready;
  assign io_mcr_read_10_ready = rIndex == 4'hA & arFired & io_nasti_r_ready;
  assign io_mcr_read_11_ready = rIndex == 4'hB & arFired & io_nasti_r_ready;
  assign io_mcr_read_12_ready = rIndex == 4'hC & arFired & io_nasti_r_ready;
  assign io_mcr_read_13_ready = rIndex == 4'hD & arFired & io_nasti_r_ready;
  assign io_mcr_read_14_ready = rIndex == 4'hE & arFired & io_nasti_r_ready;
  assign io_mcr_write_0_valid = io_mcr_write_0_valid_0;
  assign io_mcr_write_0_bits = wData;
  assign io_mcr_write_1_valid = io_mcr_write_1_valid_0;
  assign io_mcr_write_1_bits = wData;
  assign io_mcr_write_2_valid = io_mcr_write_2_valid_0;
  assign io_mcr_write_2_bits = wData;
  assign io_mcr_write_3_valid = io_mcr_write_3_valid_0;
  assign io_mcr_write_3_bits = wData;
  assign io_mcr_write_4_valid = io_mcr_write_4_valid_0;
  assign io_mcr_write_4_bits = wData;
  assign io_mcr_write_5_valid = io_mcr_write_5_valid_0;
  assign io_mcr_write_5_bits = wData;
  assign io_mcr_write_6_valid = io_mcr_write_6_valid_0;
  assign io_mcr_write_6_bits = wData;
  assign io_mcr_write_7_valid = io_mcr_write_7_valid_0;
  assign io_mcr_write_7_bits = wData;
  assign io_mcr_write_8_valid = io_mcr_write_8_valid_0;
  assign io_mcr_write_8_bits = wData;
  assign io_mcr_write_9_valid = io_mcr_write_9_valid_0;
  assign io_mcr_write_9_bits = wData;
  assign io_mcr_write_10_valid = io_mcr_write_10_valid_0;
  assign io_mcr_write_10_bits = wData;
  assign io_mcr_write_11_valid = io_mcr_write_11_valid_0;
  assign io_mcr_write_11_bits = wData;
  assign io_mcr_write_12_valid = io_mcr_write_12_valid_0;
  assign io_mcr_write_12_bits = wData;
  assign io_mcr_write_13_valid = io_mcr_write_13_valid_0;
  assign io_mcr_write_13_bits = wData;
  assign io_mcr_write_14_valid = io_mcr_write_14_valid_0;
  assign io_mcr_write_14_bits = wData;
endmodule
module TracerVBridgeModule(
  input          clock,
                 reset,
                 streamToHostCPU_ready,
  output         streamToHostCPU_valid,
  output [511:0] streamToHostCPU_bits,
  output         io_ctrl_aw_ready,
  input          io_ctrl_aw_valid,
  input  [24:0]  io_ctrl_aw_bits_addr,
  input  [7:0]   io_ctrl_aw_bits_len,
  input  [2:0]   io_ctrl_aw_bits_size,
  input  [1:0]   io_ctrl_aw_bits_burst,
  input          io_ctrl_aw_bits_lock,
  input  [3:0]   io_ctrl_aw_bits_cache,
  input  [2:0]   io_ctrl_aw_bits_prot,
  input  [3:0]   io_ctrl_aw_bits_qos,
                 io_ctrl_aw_bits_region,
  input  [11:0]  io_ctrl_aw_bits_id,
  input          io_ctrl_aw_bits_user,
  output         io_ctrl_w_ready,
  input          io_ctrl_w_valid,
  input  [31:0]  io_ctrl_w_bits_data,
  input          io_ctrl_w_bits_last,
  input  [11:0]  io_ctrl_w_bits_id,
  input  [3:0]   io_ctrl_w_bits_strb,
  input          io_ctrl_w_bits_user,
                 io_ctrl_b_ready,
  output         io_ctrl_b_valid,
  output [1:0]   io_ctrl_b_bits_resp,
  output [11:0]  io_ctrl_b_bits_id,
  output         io_ctrl_b_bits_user,
                 io_ctrl_ar_ready,
  input          io_ctrl_ar_valid,
  input  [24:0]  io_ctrl_ar_bits_addr,
  input  [7:0]   io_ctrl_ar_bits_len,
  input  [2:0]   io_ctrl_ar_bits_size,
  input  [1:0]   io_ctrl_ar_bits_burst,
  input          io_ctrl_ar_bits_lock,
  input  [3:0]   io_ctrl_ar_bits_cache,
  input  [2:0]   io_ctrl_ar_bits_prot,
  input  [3:0]   io_ctrl_ar_bits_qos,
                 io_ctrl_ar_bits_region,
  input  [11:0]  io_ctrl_ar_bits_id,
  input          io_ctrl_ar_bits_user,
                 io_ctrl_r_ready,
  output         io_ctrl_r_valid,
  output [1:0]   io_ctrl_r_bits_resp,
  output [31:0]  io_ctrl_r_bits_data,
  output         io_ctrl_r_bits_last,
  output [11:0]  io_ctrl_r_bits_id,
  output         io_ctrl_r_bits_user,
  input          hPort_hBits_tiletrace_clock,
                 hPort_hBits_tiletrace_reset,
                 hPort_hBits_tiletrace_trace_retiredinsns_0_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_0_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_0_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_0_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_0_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_0_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_0_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_0_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_1_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_1_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_1_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_1_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_1_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_1_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_1_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_1_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_2_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_2_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_2_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_2_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_2_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_2_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_2_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_2_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_3_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_3_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_3_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_3_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_3_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_3_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_3_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_3_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_4_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_4_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_4_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_4_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_4_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_4_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_4_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_4_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_5_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_5_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_5_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_5_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_5_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_5_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_5_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_5_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_6_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_6_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_6_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_6_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_6_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_6_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_6_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_6_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_7_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_7_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_7_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_7_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_7_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_7_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_7_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_7_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_8_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_8_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_8_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_8_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_8_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_8_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_8_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_8_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_9_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_9_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_9_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_9_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_9_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_9_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_9_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_9_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_10_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_10_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_10_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_10_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_10_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_10_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_10_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_10_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_11_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_11_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_11_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_11_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_11_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_11_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_11_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_11_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_12_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_12_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_12_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_12_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_12_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_12_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_12_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_12_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_13_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_13_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_13_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_13_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_13_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_13_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_13_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_13_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_14_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_14_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_14_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_14_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_14_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_14_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_14_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_14_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_15_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_15_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_15_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_15_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_15_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_15_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_15_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_15_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_16_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_16_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_16_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_16_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_16_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_16_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_16_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_16_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_17_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_17_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_17_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_17_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_17_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_17_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_17_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_17_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_18_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_18_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_18_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_18_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_18_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_18_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_18_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_18_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_19_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_19_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_19_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_19_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_19_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_19_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_19_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_19_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_20_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_20_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_20_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_20_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_20_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_20_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_20_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_20_tval,
  input          hPort_hBits_tiletrace_trace_retiredinsns_21_valid,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_21_iaddr,
  input  [31:0]  hPort_hBits_tiletrace_trace_retiredinsns_21_insn,
  input  [2:0]   hPort_hBits_tiletrace_trace_retiredinsns_21_priv,
  input          hPort_hBits_tiletrace_trace_retiredinsns_21_exception,
                 hPort_hBits_tiletrace_trace_retiredinsns_21_interrupt,
  input  [63:0]  hPort_hBits_tiletrace_trace_retiredinsns_21_cause,
  input  [33:0]  hPort_hBits_tiletrace_trace_retiredinsns_21_tval,
  input  [63:0]  hPort_hBits_tiletrace_trace_time,
  output         hPort_hBits_triggerCredit,
                 hPort_hBits_triggerDebit,
                 hPort_toHost_hReady,
  input          hPort_toHost_hValid,
                 hPort_fromHost_hReady,
  output         hPort_fromHost_hValid
);
  wire        _crFile_io_mcr_read_2_ready;
  wire        _crFile_io_mcr_read_3_ready;
  wire        _crFile_io_mcr_read_4_ready;
  wire        _crFile_io_mcr_read_5_ready;
  wire        _crFile_io_mcr_read_6_ready;
  wire        _crFile_io_mcr_read_7_ready;
  wire        _crFile_io_mcr_read_8_ready;
  wire        _crFile_io_mcr_read_9_ready;
  wire        _crFile_io_mcr_read_10_ready;
  wire        _crFile_io_mcr_read_11_ready;
  wire        _crFile_io_mcr_read_12_ready;
  wire        _crFile_io_mcr_read_13_ready;
  wire        _crFile_io_mcr_read_14_ready;
  wire        _crFile_io_mcr_write_0_valid;
  wire [31:0] _crFile_io_mcr_write_0_bits;
  wire        _crFile_io_mcr_write_1_valid;
  wire [31:0] _crFile_io_mcr_write_1_bits;
  wire        _crFile_io_mcr_write_2_valid;
  wire [31:0] _crFile_io_mcr_write_2_bits;
  wire        _crFile_io_mcr_write_3_valid;
  wire [31:0] _crFile_io_mcr_write_3_bits;
  wire        _crFile_io_mcr_write_4_valid;
  wire [31:0] _crFile_io_mcr_write_4_bits;
  wire        _crFile_io_mcr_write_5_valid;
  wire [31:0] _crFile_io_mcr_write_5_bits;
  wire        _crFile_io_mcr_write_6_valid;
  wire [31:0] _crFile_io_mcr_write_6_bits;
  wire        _crFile_io_mcr_write_7_valid;
  wire [31:0] _crFile_io_mcr_write_7_bits;
  wire        _crFile_io_mcr_write_8_valid;
  wire [31:0] _crFile_io_mcr_write_8_bits;
  wire        _crFile_io_mcr_write_9_valid;
  wire [31:0] _crFile_io_mcr_write_9_bits;
  wire        _crFile_io_mcr_write_10_valid;
  wire [31:0] _crFile_io_mcr_write_10_bits;
  wire        _crFile_io_mcr_write_11_valid;
  wire [31:0] _crFile_io_mcr_write_11_bits;
  wire        _crFile_io_mcr_write_12_valid;
  wire [31:0] _crFile_io_mcr_write_12_bits;
  wire        _crFile_io_mcr_write_13_valid;
  wire [31:0] _crFile_io_mcr_write_13_bits;
  wire        _crFile_io_mcr_write_14_valid;
  wire [31:0] _crFile_io_mcr_write_14_bits;
  wire        traces_0_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_0_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_1_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_1_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_2_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_2_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_3_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_3_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_4_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_4_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_5_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_5_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_6_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_6_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_7_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_7_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_8_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_8_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_9_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_9_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_10_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_10_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_11_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_11_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_12_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_12_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_13_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_13_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_14_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_14_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_15_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_15_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_16_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_16_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_17_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_17_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_18_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_18_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_19_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_19_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_20_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_20_valid & ~hPort_hBits_tiletrace_reset;
  wire        traces_21_valid =
    hPort_hBits_tiletrace_trace_retiredinsns_21_valid & ~hPort_hBits_tiletrace_reset;
  reg         initDone;
  reg         traceEnable;
  reg  [1:0]  hostTriggerPCStartHigh;
  reg  [31:0] hostTriggerPCStartLow;
  reg  [33:0] triggerPCStart;
  reg  [1:0]  hostTriggerPCEndHigh;
  reg  [31:0] hostTriggerPCEndLow;
  reg  [33:0] triggerPCEnd;
  reg  [31:0] hostTriggerCycleCountStartHigh;
  reg  [31:0] hostTriggerCycleCountStartLow;
  reg  [63:0] triggerCycleCountStart;
  reg  [31:0] hostTriggerCycleCountEndHigh;
  reg  [31:0] hostTriggerCycleCountEndLow;
  reg  [63:0] triggerCycleCountEnd;
  reg  [63:0] trace_cycle_counter;
  reg  [31:0] hostTriggerStartInst;
  reg  [31:0] hostTriggerStartInstMask;
  reg  [31:0] hostTriggerEndInst;
  reg  [31:0] hostTriggerEndInstMask;
  reg  [31:0] triggerSelector;
  reg         triggerCycleCountVal;
  reg         triggerPCValVec_0;
  reg         triggerPCValVec_1;
  reg         triggerPCValVec_2;
  reg         triggerPCValVec_3;
  reg         triggerPCValVec_4;
  reg         triggerPCValVec_5;
  reg         triggerPCValVec_6;
  reg         triggerPCValVec_7;
  reg         triggerPCValVec_8;
  reg         triggerPCValVec_9;
  reg         triggerPCValVec_10;
  reg         triggerPCValVec_11;
  reg         triggerPCValVec_12;
  reg         triggerPCValVec_13;
  reg         triggerPCValVec_14;
  reg         triggerPCValVec_15;
  reg         triggerPCValVec_16;
  reg         triggerPCValVec_17;
  reg         triggerPCValVec_18;
  reg         triggerPCValVec_19;
  reg         triggerPCValVec_20;
  reg         triggerPCValVec_21;
  reg         triggerInstValVec_0;
  reg         triggerInstValVec_1;
  reg         triggerInstValVec_2;
  reg         triggerInstValVec_3;
  reg         triggerInstValVec_4;
  reg         triggerInstValVec_5;
  reg         triggerInstValVec_6;
  reg         triggerInstValVec_7;
  reg         triggerInstValVec_8;
  reg         triggerInstValVec_9;
  reg         triggerInstValVec_10;
  reg         triggerInstValVec_11;
  reg         triggerInstValVec_12;
  reg         triggerInstValVec_13;
  reg         triggerInstValVec_14;
  reg         triggerInstValVec_15;
  reg         triggerInstValVec_16;
  reg         triggerInstValVec_17;
  reg         triggerInstValVec_18;
  reg         triggerInstValVec_19;
  reg         triggerInstValVec_20;
  reg         triggerInstValVec_21;
  wire        trigger =
    triggerSelector == 32'h3
      ? triggerInstValVec_0 | triggerInstValVec_1 | triggerInstValVec_2
        | triggerInstValVec_3 | triggerInstValVec_4 | triggerInstValVec_5
        | triggerInstValVec_6 | triggerInstValVec_7 | triggerInstValVec_8
        | triggerInstValVec_9 | triggerInstValVec_10 | triggerInstValVec_11
        | triggerInstValVec_12 | triggerInstValVec_13 | triggerInstValVec_14
        | triggerInstValVec_15 | triggerInstValVec_16 | triggerInstValVec_17
        | triggerInstValVec_18 | triggerInstValVec_19 | triggerInstValVec_20
        | triggerInstValVec_21
      : triggerSelector == 32'h2
          ? triggerPCValVec_0 | triggerPCValVec_1 | triggerPCValVec_2 | triggerPCValVec_3
            | triggerPCValVec_4 | triggerPCValVec_5 | triggerPCValVec_6
            | triggerPCValVec_7 | triggerPCValVec_8 | triggerPCValVec_9
            | triggerPCValVec_10 | triggerPCValVec_11 | triggerPCValVec_12
            | triggerPCValVec_13 | triggerPCValVec_14 | triggerPCValVec_15
            | triggerPCValVec_16 | triggerPCValVec_17 | triggerPCValVec_18
            | triggerPCValVec_19 | triggerPCValVec_20 | triggerPCValVec_21
          : triggerSelector == 32'h1 ? triggerCycleCountVal : triggerSelector == 32'h0;
  reg  [2:0]  counter;
  wire        _anyValidRemainMux_T_2 = counter == 3'h1;
  wire        _anyValidRemainMux_T_4 = counter == 3'h2;
  wire        _maybeFire_T_3 = counter == 3'h3;
  wire        anyValid_1 =
    traces_7_valid | traces_8_valid | traces_9_valid | traces_10_valid | traces_11_valid
    | traces_12_valid | traces_13_valid;
  wire        anyValid_2 =
    traces_14_valid | traces_15_valid | traces_16_valid | traces_17_valid
    | traces_18_valid | traces_19_valid | traces_20_valid;
  wire        anyValidRemainMux =
    _maybeFire_T_3
      ? traces_21_valid
      : _anyValidRemainMux_T_4
          ? anyValid_2 | traces_21_valid
          : _anyValidRemainMux_T_2
              ? anyValid_1 | anyValid_2 | traces_21_valid
              : counter == 3'h0
                & (traces_0_valid | traces_1_valid | traces_2_valid | traces_3_valid
                   | traces_4_valid | traces_5_valid | traces_6_valid | anyValid_1
                   | anyValid_2 | traces_21_valid);
  wire        maybeFire = ~traceEnable | ~anyValidRemainMux | _maybeFire_T_3;
  wire        _hPort_fromHost_hValid_T = maybeFire & hPort_toHost_hValid;
  wire        hPort_toHost_hReady_0 =
    maybeFire & hPort_fromHost_hReady & streamToHostCPU_ready & initDone;
  reg         triggerReg;
  `ifndef SYNTHESIS
    always @(posedge clock) begin
      if (~reset & _crFile_io_mcr_read_2_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_3_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_4_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_5_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_6_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_7_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_8_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_9_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_10_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_11_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_12_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_13_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_14_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ${reg.name} is write only\n    at Lib.scala:293 assert(read(index).ready === false.B, \"Register ${reg.name} is write only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
    end
  `endif
  always @(posedge clock) begin
    if (reset) begin
      initDone <= 1'h0;
      traceEnable <= 1'h1;
      hostTriggerPCStartHigh <= 2'h0;
      hostTriggerPCStartLow <= 32'h0;
      triggerPCStart <= 34'h0;
      hostTriggerPCEndHigh <= 2'h0;
      hostTriggerPCEndLow <= 32'h0;
      triggerPCEnd <= 34'h0;
      hostTriggerCycleCountStartHigh <= 32'h0;
      hostTriggerCycleCountStartLow <= 32'h0;
      triggerCycleCountStart <= 64'h0;
      hostTriggerCycleCountEndHigh <= 32'h0;
      hostTriggerCycleCountEndLow <= 32'h0;
      triggerCycleCountEnd <= 64'h0;
      trace_cycle_counter <= 64'h0;
      hostTriggerStartInst <= 32'h0;
      hostTriggerStartInstMask <= 32'h0;
      hostTriggerEndInst <= 32'h0;
      hostTriggerEndInstMask <= 32'h0;
      triggerSelector <= 32'h0;
      triggerCycleCountVal <= 1'h0;
      triggerPCValVec_0 <= 1'h0;
      triggerPCValVec_1 <= 1'h0;
      triggerPCValVec_2 <= 1'h0;
      triggerPCValVec_3 <= 1'h0;
      triggerPCValVec_4 <= 1'h0;
      triggerPCValVec_5 <= 1'h0;
      triggerPCValVec_6 <= 1'h0;
      triggerPCValVec_7 <= 1'h0;
      triggerPCValVec_8 <= 1'h0;
      triggerPCValVec_9 <= 1'h0;
      triggerPCValVec_10 <= 1'h0;
      triggerPCValVec_11 <= 1'h0;
      triggerPCValVec_12 <= 1'h0;
      triggerPCValVec_13 <= 1'h0;
      triggerPCValVec_14 <= 1'h0;
      triggerPCValVec_15 <= 1'h0;
      triggerPCValVec_16 <= 1'h0;
      triggerPCValVec_17 <= 1'h0;
      triggerPCValVec_18 <= 1'h0;
      triggerPCValVec_19 <= 1'h0;
      triggerPCValVec_20 <= 1'h0;
      triggerPCValVec_21 <= 1'h0;
      triggerInstValVec_0 <= 1'h0;
      triggerInstValVec_1 <= 1'h0;
      triggerInstValVec_2 <= 1'h0;
      triggerInstValVec_3 <= 1'h0;
      triggerInstValVec_4 <= 1'h0;
      triggerInstValVec_5 <= 1'h0;
      triggerInstValVec_6 <= 1'h0;
      triggerInstValVec_7 <= 1'h0;
      triggerInstValVec_8 <= 1'h0;
      triggerInstValVec_9 <= 1'h0;
      triggerInstValVec_10 <= 1'h0;
      triggerInstValVec_11 <= 1'h0;
      triggerInstValVec_12 <= 1'h0;
      triggerInstValVec_13 <= 1'h0;
      triggerInstValVec_14 <= 1'h0;
      triggerInstValVec_15 <= 1'h0;
      triggerInstValVec_16 <= 1'h0;
      triggerInstValVec_17 <= 1'h0;
      triggerInstValVec_18 <= 1'h0;
      triggerInstValVec_19 <= 1'h0;
      triggerInstValVec_20 <= 1'h0;
      triggerInstValVec_21 <= 1'h0;
      counter <= 3'h0;
      triggerReg <= 1'h0;
    end
    else begin
      if (_crFile_io_mcr_write_0_valid)
        initDone <= _crFile_io_mcr_write_0_bits[0];
      if (_crFile_io_mcr_write_1_valid)
        traceEnable <= _crFile_io_mcr_write_1_bits[0];
      if (_crFile_io_mcr_write_2_valid)
        hostTriggerPCStartHigh <= _crFile_io_mcr_write_2_bits[1:0];
      if (_crFile_io_mcr_write_3_valid)
        hostTriggerPCStartLow <= _crFile_io_mcr_write_3_bits;
      triggerPCStart <= {hostTriggerPCStartHigh, hostTriggerPCStartLow};
      if (_crFile_io_mcr_write_4_valid)
        hostTriggerPCEndHigh <= _crFile_io_mcr_write_4_bits[1:0];
      if (_crFile_io_mcr_write_5_valid)
        hostTriggerPCEndLow <= _crFile_io_mcr_write_5_bits;
      triggerPCEnd <= {hostTriggerPCEndHigh, hostTriggerPCEndLow};
      if (_crFile_io_mcr_write_6_valid)
        hostTriggerCycleCountStartHigh <= _crFile_io_mcr_write_6_bits;
      if (_crFile_io_mcr_write_7_valid)
        hostTriggerCycleCountStartLow <= _crFile_io_mcr_write_7_bits;
      triggerCycleCountStart <=
        {hostTriggerCycleCountStartHigh, hostTriggerCycleCountStartLow};
      if (_crFile_io_mcr_write_8_valid)
        hostTriggerCycleCountEndHigh <= _crFile_io_mcr_write_8_bits;
      if (_crFile_io_mcr_write_9_valid)
        hostTriggerCycleCountEndLow <= _crFile_io_mcr_write_9_bits;
      triggerCycleCountEnd <= {hostTriggerCycleCountEndHigh, hostTriggerCycleCountEndLow};
      if (hPort_toHost_hReady_0 & hPort_toHost_hValid)
        trace_cycle_counter <= trace_cycle_counter + 64'h1;
      if (_crFile_io_mcr_write_10_valid)
        hostTriggerStartInst <= _crFile_io_mcr_write_10_bits;
      if (_crFile_io_mcr_write_11_valid)
        hostTriggerStartInstMask <= _crFile_io_mcr_write_11_bits;
      if (_crFile_io_mcr_write_12_valid)
        hostTriggerEndInst <= _crFile_io_mcr_write_12_bits;
      if (_crFile_io_mcr_write_13_valid)
        hostTriggerEndInstMask <= _crFile_io_mcr_write_13_bits;
      if (_crFile_io_mcr_write_14_valid)
        triggerSelector <= _crFile_io_mcr_write_14_bits;
      triggerCycleCountVal <=
        trace_cycle_counter >= triggerCycleCountStart
        & trace_cycle_counter <= triggerCycleCountEnd;
      if (traces_0_valid) begin
        triggerPCValVec_0 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_0_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_0_iaddr
              & triggerPCValVec_0) & triggerPCValVec_0;
        triggerInstValVec_0 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_0_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_0_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_0;
      end
      if (traces_1_valid) begin
        triggerPCValVec_1 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_1_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_1_iaddr
              & triggerPCValVec_1) & triggerPCValVec_1;
        triggerInstValVec_1 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_1_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_1_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_1;
      end
      if (traces_2_valid) begin
        triggerPCValVec_2 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_2_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_2_iaddr
              & triggerPCValVec_2) & triggerPCValVec_2;
        triggerInstValVec_2 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_2_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_2_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_2;
      end
      if (traces_3_valid) begin
        triggerPCValVec_3 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_3_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_3_iaddr
              & triggerPCValVec_3) & triggerPCValVec_3;
        triggerInstValVec_3 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_3_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_3_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_3;
      end
      if (traces_4_valid) begin
        triggerPCValVec_4 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_4_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_4_iaddr
              & triggerPCValVec_4) & triggerPCValVec_4;
        triggerInstValVec_4 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_4_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_4_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_4;
      end
      if (traces_5_valid) begin
        triggerPCValVec_5 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_5_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_5_iaddr
              & triggerPCValVec_5) & triggerPCValVec_5;
        triggerInstValVec_5 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_5_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_5_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_5;
      end
      if (traces_6_valid) begin
        triggerPCValVec_6 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_6_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_6_iaddr
              & triggerPCValVec_6) & triggerPCValVec_6;
        triggerInstValVec_6 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_6_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_6_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_6;
      end
      if (traces_7_valid) begin
        triggerPCValVec_7 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_7_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_7_iaddr
              & triggerPCValVec_7) & triggerPCValVec_7;
        triggerInstValVec_7 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_7_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_7_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_7;
      end
      if (traces_8_valid) begin
        triggerPCValVec_8 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_8_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_8_iaddr
              & triggerPCValVec_8) & triggerPCValVec_8;
        triggerInstValVec_8 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_8_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_8_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_8;
      end
      if (traces_9_valid) begin
        triggerPCValVec_9 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_9_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_9_iaddr
              & triggerPCValVec_9) & triggerPCValVec_9;
        triggerInstValVec_9 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_9_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_9_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_9;
      end
      if (traces_10_valid) begin
        triggerPCValVec_10 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_10_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_10_iaddr
              & triggerPCValVec_10) & triggerPCValVec_10;
        triggerInstValVec_10 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_10_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_10_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_10;
      end
      if (traces_11_valid) begin
        triggerPCValVec_11 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_11_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_11_iaddr
              & triggerPCValVec_11) & triggerPCValVec_11;
        triggerInstValVec_11 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_11_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_11_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_11;
      end
      if (traces_12_valid) begin
        triggerPCValVec_12 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_12_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_12_iaddr
              & triggerPCValVec_12) & triggerPCValVec_12;
        triggerInstValVec_12 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_12_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_12_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_12;
      end
      if (traces_13_valid) begin
        triggerPCValVec_13 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_13_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_13_iaddr
              & triggerPCValVec_13) & triggerPCValVec_13;
        triggerInstValVec_13 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_13_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_13_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_13;
      end
      if (traces_14_valid) begin
        triggerPCValVec_14 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_14_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_14_iaddr
              & triggerPCValVec_14) & triggerPCValVec_14;
        triggerInstValVec_14 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_14_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_14_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_14;
      end
      if (traces_15_valid) begin
        triggerPCValVec_15 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_15_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_15_iaddr
              & triggerPCValVec_15) & triggerPCValVec_15;
        triggerInstValVec_15 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_15_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_15_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_15;
      end
      if (traces_16_valid) begin
        triggerPCValVec_16 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_16_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_16_iaddr
              & triggerPCValVec_16) & triggerPCValVec_16;
        triggerInstValVec_16 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_16_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_16_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_16;
      end
      if (traces_17_valid) begin
        triggerPCValVec_17 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_17_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_17_iaddr
              & triggerPCValVec_17) & triggerPCValVec_17;
        triggerInstValVec_17 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_17_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_17_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_17;
      end
      if (traces_18_valid) begin
        triggerPCValVec_18 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_18_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_18_iaddr
              & triggerPCValVec_18) & triggerPCValVec_18;
        triggerInstValVec_18 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_18_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_18_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_18;
      end
      if (traces_19_valid) begin
        triggerPCValVec_19 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_19_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_19_iaddr
              & triggerPCValVec_19) & triggerPCValVec_19;
        triggerInstValVec_19 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_19_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_19_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_19;
      end
      if (traces_20_valid) begin
        triggerPCValVec_20 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_20_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_20_iaddr
              & triggerPCValVec_20) & triggerPCValVec_20;
        triggerInstValVec_20 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_20_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_20_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_20;
      end
      if (traces_21_valid) begin
        triggerPCValVec_21 <=
          triggerPCStart == hPort_hBits_tiletrace_trace_retiredinsns_21_iaddr
          | ~(triggerPCEnd == hPort_hBits_tiletrace_trace_retiredinsns_21_iaddr
              & triggerPCValVec_21) & triggerPCValVec_21;
        triggerInstValVec_21 <=
          ((hostTriggerStartInst ^ hPort_hBits_tiletrace_trace_retiredinsns_21_insn)
           & hostTriggerStartInstMask) == 32'h0
          | (|((hostTriggerEndInst ^ hPort_hBits_tiletrace_trace_retiredinsns_21_insn)
               & hostTriggerEndInstMask)) & triggerInstValVec_21;
      end
      if (_hPort_fromHost_hValid_T & hPort_fromHost_hReady & streamToHostCPU_ready
          & initDone)
        counter <= 3'h0;
      else if (anyValidRemainMux & traceEnable & hPort_toHost_hValid
               & hPort_fromHost_hReady & streamToHostCPU_ready & initDone)
        counter <= counter + 3'h1;
      if (_hPort_fromHost_hValid_T & hPort_fromHost_hReady & streamToHostCPU_ready
          & initDone)
        triggerReg <= trigger;
    end
  end
  MCRFile crFile (
    .clock                 (clock),
    .reset                 (reset),
    .io_nasti_aw_ready     (io_ctrl_aw_ready),
    .io_nasti_aw_valid     (io_ctrl_aw_valid),
    .io_nasti_aw_bits_addr (io_ctrl_aw_bits_addr),
    .io_nasti_aw_bits_len  (io_ctrl_aw_bits_len),
    .io_nasti_aw_bits_id   (io_ctrl_aw_bits_id),
    .io_nasti_w_ready      (io_ctrl_w_ready),
    .io_nasti_w_valid      (io_ctrl_w_valid),
    .io_nasti_w_bits_data  (io_ctrl_w_bits_data),
    .io_nasti_b_ready      (io_ctrl_b_ready),
    .io_nasti_b_valid      (io_ctrl_b_valid),
    .io_nasti_b_bits_id    (io_ctrl_b_bits_id),
    .io_nasti_ar_ready     (io_ctrl_ar_ready),
    .io_nasti_ar_valid     (io_ctrl_ar_valid),
    .io_nasti_ar_bits_addr (io_ctrl_ar_bits_addr),
    .io_nasti_ar_bits_len  (io_ctrl_ar_bits_len),
    .io_nasti_ar_bits_id   (io_ctrl_ar_bits_id),
    .io_nasti_r_ready      (io_ctrl_r_ready),
    .io_nasti_r_valid      (io_ctrl_r_valid),
    .io_nasti_r_bits_data  (io_ctrl_r_bits_data),
    .io_nasti_r_bits_id    (io_ctrl_r_bits_id),
    .io_mcr_read_0_bits    ({31'h0, initDone}),
    .io_mcr_read_1_bits    ({31'h0, traceEnable}),
    .io_mcr_read_2_ready   (_crFile_io_mcr_read_2_ready),
    .io_mcr_read_3_ready   (_crFile_io_mcr_read_3_ready),
    .io_mcr_read_4_ready   (_crFile_io_mcr_read_4_ready),
    .io_mcr_read_5_ready   (_crFile_io_mcr_read_5_ready),
    .io_mcr_read_6_ready   (_crFile_io_mcr_read_6_ready),
    .io_mcr_read_7_ready   (_crFile_io_mcr_read_7_ready),
    .io_mcr_read_8_ready   (_crFile_io_mcr_read_8_ready),
    .io_mcr_read_9_ready   (_crFile_io_mcr_read_9_ready),
    .io_mcr_read_10_ready  (_crFile_io_mcr_read_10_ready),
    .io_mcr_read_11_ready  (_crFile_io_mcr_read_11_ready),
    .io_mcr_read_12_ready  (_crFile_io_mcr_read_12_ready),
    .io_mcr_read_13_ready  (_crFile_io_mcr_read_13_ready),
    .io_mcr_read_14_ready  (_crFile_io_mcr_read_14_ready),
    .io_mcr_write_0_valid  (_crFile_io_mcr_write_0_valid),
    .io_mcr_write_0_bits   (_crFile_io_mcr_write_0_bits),
    .io_mcr_write_1_valid  (_crFile_io_mcr_write_1_valid),
    .io_mcr_write_1_bits   (_crFile_io_mcr_write_1_bits),
    .io_mcr_write_2_valid  (_crFile_io_mcr_write_2_valid),
    .io_mcr_write_2_bits   (_crFile_io_mcr_write_2_bits),
    .io_mcr_write_3_valid  (_crFile_io_mcr_write_3_valid),
    .io_mcr_write_3_bits   (_crFile_io_mcr_write_3_bits),
    .io_mcr_write_4_valid  (_crFile_io_mcr_write_4_valid),
    .io_mcr_write_4_bits   (_crFile_io_mcr_write_4_bits),
    .io_mcr_write_5_valid  (_crFile_io_mcr_write_5_valid),
    .io_mcr_write_5_bits   (_crFile_io_mcr_write_5_bits),
    .io_mcr_write_6_valid  (_crFile_io_mcr_write_6_valid),
    .io_mcr_write_6_bits   (_crFile_io_mcr_write_6_bits),
    .io_mcr_write_7_valid  (_crFile_io_mcr_write_7_valid),
    .io_mcr_write_7_bits   (_crFile_io_mcr_write_7_bits),
    .io_mcr_write_8_valid  (_crFile_io_mcr_write_8_valid),
    .io_mcr_write_8_bits   (_crFile_io_mcr_write_8_bits),
    .io_mcr_write_9_valid  (_crFile_io_mcr_write_9_valid),
    .io_mcr_write_9_bits   (_crFile_io_mcr_write_9_bits),
    .io_mcr_write_10_valid (_crFile_io_mcr_write_10_valid),
    .io_mcr_write_10_bits  (_crFile_io_mcr_write_10_bits),
    .io_mcr_write_11_valid (_crFile_io_mcr_write_11_valid),
    .io_mcr_write_11_bits  (_crFile_io_mcr_write_11_bits),
    .io_mcr_write_12_valid (_crFile_io_mcr_write_12_valid),
    .io_mcr_write_12_bits  (_crFile_io_mcr_write_12_bits),
    .io_mcr_write_13_valid (_crFile_io_mcr_write_13_valid),
    .io_mcr_write_13_bits  (_crFile_io_mcr_write_13_bits),
    .io_mcr_write_14_valid (_crFile_io_mcr_write_14_valid),
    .io_mcr_write_14_bits  (_crFile_io_mcr_write_14_bits)
  );
  assign streamToHostCPU_valid =
    anyValidRemainMux & traceEnable & hPort_toHost_hValid & hPort_fromHost_hReady
    & initDone & trigger;
  assign streamToHostCPU_bits =
    {_maybeFire_T_3
       ? {384'h0,
          traces_21_valid,
          29'h0,
          hPort_hBits_tiletrace_trace_retiredinsns_21_iaddr}
       : _anyValidRemainMux_T_4
           ? {traces_20_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_20_iaddr,
              traces_19_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_19_iaddr,
              traces_18_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_18_iaddr,
              traces_17_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_17_iaddr,
              traces_16_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_16_iaddr,
              traces_15_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_15_iaddr,
              traces_14_valid,
              29'h0,
              hPort_hBits_tiletrace_trace_retiredinsns_14_iaddr}
           : _anyValidRemainMux_T_2
               ? {traces_13_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_13_iaddr,
                  traces_12_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_12_iaddr,
                  traces_11_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_11_iaddr,
                  traces_10_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_10_iaddr,
                  traces_9_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_9_iaddr,
                  traces_8_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_8_iaddr,
                  traces_7_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_7_iaddr}
               : {traces_6_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_6_iaddr,
                  traces_5_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_5_iaddr,
                  traces_4_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_4_iaddr,
                  traces_3_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_3_iaddr,
                  traces_2_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_2_iaddr,
                  traces_1_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_1_iaddr,
                  traces_0_valid,
                  29'h0,
                  hPort_hBits_tiletrace_trace_retiredinsns_0_iaddr},
     trace_cycle_counter};
  assign io_ctrl_b_bits_resp = 2'h0;
  assign io_ctrl_b_bits_user = 1'h0;
  assign io_ctrl_r_bits_resp = 2'h0;
  assign io_ctrl_r_bits_last = 1'h1;
  assign io_ctrl_r_bits_user = 1'h0;
  assign hPort_hBits_triggerCredit = trigger & ~triggerReg;
  assign hPort_hBits_triggerDebit = ~trigger & triggerReg;
  assign hPort_toHost_hReady = hPort_toHost_hReady_0;
  assign hPort_fromHost_hValid =
    _hPort_fromHost_hValid_T & streamToHostCPU_ready & initDone;
endmodule
