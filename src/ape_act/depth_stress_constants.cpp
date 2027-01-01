// The depth-stress constants struct itself (ADR-0006).
//
// Initialised with the shipped defaults (kDefaultConstants), so the built ape.act is the
// patcher's template: the patcher copies it, finds this struct at the offset
// the manifest records, and overwrites the fields.
//
// It must stay a non-const object in .data. A const one could land in .rdata
// and, worse, be constant-folded into the code that reads it, so the
// patcher's bytes would never be seen. read_deployed() reads it through a
// volatile pointer for the same reason.

#include "ape_act/depth_stress_constants.hpp"

#include "ape_act/deployed.hpp"

namespace ape {
namespace depth_stress {

Constants g_constants = kDefaultConstants;

Extras g_extras = kDefaultExtras;

Constants read_deployed_constants() { return read_deployed(g_constants); }
Extras read_deployed_extras() { return read_deployed(g_extras); }

}  // namespace depth_stress
}  // namespace ape
