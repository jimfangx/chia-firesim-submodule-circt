# FPGA-managed global control routing

`goldengate-fpga-managed-control-routing` constructs a complete router, real
stream engine and fabric, and two register-only widget banks. It checks exact
allocated full Nasti connections, original module preservation, literal
constructor/clock/channel annotation preservation, and explicit partial routes.
Sixteen rejection cases check atomic attachment and read-only validation,
including changed clocks, duplicate live wrappers and an additional live router.

Both complete and partial fixtures are serialized and parsed before revalidating
the router, its wrapper and the stream-engine binding. The parser's empty module
`parameters` array is equivalent to the builder's absent array; nonempty
parameters, other attributes and complete SSA definitions still participate in
equivalence checks. Validation must leave the parsed input unchanged.

The separate retained production replay uses actual Print and engine banks and
preserves every original module. Ten remaining production banks are explicit
unbound ports. Neither that selected replay nor the register-only fixture proves
complete platform integration or behavior of other production bridges.
