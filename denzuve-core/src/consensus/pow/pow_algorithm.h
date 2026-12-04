// Denzuve parameter adapter for the shared PoW transition arithmetic.
// Historical include path and namespace remain compatible.
#ifndef XNUVA_CONSENSUS_POW_ALGORITHM_H
#define XNUVA_CONSENSUS_POW_ALGORITHM_H

#include <consensus/params.h>
#include <consensus/pow/transition.h>
#include <cstdint>
#include <optional>

namespace xnuva::consensus_pow {
using xnuva::consensus_pow::PoWAlgorithm;
inline std::optional<PoWAlgorithm> SelectPoWAlgorithm(
    int height, const Consensus::Params& params) noexcept
{
    return xnuva::consensus_pow::SelectPoWAlgorithm(
        height, params.randomx_activation_height, params.randomx_seed_epoch_length);
}
inline std::optional<std::int64_t> RandomXSeedHeight(
    int height, const Consensus::Params& params) noexcept
{
    return xnuva::consensus_pow::RandomXSeedHeight(
        height, params.randomx_activation_height, params.randomx_seed_epoch_length);
}
} // namespace xnuva::consensus_pow

// Transitional source compatibility until all consumers are audited.
namespace taox { namespace consensus = ::xnuva::consensus_pow; }

#endif
