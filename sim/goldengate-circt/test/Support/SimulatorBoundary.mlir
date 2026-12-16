module {
  firrtl.circuit "SimulatorBoundary" {
    firrtl.module @SimulatorBoundary(in %clock: !firrtl.clock, in %reset: !firrtl.uint<1>, in %data: !firrtl.uint<8>, out %result: !firrtl.uint<8>) {
      %zero = firrtl.constant 0 : !firrtl.uint<8>
      %state = firrtl.regreset %clock, %reset, %zero : !firrtl.clock, !firrtl.uint<1>, !firrtl.uint<8>, !firrtl.uint<8>
      firrtl.strictconnect %state, %data : !firrtl.uint<8>
      firrtl.strictconnect %result, %state : !firrtl.uint<8>
    }
  }
}
