FIRRTL version 1.2.0
circuit Top :
  module Worker :
    input clock : Clock
    input data : UInt<8>
    output out : UInt<8>
    reg state : UInt<8>, clock
    state <= mux(bits(data, 7, 7), UInt<8>(0), bits(add(state, bits(data, 6, 0)), 7, 0))
    out <= bits(add(state, bits(data, 6, 0)), 7, 0)
  module Top :
    input hostClock : Clock
    input hostReset : UInt<1>
    input w0_clock : Clock
    input w0_data : UInt<8>
    output w0_out : UInt<8>
    input w1_clock : Clock
    input w1_data : UInt<8>
    output w1_out : UInt<8>
    inst w0_ of Worker
    inst w1_ of Worker
    w0_.clock <= w0_clock
    w0_.data <= w0_data
    w0_out <= w0_.out
    w1_.clock <= w1_clock
    w1_.data <= w1_data
    w1_out <= w1_.out
