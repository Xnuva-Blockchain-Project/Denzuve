// Denzuve parameter adapter for the shared PoW transition arithmetic.
// Historical include path and namespace remain compatible.
#ifndef TAOX_CONSENSUS_POW_ALGORITHM_H
#define TAOX_CONSENSUS_POW_ALGORITHM_H

#include <consensus/params.h>
#include <consensus/pow/transition.h>
#include <cstdint>
#include <optional>

namespace taox::consensus {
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
} // namespace taox::consensus

#endif
