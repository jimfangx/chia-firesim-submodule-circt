// See LICENSE for license details.
// Generated from the corrected Scala LoadMemWidget; see provenance.json.
module Nasti2AXI4IdentityModule(
  input         io_axi4_aw_ready,
  output        io_axi4_aw_valid,
  output [34:0] io_axi4_aw_bits_addr,
  output [7:0]  io_axi4_aw_bits_len,
  input         io_axi4_w_ready,
  output        io_axi4_w_valid,
  output [63:0] io_axi4_w_bits_data,
  output        io_axi4_w_bits_last,
                io_axi4_b_ready,
  input         io_axi4_b_valid,
                io_axi4_ar_ready,
  output        io_axi4_ar_valid,
  output [34:0] io_axi4_ar_bits_addr,
  output        io_axi4_r_ready,
  input         io_axi4_r_valid,
  input  [63:0] io_axi4_r_bits_data,
  output        io_nasti_aw_ready,
  input         io_nasti_aw_valid,
  input  [34:0] io_nasti_aw_bits_addr,
  input  [7:0]  io_nasti_aw_bits_len,
  output        io_nasti_w_ready,
  input         io_nasti_w_valid,
  input  [63:0] io_nasti_w_bits_data,
  input         io_nasti_w_bits_last,
                io_nasti_b_ready,
  output        io_nasti_b_valid,
                io_nasti_ar_ready,
  input         io_nasti_ar_valid,
  input  [34:0] io_nasti_ar_bits_addr,
  input         io_nasti_r_ready,
  output        io_nasti_r_valid,
  output [63:0] io_nasti_r_bits_data
);
  assign io_axi4_aw_valid = io_nasti_aw_valid;
  assign io_axi4_aw_bits_addr = io_nasti_aw_bits_addr;
  assign io_axi4_aw_bits_len = io_nasti_aw_bits_len;
  assign io_axi4_w_valid = io_nasti_w_valid;
  assign io_axi4_w_bits_data = io_nasti_w_bits_data;
  assign io_axi4_w_bits_last = io_nasti_w_bits_last;
  assign io_axi4_b_ready = io_nasti_b_ready;
  assign io_axi4_ar_valid = io_nasti_ar_valid;
  assign io_axi4_ar_bits_addr = io_nasti_ar_bits_addr;
  assign io_axi4_r_ready = io_nasti_r_ready;
  assign io_nasti_aw_ready = io_axi4_aw_ready;
  assign io_nasti_w_ready = io_axi4_w_ready;
  assign io_nasti_b_valid = io_axi4_b_valid;
  assign io_nasti_ar_ready = io_axi4_ar_ready;
  assign io_nasti_r_valid = io_axi4_r_valid;
  assign io_nasti_r_bits_data = io_axi4_r_bits_data;
