// TAO Revival subsidy adapter for Bitcoin Core 31.1.
// UNTESTED / DO NOT RELEASE.
#ifndef DENZUVE_SUBSIDY_H
#define DENZUVE_SUBSIDY_H

#include <consensus/amount.h>

namespace Consensus { struct Params; }

namespace denzuve::monetary {
CAmount GetBlockSubsidy(int height, const Consensus::Params& params);
} // namespace denzuve::monetary

// Transitional source compatibility until all consumers are audited.
namespace tao { using denzuve::monetary::GetBlockSubsidy; }

#endif // DENZUVE_SUBSIDY_H