endmodule
module ram_2x71(
  input         R0_addr,
                R0_en,
                R0_clk,
  output [70:0] R0_data,
  input         W0_addr,
                W0_en,
                W0_clk,
  input  [70:0] W0_data
);
  reg [70:0] Memory[0:1];
  always @(posedge W0_clk) begin
    if (W0_en & 1'h1)
      Memory[W0_addr] <= W0_data;
  end
  assign R0_data = R0_en ? Memory[R0_addr] : 71'bx;
endmodule
module Queue(
  input         clock,
                reset,
  output        io_enq_ready,
  input         io_enq_valid,
  input  [34:0] io_enq_bits_addr,
                io_enq_bits_len,
  input         io_deq_ready,
  output        io_deq_valid,
                io_deq_bits_zero,
  output [34:0] io_deq_bits_addr,
                io_deq_bits_len
);
  wire [70:0] _ram_ext_R0_data;
  reg         wrap;
  reg         wrap_1;
  reg         maybe_full;
  wire        ptr_match = wrap == wrap_1;
  wire        empty = ptr_match & ~maybe_full;
  wire        full = ptr_match & maybe_full;
  wire        do_enq = ~full & io_enq_valid;
  always @(posedge clock) begin
    if (reset) begin
      wrap <= 1'h0;
      wrap_1 <= 1'h0;
      maybe_full <= 1'h0;
    end
    else begin
      automatic logic do_deq = io_deq_ready & ~empty;
      if (do_enq)
        wrap <= wrap - 1'h1;
      if (do_deq)
        wrap_1 <= wrap_1 - 1'h1;
      if (~(do_enq == do_deq))
        maybe_full <= do_enq;
    end
  end
  ram_2x71 ram_ext (
    .R0_addr (wrap_1),
    .R0_en   (1'h1),
    .R0_clk  (clock),
    .R0_data (_ram_ext_R0_data),
    .W0_addr (wrap),
    .W0_en   (do_enq),
    .W0_clk  (clock),
    .W0_data ({io_enq_bits_len, io_enq_bits_addr, 1'h0})
  );
  assign io_enq_ready = ~full;
  assign io_deq_valid = ~empty;
  assign io_deq_bits_zero = _ram_ext_R0_data[0];
  assign io_deq_bits_addr = _ram_ext_R0_data[35:1];
  assign io_deq_bits_len = _ram_ext_R0_data[70:36];
endmodule
module MultiWidthFifo(
  input         clock,
                reset,
  output        io_in_ready,
  input         io_in_valid,
  input  [31:0] io_in_bits,
  input         io_out_ready,
  output        io_out_valid,
  output [63:0] io_out_bits
);
  reg  [31:0]       wdata_0;
  reg  [31:0]       wdata_1;
  reg  [31:0]       wdata_2;
  reg  [31:0]       wdata_3;
  reg  [31:0]       wdata_4;
  reg  [31:0]       wdata_5;
  reg  [31:0]       wdata_6;
  reg  [31:0]       wdata_7;
  reg  [31:0]       wdata_8;
  reg  [31:0]       wdata_9;
  reg  [31:0]       wdata_10;
  reg  [31:0]       wdata_11;
  reg  [31:0]       wdata_12;
  reg  [31:0]       wdata_13;
  reg  [31:0]       wdata_14;
  reg  [31:0]       wdata_15;
  reg  [31:0]       wdata_16;
  reg  [31:0]       wdata_17;
  reg  [31:0]       wdata_18;
  reg  [31:0]       wdata_19;
  reg  [31:0]       wdata_20;
  reg  [31:0]       wdata_21;
  reg  [31:0]       wdata_22;
  reg  [31:0]       wdata_23;
  reg  [31:0]       wdata_24;
  reg  [31:0]       wdata_25;
  reg  [31:0]       wdata_26;
  reg  [31:0]       wdata_27;
  reg  [31:0]       wdata_28;
  reg  [31:0]       wdata_29;
  reg  [31:0]       wdata_30;
  reg  [31:0]       wdata_31;
  reg  [31:0]       wdata_32;
  reg  [31:0]       wdata_33;
  reg  [31:0]       wdata_34;
  reg  [31:0]       wdata_35;
  reg  [31:0]       wdata_36;
  reg  [31:0]       wdata_37;
  reg  [31:0]       wdata_38;
  reg  [31:0]       wdata_39;
  reg  [31:0]       wdata_40;
  reg  [31:0]       wdata_41;
  reg  [31:0]       wdata_42;
  reg  [31:0]       wdata_43;
  reg  [31:0]       wdata_44;
  reg  [31:0]       wdata_45;
  reg  [31:0]       wdata_46;
  reg  [31:0]       wdata_47;
  reg  [31:0]       wdata_48;
  reg  [31:0]       wdata_49;
  reg  [31:0]       wdata_50;
  reg  [31:0]       wdata_51;
  reg  [31:0]       wdata_52;
  reg  [31:0]       wdata_53;
  reg  [31:0]       wdata_54;
  reg  [31:0]       wdata_55;
  reg  [31:0]       wdata_56;
  reg  [31:0]       wdata_57;
  reg  [31:0]       wdata_58;
  reg  [31:0]       wdata_59;
  reg  [31:0]       wdata_60;
  reg  [31:0]       wdata_61;
  reg  [31:0]       wdata_62;
  reg  [31:0]       wdata_63;
  reg  [5:0]        head;
  reg  [4:0]        tail;
  reg  [6:0]        size;
  wire [31:0][63:0] _GEN =
    {{{wdata_63, wdata_62}},
     {{wdata_61, wdata_60}},
     {{wdata_59, wdata_58}},
     {{wdata_57, wdata_56}},
     {{wdata_55, wdata_54}},
     {{wdata_53, wdata_52}},
     {{wdata_51, wdata_50}},
     {{wdata_49, wdata_48}},
     {{wdata_47, wdata_46}},
     {{wdata_45, wdata_44}},
     {{wdata_43, wdata_42}},
     {{wdata_41, wdata_40}},
     {{wdata_39, wdata_38}},
     {{wdata_37, wdata_36}},
     {{wdata_35, wdata_34}},
     {{wdata_33, wdata_32}},
     {{wdata_31, wdata_30}},
     {{wdata_29, wdata_28}},
     {{wdata_27, wdata_26}},
     {{wdata_25, wdata_24}},
     {{wdata_23, wdata_22}},
     {{wdata_21, wdata_20}},
     {{wdata_19, wdata_18}},
     {{wdata_17, wdata_16}},
     {{wdata_15, wdata_14}},
     {{wdata_13, wdata_12}},
     {{wdata_11, wdata_10}},
     {{wdata_9, wdata_8}},
     {{wdata_7, wdata_6}},
     {{wdata_5, wdata_4}},
     {{wdata_3, wdata_2}},
     {{wdata_1, wdata_0}}};
  always @(posedge clock) begin
    automatic logic _size_T_5;
    _size_T_5 = ~(size[6]) & io_in_valid;
    if (_size_T_5 & head == 6'h0)
      wdata_0 <= io_in_bits;
    if (_size_T_5 & head == 6'h1)
      wdata_1 <= io_in_bits;
    if (_size_T_5 & head == 6'h2)
      wdata_2 <= io_in_bits;
    if (_size_T_5 & head == 6'h3)
      wdata_3 <= io_in_bits;
    if (_size_T_5 & head == 6'h4)
      wdata_4 <= io_in_bits;
    if (_size_T_5 & head == 6'h5)
      wdata_5 <= io_in_bits;
    if (_size_T_5 & head == 6'h6)
      wdata_6 <= io_in_bits;
    if (_size_T_5 & head == 6'h7)
      wdata_7 <= io_in_bits;
    if (_size_T_5 & head == 6'h8)
      wdata_8 <= io_in_bits;
    if (_size_T_5 & head == 6'h9)
      wdata_9 <= io_in_bits;
    if (_size_T_5 & head == 6'hA)
      wdata_10 <= io_in_bits;
    if (_size_T_5 & head == 6'hB)
      wdata_11 <= io_in_bits;
    if (_size_T_5 & head == 6'hC)
      wdata_12 <= io_in_bits;
    if (_size_T_5 & head == 6'hD)
      wdata_13 <= io_in_bits;
    if (_size_T_5 & head == 6'hE)
      wdata_14 <= io_in_bits;
    if (_size_T_5 & head == 6'hF)
      wdata_15 <= io_in_bits;
    if (_size_T_5 & head == 6'h10)
      wdata_16 <= io_in_bits;
    if (_size_T_5 & head == 6'h11)
      wdata_17 <= io_in_bits;
    if (_size_T_5 & head == 6'h12)
      wdata_18 <= io_in_bits;
    if (_size_T_5 & head == 6'h13)
      wdata_19 <= io_in_bits;
    if (_size_T_5 & head == 6'h14)
      wdata_20 <= io_in_bits;
    if (_size_T_5 & head == 6'h15)
      wdata_21 <= io_in_bits;
    if (_size_T_5 & head == 6'h16)
      wdata_22 <= io_in_bits;
    if (_size_T_5 & head == 6'h17)
      wdata_23 <= io_in_bits;
    if (_size_T_5 & head == 6'h18)
      wdata_24 <= io_in_bits;
    if (_size_T_5 & head == 6'h19)
      wdata_25 <= io_in_bits;
    if (_size_T_5 & head == 6'h1A)
      wdata_26 <= io_in_bits;
    if (_size_T_5 & head == 6'h1B)
      wdata_27 <= io_in_bits;
    if (_size_T_5 & head == 6'h1C)
      wdata_28 <= io_in_bits;
    if (_size_T_5 & head == 6'h1D)
      wdata_29 <= io_in_bits;
    if (_size_T_5 & head == 6'h1E)
      wdata_30 <= io_in_bits;
    if (_size_T_5 & head == 6'h1F)
      wdata_31 <= io_in_bits;
    if (_size_T_5 & head == 6'h20)
      wdata_32 <= io_in_bits;
    if (_size_T_5 & head == 6'h21)
      wdata_33 <= io_in_bits;
    if (_size_T_5 & head == 6'h22)
      wdata_34 <= io_in_bits;
    if (_size_T_5 & head == 6'h23)
      wdata_35 <= io_in_bits;
    if (_size_T_5 & head == 6'h24)
      wdata_36 <= io_in_bits;
    if (_size_T_5 & head == 6'h25)
      wdata_37 <= io_in_bits;
    if (_size_T_5 & head == 6'h26)
      wdata_38 <= io_in_bits;
    if (_size_T_5 & head == 6'h27)
      wdata_39 <= io_in_bits;
    if (_size_T_5 & head == 6'h28)
      wdata_40 <= io_in_bits;
    if (_size_T_5 & head == 6'h29)
      wdata_41 <= io_in_bits;
    if (_size_T_5 & head == 6'h2A)
      wdata_42 <= io_in_bits;
    if (_size_T_5 & head == 6'h2B)
      wdata_43 <= io_in_bits;
    if (_size_T_5 & head == 6'h2C)
      wdata_44 <= io_in_bits;
    if (_size_T_5 & head == 6'h2D)
      wdata_45 <= io_in_bits;
    if (_size_T_5 & head == 6'h2E)
      wdata_46 <= io_in_bits;
    if (_size_T_5 & head == 6'h2F)
      wdata_47 <= io_in_bits;
    if (_size_T_5 & head == 6'h30)
      wdata_48 <= io_in_bits;
    if (_size_T_5 & head == 6'h31)
      wdata_49 <= io_in_bits;
    if (_size_T_5 & head == 6'h32)
      wdata_50 <= io_in_bits;
    if (_size_T_5 & head == 6'h33)
      wdata_51 <= io_in_bits;
    if (_size_T_5 & head == 6'h34)
      wdata_52 <= io_in_bits;
    if (_size_T_5 & head == 6'h35)
      wdata_53 <= io_in_bits;
    if (_size_T_5 & head == 6'h36)
      wdata_54 <= io_in_bits;
    if (_size_T_5 & head == 6'h37)
      wdata_55 <= io_in_bits;
    if (_size_T_5 & head == 6'h38)
      wdata_56 <= io_in_bits;
    if (_size_T_5 & head == 6'h39)
      wdata_57 <= io_in_bits;
    if (_size_T_5 & head == 6'h3A)
      wdata_58 <= io_in_bits;
    if (_size_T_5 & head == 6'h3B)
      wdata_59 <= io_in_bits;
    if (_size_T_5 & head == 6'h3C)
      wdata_60 <= io_in_bits;
    if (_size_T_5 & head == 6'h3D)
      wdata_61 <= io_in_bits;
    if (_size_T_5 & head == 6'h3E)
      wdata_62 <= io_in_bits;
    if (_size_T_5 & (&head))
      wdata_63 <= io_in_bits;
    if (reset) begin
      head <= 6'h0;
      tail <= 5'h0;
      size <= 7'h0;
    end
    else begin
      automatic logic _size_T_8;
      _size_T_8 = io_out_ready & (|(size[6:1]));
      if (_size_T_5)
        head <= head + 6'h1;
      if (_size_T_8)
        tail <= tail + 5'h1;
      if (_size_T_5 & _size_T_8)
        size <= size - 7'h1;
      else if (_size_T_5)
        size <= size + 7'h1;
      else if (_size_T_8)
        size <= size - 7'h2;
    end
  end
  assign io_in_ready = ~(size[6]);
  assign io_out_valid = |(size[6:1]);
  assign io_out_bits = _GEN[tail];
endmodule
module Arbiter(
  output        io_in_0_ready,
  input         io_in_0_valid,
                io_in_0_bits_zero,
  input  [34:0] io_in_0_bits_addr,
                io_in_0_bits_len,
  output        io_in_1_ready,
  input         io_in_1_valid,
                io_out_ready,
  output        io_out_valid,
                io_out_bits_zero,
  output [34:0] io_out_bits_addr,
                io_out_bits_len
);
  assign io_in_0_ready = io_out_ready;
  assign io_in_1_ready = ~io_in_0_valid & io_out_ready;
  assign io_out_valid = io_in_0_valid | io_in_1_valid;
  assign io_out_bits_zero = ~io_in_0_valid | io_in_0_bits_zero;
  assign io_out_bits_addr = io_in_0_valid ? io_in_0_bits_addr : 35'h0;
  assign io_out_bits_len = io_in_0_valid ? io_in_0_bits_len : 35'h100000000;
endmodule
module LoadMemWriter(
  input         clock,
                reset,
  output        io_req_ready,
  input         io_req_valid,
                io_req_bits_zero,
  input  [34:0] io_req_bits_addr,
                io_req_bits_len,
  output        io_data_ready,
  input         io_data_valid,
  input  [63:0] io_data_bits,
  input         io_mem_aw_ready,
  output        io_mem_aw_valid,
  output [34:0] io_mem_aw_bits_addr,
  output [7:0]  io_mem_aw_bits_len,
  input         io_mem_w_ready,
  output        io_mem_w_valid,
  output [63:0] io_mem_w_bits_data,
  output        io_mem_w_bits_last,
                io_mem_b_ready,
  input         io_mem_b_valid
);
  reg         wZero;
  reg  [34:0] wAddr;
  reg  [34:0] wLen;
  reg  [4:0]  wBeatsLeft;
  wire [34:0] nextBurstLen = wLen > 35'h20 ? 35'h20 : wLen;
  reg  [1:0]  state;
  wire        io_req_ready_0 = state == 2'h0;
  wire        io_mem_aw_valid_0 = state == 2'h1;
  wire [7:0]  _wBeatsLeft_T = nextBurstLen[7:0] - 8'h1;
  wire        _io_mem_w_valid_T = state == 2'h2;
  wire        io_mem_w_valid_0 = _io_mem_w_valid_T & (wZero | io_data_valid);
  wire        io_mem_w_bits_x9 = wBeatsLeft == 5'h0;
  always @(posedge clock) begin
    automatic logic _GEN;
    automatic logic _GEN_0;
    _GEN = io_req_ready_0 & io_req_valid;
    _GEN_0 = io_mem_aw_ready & io_mem_aw_valid_0;
    if (_GEN)
      wZero <= io_req_bits_zero;
    if (_GEN_0) begin
      wAddr <= wAddr + {nextBurstLen[31:0], 3'h0};
      wLen <= wLen - nextBurstLen;
    end
    else if (_GEN) begin
      wAddr <= io_req_bits_addr;
      wLen <= io_req_bits_len;
    end
    if (reset) begin
      wBeatsLeft <= 5'h0;
      state <= 2'h0;
    end
    else begin
      automatic logic _GEN_1;
      _GEN_1 = io_mem_w_ready & io_mem_w_valid_0;
      if (_GEN_1)
        wBeatsLeft <= wBeatsLeft - 5'h1;
      else if (_GEN_0)
        wBeatsLeft <= _wBeatsLeft_T[4:0];
      if ((&state) & io_mem_b_valid)
        state <= {1'h0, |wLen};
      else if (_GEN_1 & io_mem_w_bits_x9)
        state <= 2'h3;
      else if (_GEN_0)
        state <= 2'h2;
      else if (_GEN)
        state <= 2'h1;
    end
  end
  assign io_req_ready = io_req_ready_0;
  assign io_data_ready = _io_mem_w_valid_T & ~wZero & io_mem_w_ready;
  assign io_mem_aw_valid = io_mem_aw_valid_0;
  assign io_mem_aw_bits_addr = wAddr;
  assign io_mem_aw_bits_len = _wBeatsLeft_T;
  assign io_mem_w_valid = io_mem_w_valid_0;
  assign io_mem_w_bits_data = wZero ? 64'h0 : io_data_bits;
  assign io_mem_w_bits_last = io_mem_w_bits_x9;
  assign io_mem_b_ready = &state;
endmodule
module ram_2x35(
  input         R0_addr,
                R0_en,
                R0_clk,
  output [34:0] R0_data,
  input         W0_addr,
                W0_en,
                W0_clk,
  input  [34:0] W0_data
);
  reg [34:0] Memory[0:1];
  always @(posedge W0_clk) begin
    if (W0_en & 1'h1)
      Memory[W0_addr] <= W0_data;
  end
  assign R0_data = R0_en ? Memory[R0_addr] : 35'bx;
endmodule
module Queue_1(
  input         clock,
                reset,
  output        io_enq_ready,
  input         io_enq_valid,
  input  [34:0] io_enq_bits,
  input         io_deq_ready,
  output        io_deq_valid,
  output [34:0] io_deq_bits
);
  reg  wrap;
  reg  wrap_1;
  reg  maybe_full;
  wire ptr_match = wrap == wrap_1;
  wire empty = ptr_match & ~maybe_full;
  wire full = ptr_match & maybe_full;
  wire do_enq = ~full & io_enq_valid;
  always @(posedge clock) begin
    if (reset) begin
      wrap <= 1'h0;
      wrap_1 <= 1'h0;
      maybe_full <= 1'h0;
    end
    else begin
      automatic logic do_deq = io_deq_ready & ~empty;
      if (do_enq)
        wrap <= wrap - 1'h1;
      if (do_deq)
        wrap_1 <= wrap_1 - 1'h1;
      if (~(do_enq == do_deq))
        maybe_full <= do_enq;
    end
  end
  ram_2x35 ram_ext (
    .R0_addr (wrap_1),
    .R0_en   (1'h1),
    .R0_clk  (clock),
    .R0_data (io_deq_bits),
    .W0_addr (wrap),
    .W0_en   (do_enq),
    .W0_clk  (clock),
    .W0_data (io_enq_bits)
  );
  assign io_enq_ready = ~full;
  assign io_deq_valid = ~empty;
endmodule
module MultiWidthFifo_1(
  input         clock,
                reset,
  output        io_in_ready,
  input         io_in_valid,
  input  [63:0] io_in_bits,
  input         io_out_ready,
  output        io_out_valid,
  output [31:0] io_out_bits
);
  reg  [63:0] wdata_0;
  reg         tail;
  reg  [1:0]  size;
  wire        io_in_ready_0 = size == 2'h0;
  always @(posedge clock) begin
    automatic logic _size_T_5;
    _size_T_5 = io_in_ready_0 & io_in_valid;
    if (_size_T_5)
      wdata_0 <= io_in_bits;
    if (reset) begin
      tail <= 1'h0;
      size <= 2'h0;
    end
    else begin
      automatic logic _size_T_8;
      _size_T_8 = io_out_ready & (|size);
      if (_size_T_8)
        tail <= tail - 1'h1;
      if (_size_T_5 & _size_T_8)
        size <= size + 2'h1;
      else if (_size_T_5)
        size <= size - 2'h2;
      else if (_size_T_8)
        size <= size - 2'h1;
    end
  end
  assign io_in_ready = io_in_ready_0;
  assign io_out_valid = |size;
  assign io_out_bits = tail ? wdata_0[63:32] : wdata_0[31:0];
endmodule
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
  input  [31:0] io_mcr_read_5_bits,
                io_mcr_read_6_bits,
  output        io_mcr_read_7_ready,
                io_mcr_read_8_ready,
  input         io_mcr_read_8_valid,
  input  [31:0] io_mcr_read_8_bits,
  output        io_mcr_write_0_valid,
  output [31:0] io_mcr_write_0_bits,
  output        io_mcr_write_1_valid,
  output [31:0] io_mcr_write_1_bits,
  input         io_mcr_write_2_ready,
  output        io_mcr_write_2_valid,
  output [31:0] io_mcr_write_2_bits,
  input         io_mcr_write_3_ready,
  output        io_mcr_write_3_valid,
  input         io_mcr_write_4_ready,
  output        io_mcr_write_4_valid,
  output [31:0] io_mcr_write_4_bits,
  output        io_mcr_write_5_valid,
                io_mcr_write_6_valid,
  output [31:0] io_mcr_write_6_bits,
  input         io_mcr_write_7_ready,
  output        io_mcr_write_7_valid,
  output [31:0] io_mcr_write_7_bits,
  output        io_mcr_write_8_valid
);
  wire [6:0]        _GEN = '{1'h1, 1'h1, 1'h1, 1'h1, 1'h1, 1'h1, 1'h1};
  reg               arFired;
  reg               awFired;
  reg               wFired;
  reg               wCommited;
  reg  [11:0]       bId;
  reg  [11:0]       rId;
  reg  [31:0]       wData;
  reg  [3:0]        wIndex;
  reg  [3:0]        rIndex;
  wire              _GEN_0 = ~awFired & io_nasti_aw_valid;
  wire              _GEN_1 = ~arFired & io_nasti_ar_valid;
  `ifndef SYNTHESIS
    always @(posedge clock) begin
      if (_GEN_0 & ~reset & (|io_nasti_aw_bits_len)) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed\n    at Lib.scala:335 assert(io.nasti.aw.bits.len === 0.U)\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (_GEN_1 & ~reset & (|io_nasti_ar_bits_len)) begin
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
  wire [15:0]       _GEN_2 =
    {_GEN,
     {{io_mcr_read_8_valid},
      {1'h0},
      {1'h1},
      {1'h1},
      {1'h0},
      {1'h0},
      {1'h0},
      {1'h1},
      {1'h1}}};
  wire [15:0][31:0] _GEN_3 =
    {{io_mcr_read_0_bits},
     {io_mcr_read_0_bits},
     {io_mcr_read_0_bits},
     {io_mcr_read_0_bits},
     {io_mcr_read_0_bits},
     {io_mcr_read_0_bits},
     {io_mcr_read_0_bits},
     {io_mcr_read_8_bits},
     {32'h0},
     {io_mcr_read_6_bits},
     {io_mcr_read_5_bits},
     {32'h0},
     {32'h0},
     {32'h0},
     {io_mcr_read_1_bits},
     {io_mcr_read_0_bits}};
  wire              io_nasti_r_valid_0 = arFired & _GEN_2[rIndex];
  wire              io_nasti_b_valid_0 = _io_nasti_b_valid_T & wCommited;
  always @(posedge clock) begin
    automatic logic _GEN_4;
    _GEN_4 = ~wFired & io_nasti_w_valid;
    if (reset) begin
      arFired <= 1'h0;
      awFired <= 1'h0;
      wFired <= 1'h0;
      wCommited <= 1'h0;
    end
    else begin
      automatic logic [6:0]  _GEN_5 = '{1'h1, 1'h1, 1'h1, 1'h1, 1'h1, 1'h1, 1'h1};
      automatic logic        _GEN_6 = io_nasti_b_ready & io_nasti_b_valid_0;
      automatic logic [15:0] _GEN_7 =
        {{io_mcr_write_0_valid_0},
         {io_mcr_write_0_valid_0},
         {io_mcr_write_0_valid_0},
         {io_mcr_write_0_valid_0},
         {io_mcr_write_0_valid_0},
         {io_mcr_write_0_valid_0},
         {io_mcr_write_0_valid_0},
         {io_mcr_write_8_valid_0},
         {io_mcr_write_7_valid_0},
         {io_mcr_write_6_valid_0},
         {io_mcr_write_5_valid_0},
         {io_mcr_write_4_valid_0},
         {io_mcr_write_3_valid_0},
         {io_mcr_write_2_valid_0},
         {io_mcr_write_1_valid_0},
         {io_mcr_write_0_valid_0}};
      automatic logic [15:0] _GEN_8 =
        {_GEN_5,
         {{1'h0},
          {io_mcr_write_7_ready},
          {1'h1},
          {1'h1},
          {io_mcr_write_4_ready},
          {io_mcr_write_3_ready},
          {io_mcr_write_2_ready},
          {1'h1},
          {1'h1}}};
      arFired <= ~(io_nasti_r_ready & io_nasti_r_valid_0) & (_GEN_1 | arFired);
      awFired <= ~_GEN_6 & (_GEN_0 | awFired);
      wFired <= ~_GEN_6 & (_GEN_4 | wFired);
      wCommited <= _GEN_8[wIndex] & _GEN_7[wIndex] | ~_GEN_6 & wCommited;
    end
    if (_GEN_0) begin
      bId <= io_nasti_aw_bits_id;
      wIndex <= io_nasti_aw_bits_addr[5:2];
    end
    if (_GEN_1) begin
      rId <= io_nasti_ar_bits_id;
      rIndex <= io_nasti_ar_bits_addr[5:2];
    end
    if (_GEN_4)
      wData <= io_nasti_w_bits_data;
  end
  assign io_nasti_aw_ready = ~awFired;
  assign io_nasti_w_ready = ~wFired;
  assign io_nasti_b_valid = io_nasti_b_valid_0;
  assign io_nasti_b_bits_id = bId;
  assign io_nasti_ar_ready = ~arFired;
  assign io_nasti_r_valid = io_nasti_r_valid_0;
  assign io_nasti_r_bits_data = _GEN_3[rIndex];
  assign io_nasti_r_bits_id = rId;
  assign io_mcr_read_2_ready = rIndex == 4'h2 & arFired & io_nasti_r_ready;
  assign io_mcr_read_3_ready = rIndex == 4'h3 & arFired & io_nasti_r_ready;
  assign io_mcr_read_4_ready = rIndex == 4'h4 & arFired & io_nasti_r_ready;
  assign io_mcr_read_7_ready = rIndex == 4'h7 & arFired & io_nasti_r_ready;
  assign io_mcr_read_8_ready = rIndex == 4'h8 & arFired & io_nasti_r_ready;
  assign io_mcr_write_0_valid = io_mcr_write_0_valid_0;
  assign io_mcr_write_0_bits = wData;
  assign io_mcr_write_1_valid = io_mcr_write_1_valid_0;
  assign io_mcr_write_1_bits = wData;
  assign io_mcr_write_2_valid = io_mcr_write_2_valid_0;
  assign io_mcr_write_2_bits = wData;
  assign io_mcr_write_3_valid = io_mcr_write_3_valid_0;
  assign io_mcr_write_4_valid = io_mcr_write_4_valid_0;
  assign io_mcr_write_4_bits = wData;
  assign io_mcr_write_5_valid = io_mcr_write_5_valid_0;
  assign io_mcr_write_6_valid = io_mcr_write_6_valid_0;
  assign io_mcr_write_6_bits = wData;
  assign io_mcr_write_7_valid = io_mcr_write_7_valid_0;
  assign io_mcr_write_7_bits = wData;
  assign io_mcr_write_8_valid = io_mcr_write_8_valid_0;
endmodule
module LoadMemWidget(
  input         clock,
                reset,
                auto_to_host_memory_out_aw_ready,
  output        auto_to_host_memory_out_aw_valid,
  output [34:0] auto_to_host_memory_out_aw_bits_addr,
  output [7:0]  auto_to_host_memory_out_aw_bits_len,
  input         auto_to_host_memory_out_w_ready,
  output        auto_to_host_memory_out_w_valid,
  output [63:0] auto_to_host_memory_out_w_bits_data,
  output        auto_to_host_memory_out_w_bits_last,
                auto_to_host_memory_out_b_ready,
  input         auto_to_host_memory_out_b_valid,
                auto_to_host_memory_out_ar_ready,
  output        auto_to_host_memory_out_ar_valid,
  output [34:0] auto_to_host_memory_out_ar_bits_addr,
  output        auto_to_host_memory_out_r_ready,
  input         auto_to_host_memory_out_r_valid,
  input  [63:0] auto_to_host_memory_out_r_bits_data,
  output        io_ctrl_aw_ready,
  input         io_ctrl_aw_valid,
  input  [24:0] io_ctrl_aw_bits_addr,
  input  [7:0]  io_ctrl_aw_bits_len,
  input  [11:0] io_ctrl_aw_bits_id,
  output        io_ctrl_w_ready,
  input         io_ctrl_w_valid,
  input  [31:0] io_ctrl_w_bits_data,
  input         io_ctrl_b_ready,
  output        io_ctrl_b_valid,
  output [11:0] io_ctrl_b_bits_id,
  output        io_ctrl_ar_ready,
  input         io_ctrl_ar_valid,
  input  [24:0] io_ctrl_ar_bits_addr,
  input  [7:0]  io_ctrl_ar_bits_len,
  input  [11:0] io_ctrl_ar_bits_id,
  input         io_ctrl_r_ready,
  output        io_ctrl_r_valid,
  output [31:0] io_ctrl_r_bits_data,
  output [11:0] io_ctrl_r_bits_id
);
  wire        _crFile_io_mcr_read_2_ready;
  wire        _crFile_io_mcr_read_3_ready;
  wire        _crFile_io_mcr_read_4_ready;
  wire        _crFile_io_mcr_read_7_ready;
  wire        _crFile_io_mcr_read_8_ready;
  wire        _crFile_io_mcr_write_0_valid;
  wire [31:0] _crFile_io_mcr_write_0_bits;
  wire        _crFile_io_mcr_write_1_valid;
  wire [31:0] _crFile_io_mcr_write_1_bits;
  wire        _crFile_io_mcr_write_2_valid;
  wire [31:0] _crFile_io_mcr_write_2_bits;
  wire        _crFile_io_mcr_write_3_valid;
  wire        _crFile_io_mcr_write_4_valid;
  wire [31:0] _crFile_io_mcr_write_4_bits;
  wire        _crFile_io_mcr_write_5_valid;
  wire        _crFile_io_mcr_write_6_valid;
  wire [31:0] _crFile_io_mcr_write_6_bits;
  wire        _crFile_io_mcr_write_7_valid;
  wire [31:0] _crFile_io_mcr_write_7_bits;
  wire        _crFile_io_mcr_write_8_valid;
  wire        _rDataQ_io_in_ready;
  wire        _rDataQ_io_out_valid;
  wire [31:0] _rDataQ_io_out_bits;
  wire        _rAddrQ_io_enq_ready;
  wire        _rAddrQ_io_deq_valid;
  wire [34:0] _rAddrQ_io_deq_bits;
  wire        _writer_io_req_ready;
  wire        _writer_io_data_ready;
  wire        _writer_io_mem_aw_valid;
  wire [34:0] _writer_io_mem_aw_bits_addr;
  wire [7:0]  _writer_io_mem_aw_bits_len;
  wire        _writer_io_mem_w_valid;
  wire [63:0] _writer_io_mem_w_bits_data;
  wire        _writer_io_mem_w_bits_last;
  wire        _writer_io_mem_b_ready;
  wire        _reqArb_io_in_0_ready;
  wire        _reqArb_io_in_1_ready;
  wire        _reqArb_io_out_valid;
  wire        _reqArb_io_out_bits_zero;
  wire [34:0] _reqArb_io_out_bits_addr;
  wire [34:0] _reqArb_io_out_bits_len;
  wire        _wDataQ_io_in_ready;
  wire        _wDataQ_io_out_valid;
  wire [63:0] _wDataQ_io_out_bits;
  wire        _wAddrQ_io_enq_ready;
  wire        _wAddrQ_io_deq_valid;
  wire        _wAddrQ_io_deq_bits_zero;
  wire [34:0] _wAddrQ_io_deq_bits_addr;
  wire [34:0] _wAddrQ_io_deq_bits_len;
  wire        _memNasti_conv_io_nasti_aw_ready;
  wire        _memNasti_conv_io_nasti_w_ready;
  wire        _memNasti_conv_io_nasti_b_valid;
  wire        _memNasti_conv_io_nasti_ar_ready;
  wire        _memNasti_conv_io_nasti_r_valid;
  wire [63:0] _memNasti_conv_io_nasti_r_bits_data;
  reg  [2:0]  W_ADDRESS_H;
  reg  [31:0] W_ADDRESS_L;
  reg  [2:0]  R_ADDRESS_H;
  `ifndef SYNTHESIS
    always @(posedge clock) begin
      if (~reset & _crFile_io_mcr_read_2_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Can only write to this decoupled sink\n    at Lib.scala:302 assert(read(index).ready === false.B, \"Can only write to this decoupled sink\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_3_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Can only write to this decoupled sink\n    at Lib.scala:302 assert(read(index).ready === false.B, \"Can only write to this decoupled sink\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_4_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Can only write to this decoupled sink\n    at Lib.scala:302 assert(read(index).ready === false.B, \"Can only write to this decoupled sink\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_write_5_valid) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Register ZERO_FINISHED is read only\n    at Lib.scala:287 assert(write(index).valid =/= true.B, s\"Register ${reg.name} is read only\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_read_7_ready) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Can only write to this decoupled sink\n    at Lib.scala:302 assert(read(index).ready === false.B, \"Can only write to this decoupled sink\")\n");
        if (`STOP_COND_)
          $fatal;
      end
      if (~reset & _crFile_io_mcr_write_8_valid) begin
        if (`ASSERT_VERBOSE_COND_)
          $error("Assertion failed: Can only read from this decoupled source\n    at Lib.scala:307 assert(write(index).valid =/= true.B, \"Can only read from this decoupled source\")\n");
        if (`STOP_COND_)
          $fatal;
      end
    end
  `endif
  always @(posedge clock) begin
    if (_crFile_io_mcr_write_0_valid)
      W_ADDRESS_H <= _crFile_io_mcr_write_0_bits[2:0];
    if (_crFile_io_mcr_write_1_valid)
      W_ADDRESS_L <= _crFile_io_mcr_write_1_bits;
    if (_crFile_io_mcr_write_6_valid)
      R_ADDRESS_H <= _crFile_io_mcr_write_6_bits[2:0];
  end
  Nasti2AXI4IdentityModule memNasti_conv (
    .io_axi4_aw_ready      (auto_to_host_memory_out_aw_ready),
    .io_axi4_aw_valid      (auto_to_host_memory_out_aw_valid),
    .io_axi4_aw_bits_addr  (auto_to_host_memory_out_aw_bits_addr),
    .io_axi4_aw_bits_len   (auto_to_host_memory_out_aw_bits_len),
    .io_axi4_w_ready       (auto_to_host_memory_out_w_ready),
    .io_axi4_w_valid       (auto_to_host_memory_out_w_valid),
    .io_axi4_w_bits_data   (auto_to_host_memory_out_w_bits_data),
    .io_axi4_w_bits_last   (auto_to_host_memory_out_w_bits_last),
    .io_axi4_b_ready       (auto_to_host_memory_out_b_ready),
    .io_axi4_b_valid       (auto_to_host_memory_out_b_valid),
    .io_axi4_ar_ready      (auto_to_host_memory_out_ar_ready),
    .io_axi4_ar_valid      (auto_to_host_memory_out_ar_valid),
    .io_axi4_ar_bits_addr  (auto_to_host_memory_out_ar_bits_addr),
    .io_axi4_r_ready       (auto_to_host_memory_out_r_ready),
    .io_axi4_r_valid       (auto_to_host_memory_out_r_valid),
    .io_axi4_r_bits_data   (auto_to_host_memory_out_r_bits_data),
    .io_nasti_aw_ready     (_memNasti_conv_io_nasti_aw_ready),
    .io_nasti_aw_valid     (_writer_io_mem_aw_valid),
    .io_nasti_aw_bits_addr (_writer_io_mem_aw_bits_addr),
    .io_nasti_aw_bits_len  (_writer_io_mem_aw_bits_len),
    .io_nasti_w_ready      (_memNasti_conv_io_nasti_w_ready),
    .io_nasti_w_valid      (_writer_io_mem_w_valid),
    .io_nasti_w_bits_data  (_writer_io_mem_w_bits_data),
    .io_nasti_w_bits_last  (_writer_io_mem_w_bits_last),
    .io_nasti_b_ready      (_writer_io_mem_b_ready),
    .io_nasti_b_valid      (_memNasti_conv_io_nasti_b_valid),
    .io_nasti_ar_ready     (_memNasti_conv_io_nasti_ar_ready),
    .io_nasti_ar_valid     (_rAddrQ_io_deq_valid),
    .io_nasti_ar_bits_addr (_rAddrQ_io_deq_bits),
    .io_nasti_r_ready      (_rDataQ_io_in_ready),
    .io_nasti_r_valid      (_memNasti_conv_io_nasti_r_valid),
    .io_nasti_r_bits_data  (_memNasti_conv_io_nasti_r_bits_data)
  );
  Queue wAddrQ (
    .clock            (clock),
    .reset            (reset),
    .io_enq_ready     (_wAddrQ_io_enq_ready),
    .io_enq_valid     (_crFile_io_mcr_write_2_valid),
    .io_enq_bits_addr ({W_ADDRESS_H, W_ADDRESS_L}),
    .io_enq_bits_len  ({3'h0, _crFile_io_mcr_write_2_bits}),
    .io_deq_ready     (_reqArb_io_in_0_ready),
    .io_deq_valid     (_wAddrQ_io_deq_valid),
    .io_deq_bits_zero (_wAddrQ_io_deq_bits_zero),
    .io_deq_bits_addr (_wAddrQ_io_deq_bits_addr),
    .io_deq_bits_len  (_wAddrQ_io_deq_bits_len)
  );
  MultiWidthFifo wDataQ (
    .clock        (clock),
    .reset        (reset),
    .io_in_ready  (_wDataQ_io_in_ready),
    .io_in_valid  (_crFile_io_mcr_write_4_valid),
    .io_in_bits   (_crFile_io_mcr_write_4_bits),
    .io_out_ready (_writer_io_data_ready),
    .io_out_valid (_wDataQ_io_out_valid),
    .io_out_bits  (_wDataQ_io_out_bits)
  );
  Arbiter reqArb (
    .io_in_0_ready     (_reqArb_io_in_0_ready),
    .io_in_0_valid     (_wAddrQ_io_deq_valid),
    .io_in_0_bits_zero (_wAddrQ_io_deq_bits_zero),
    .io_in_0_bits_addr (_wAddrQ_io_deq_bits_addr),
    .io_in_0_bits_len  (_wAddrQ_io_deq_bits_len),
    .io_in_1_ready     (_reqArb_io_in_1_ready),
    .io_in_1_valid     (_crFile_io_mcr_write_3_valid),
    .io_out_ready      (_writer_io_req_ready),
    .io_out_valid      (_reqArb_io_out_valid),
    .io_out_bits_zero  (_reqArb_io_out_bits_zero),
    .io_out_bits_addr  (_reqArb_io_out_bits_addr),
    .io_out_bits_len   (_reqArb_io_out_bits_len)
  );
  LoadMemWriter writer (
    .clock               (clock),
    .reset               (reset),
    .io_req_ready        (_writer_io_req_ready),
    .io_req_valid        (_reqArb_io_out_valid),
    .io_req_bits_zero    (_reqArb_io_out_bits_zero),
    .io_req_bits_addr    (_reqArb_io_out_bits_addr),
    .io_req_bits_len     (_reqArb_io_out_bits_len),
    .io_data_ready       (_writer_io_data_ready),
    .io_data_valid       (_wDataQ_io_out_valid),
    .io_data_bits        (_wDataQ_io_out_bits),
    .io_mem_aw_ready     (_memNasti_conv_io_nasti_aw_ready),
    .io_mem_aw_valid     (_writer_io_mem_aw_valid),
    .io_mem_aw_bits_addr (_writer_io_mem_aw_bits_addr),
    .io_mem_aw_bits_len  (_writer_io_mem_aw_bits_len),
    .io_mem_w_ready      (_memNasti_conv_io_nasti_w_ready),
    .io_mem_w_valid      (_writer_io_mem_w_valid),
    .io_mem_w_bits_data  (_writer_io_mem_w_bits_data),
    .io_mem_w_bits_last  (_writer_io_mem_w_bits_last),
    .io_mem_b_ready      (_writer_io_mem_b_ready),
    .io_mem_b_valid      (_memNasti_conv_io_nasti_b_valid)
  );
  Queue_1 rAddrQ (
    .clock        (clock),
    .reset        (reset),
    .io_enq_ready (_rAddrQ_io_enq_ready),
    .io_enq_valid (_crFile_io_mcr_write_7_valid),
    .io_enq_bits  ({R_ADDRESS_H, _crFile_io_mcr_write_7_bits}),
    .io_deq_ready (_memNasti_conv_io_nasti_ar_ready),
    .io_deq_valid (_rAddrQ_io_deq_valid),
    .io_deq_bits  (_rAddrQ_io_deq_bits)
  );
  MultiWidthFifo_1 rDataQ (
    .clock        (clock),
    .reset        (reset),
    .io_in_ready  (_rDataQ_io_in_ready),
    .io_in_valid  (_memNasti_conv_io_nasti_r_valid),
    .io_in_bits   (_memNasti_conv_io_nasti_r_bits_data),
    .io_out_ready (_crFile_io_mcr_read_8_ready),
    .io_out_valid (_rDataQ_io_out_valid),
    .io_out_bits  (_rDataQ_io_out_bits)
  );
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
    .io_mcr_read_0_bits    ({29'h0, W_ADDRESS_H}),
    .io_mcr_read_1_bits    (W_ADDRESS_L),
    .io_mcr_read_2_ready   (_crFile_io_mcr_read_2_ready),
    .io_mcr_read_3_ready   (_crFile_io_mcr_read_3_ready),
    .io_mcr_read_4_ready   (_crFile_io_mcr_read_4_ready),
    .io_mcr_read_5_bits    ({31'h0, _writer_io_req_ready}),
    .io_mcr_read_6_bits    ({29'h0, R_ADDRESS_H}),
    .io_mcr_read_7_ready   (_crFile_io_mcr_read_7_ready),
    .io_mcr_read_8_ready   (_crFile_io_mcr_read_8_ready),
    .io_mcr_read_8_valid   (_rDataQ_io_out_valid),
    .io_mcr_read_8_bits    (_rDataQ_io_out_bits),
    .io_mcr_write_0_valid  (_crFile_io_mcr_write_0_valid),
    .io_mcr_write_0_bits   (_crFile_io_mcr_write_0_bits),
    .io_mcr_write_1_valid  (_crFile_io_mcr_write_1_valid),
    .io_mcr_write_1_bits   (_crFile_io_mcr_write_1_bits),
    .io_mcr_write_2_ready  (_wAddrQ_io_enq_ready),
    .io_mcr_write_2_valid  (_crFile_io_mcr_write_2_valid),
    .io_mcr_write_2_bits   (_crFile_io_mcr_write_2_bits),
    .io_mcr_write_3_ready  (_reqArb_io_in_1_ready),
    .io_mcr_write_3_valid  (_crFile_io_mcr_write_3_valid),
    .io_mcr_write_4_ready  (_wDataQ_io_in_ready),
    .io_mcr_write_4_valid  (_crFile_io_mcr_write_4_valid),
    .io_mcr_write_4_bits   (_crFile_io_mcr_write_4_bits),
    .io_mcr_write_5_valid  (_crFile_io_mcr_write_5_valid),
    .io_mcr_write_6_valid  (_crFile_io_mcr_write_6_valid),
    .io_mcr_write_6_bits   (_crFile_io_mcr_write_6_bits),
    .io_mcr_write_7_ready  (_rAddrQ_io_enq_ready),
    .io_mcr_write_7_valid  (_crFile_io_mcr_write_7_valid),
    .io_mcr_write_7_bits   (_crFile_io_mcr_write_7_bits),
    .io_mcr_write_8_valid  (_crFile_io_mcr_write_8_valid)
  );
endmodule
module LoadMemAddressReference(
  input         clock,
                reset,
  output        ctrl_aw_ready,
  input         ctrl_aw_valid,
  input  [24:0] ctrl_aw_bits_addr,
  input  [7:0]  ctrl_aw_bits_len,
  input  [2:0]  ctrl_aw_bits_size,
  input  [1:0]  ctrl_aw_bits_burst,
  input         ctrl_aw_bits_lock,
  input  [3:0]  ctrl_aw_bits_cache,
  input  [2:0]  ctrl_aw_bits_prot,
  input  [3:0]  ctrl_aw_bits_qos,
                ctrl_aw_bits_region,
  input  [11:0] ctrl_aw_bits_id,
  input         ctrl_aw_bits_user,
  output        ctrl_w_ready,
  input         ctrl_w_valid,
  input  [31:0] ctrl_w_bits_data,
  input         ctrl_w_bits_last,
  input  [11:0] ctrl_w_bits_id,
  input  [3:0]  ctrl_w_bits_strb,
  input         ctrl_w_bits_user,
                ctrl_b_ready,
  output        ctrl_b_valid,
  output [1:0]  ctrl_b_bits_resp,
  output [11:0] ctrl_b_bits_id,
  output        ctrl_b_bits_user,
                ctrl_ar_ready,
  input         ctrl_ar_valid,
  input  [24:0] ctrl_ar_bits_addr,
  input  [7:0]  ctrl_ar_bits_len,
  input  [2:0]  ctrl_ar_bits_size,
  input  [1:0]  ctrl_ar_bits_burst,
  input         ctrl_ar_bits_lock,
  input  [3:0]  ctrl_ar_bits_cache,
  input  [2:0]  ctrl_ar_bits_prot,
  input  [3:0]  ctrl_ar_bits_qos,
                ctrl_ar_bits_region,
  input  [11:0] ctrl_ar_bits_id,
  input         ctrl_ar_bits_user,
                ctrl_r_ready,
  output        ctrl_r_valid,
  output [1:0]  ctrl_r_bits_resp,
  output [31:0] ctrl_r_bits_data,
  output        ctrl_r_bits_last,
  output [11:0] ctrl_r_bits_id,
  output        ctrl_r_bits_user,
  input         mem_aw_ready,
  output        mem_aw_valid,
                mem_aw_bits_id,
  output [34:0] mem_aw_bits_addr,
  output [7:0]  mem_aw_bits_len,
  output [2:0]  mem_aw_bits_size,
  output [1:0]  mem_aw_bits_burst,
  output        mem_aw_bits_lock,
  output [3:0]  mem_aw_bits_cache,
  output [2:0]  mem_aw_bits_prot,
  output [3:0]  mem_aw_bits_qos,
  input         mem_w_ready,
  output        mem_w_valid,
  output [63:0] mem_w_bits_data,
  output [7:0]  mem_w_bits_strb,
  output        mem_w_bits_last,
                mem_b_ready,
  input         mem_b_valid,
                mem_b_bits_id,
  input  [1:0]  mem_b_bits_resp,
  input         mem_ar_ready,
  output        mem_ar_valid,
                mem_ar_bits_id,
  output [34:0] mem_ar_bits_addr,
  output [7:0]  mem_ar_bits_len,
  output [2:0]  mem_ar_bits_size,
  output [1:0]  mem_ar_bits_burst,
  output        mem_ar_bits_lock,
  output [3:0]  mem_ar_bits_cache,
  output [2:0]  mem_ar_bits_prot,
  output [3:0]  mem_ar_bits_qos,
  output        mem_r_ready,
  input         mem_r_valid,
                mem_r_bits_id,
  input  [63:0] mem_r_bits_data,
  input  [1:0]  mem_r_bits_resp,
  input         mem_r_bits_last
);
  LoadMemWidget LoadMemWidget_0 (
    .clock                                (clock),
    .reset                                (reset),
    .auto_to_host_memory_out_aw_ready     (mem_aw_ready),
    .auto_to_host_memory_out_aw_valid     (mem_aw_valid),
    .auto_to_host_memory_out_aw_bits_addr (mem_aw_bits_addr),
    .auto_to_host_memory_out_aw_bits_len  (mem_aw_bits_len),
    .auto_to_host_memory_out_w_ready      (mem_w_ready),
    .auto_to_host_memory_out_w_valid      (mem_w_valid),
    .auto_to_host_memory_out_w_bits_data  (mem_w_bits_data),
    .auto_to_host_memory_out_w_bits_last  (mem_w_bits_last),
    .auto_to_host_memory_out_b_ready      (mem_b_ready),
    .auto_to_host_memory_out_b_valid      (mem_b_valid),
    .auto_to_host_memory_out_ar_ready     (mem_ar_ready),
    .auto_to_host_memory_out_ar_valid     (mem_ar_valid),
    .auto_to_host_memory_out_ar_bits_addr (mem_ar_bits_addr),
    .auto_to_host_memory_out_r_ready      (mem_r_ready),
    .auto_to_host_memory_out_r_valid      (mem_r_valid),
    .auto_to_host_memory_out_r_bits_data  (mem_r_bits_data),
    .io_ctrl_aw_ready                     (ctrl_aw_ready),
    .io_ctrl_aw_valid                     (ctrl_aw_valid),
    .io_ctrl_aw_bits_addr                 (ctrl_aw_bits_addr),
    .io_ctrl_aw_bits_len                  (ctrl_aw_bits_len),
    .io_ctrl_aw_bits_id                   (ctrl_aw_bits_id),
    .io_ctrl_w_ready                      (ctrl_w_ready),
    .io_ctrl_w_valid                      (ctrl_w_valid),
    .io_ctrl_w_bits_data                  (ctrl_w_bits_data),
    .io_ctrl_b_ready                      (ctrl_b_ready),
    .io_ctrl_b_valid                      (ctrl_b_valid),
    .io_ctrl_b_bits_id                    (ctrl_b_bits_id),
    .io_ctrl_ar_ready                     (ctrl_ar_ready),
    .io_ctrl_ar_valid                     (ctrl_ar_valid),
    .io_ctrl_ar_bits_addr                 (ctrl_ar_bits_addr),
    .io_ctrl_ar_bits_len                  (ctrl_ar_bits_len),
    .io_ctrl_ar_bits_id                   (ctrl_ar_bits_id),
    .io_ctrl_r_ready                      (ctrl_r_ready),
    .io_ctrl_r_valid                      (ctrl_r_valid),
    .io_ctrl_r_bits_data                  (ctrl_r_bits_data),
    .io_ctrl_r_bits_id                    (ctrl_r_bits_id)
  );
  assign ctrl_b_bits_resp = 2'h0;
  assign ctrl_b_bits_user = 1'h0;
  assign ctrl_r_bits_resp = 2'h0;
  assign ctrl_r_bits_last = 1'h1;
  assign ctrl_r_bits_user = 1'h0;
  assign mem_aw_bits_id = 1'h0;
  assign mem_aw_bits_size = 3'h3;
  assign mem_aw_bits_burst = 2'h1;
  assign mem_aw_bits_lock = 1'h0;
  assign mem_aw_bits_cache = 4'h0;
  assign mem_aw_bits_prot = 3'h0;
  assign mem_aw_bits_qos = 4'h0;
  assign mem_w_bits_strb = 8'hFF;
  assign mem_ar_bits_id = 1'h0;
  assign mem_ar_bits_len = 8'h0;
  assign mem_ar_bits_size = 3'h3;
  assign mem_ar_bits_burst = 2'h1;
  assign mem_ar_bits_lock = 1'h0;
  assign mem_ar_bits_cache = 4'h0;
  assign mem_ar_bits_prot = 3'h0;
  assign mem_ar_bits_qos = 4'h0;
endmodule
