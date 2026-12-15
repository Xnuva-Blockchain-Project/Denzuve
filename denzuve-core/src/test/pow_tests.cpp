// Copyright (c) 2015-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chain.h>
#include <chainparams.h>
#include <pow.h>
#include <consensus/pow/pow_algorithm.h>
#include <test/util/random.h>
#include <test/util/common.h>
#include <test/util/setup_common.h>
#include <util/chaintype.h>

#include <stdexcept>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(pow_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(denzuve_historical_anchor_parameters)
{
    const auto main = CChainParams::Main();
    const auto regtest = CChainParams::RegTest({});
    constexpr uint256 anchor{"7e235df054e299f729ef32e136fe0acc198aa792422fd24bc0309ecbc4847c88"};
    constexpr uint256 work{"00000000000000000000000000000000000000000000000000000001956a8c3d"};
    BOOST_CHECK(main->GetConsensus().nMinimumChainWork == work);
    BOOST_CHECK(main->GetConsensus().defaultAssumeValid.IsNull());
    BOOST_CHECK_EQUAL(main->GetConsensus().randomx_activation_height, 6000);
    BOOST_CHECK(main->CheckHistoricalAnchor(636, anchor));
    BOOST_CHECK(!main->CheckHistoricalAnchor(636, uint256{}));
    BOOST_CHECK(main->CheckHistoricalAnchor(635, uint256{}));
    BOOST_CHECK(main->CheckHistoricalAnchor(637, uint256{}));
    BOOST_CHECK(regtest->CheckHistoricalAnchor(636, uint256{}));
    BOOST_CHECK(regtest->GetConsensus().nMinimumChainWork.IsNull());
}

/* Test calculation of next difficulty target with no constraints applying */
BOOST_AUTO_TEST_CASE(get_next_work)
{
    const auto chainParams = CreateChainParams(*m_node.args, ChainType::MAIN);
    int64_t nLastRetargetTime = 1261130161; // Block #30240
    CBlockIndex pindexLast;
    pindexLast.nHeight = 32255;
    pindexLast.nTime = 1262152739;  // Block #32255
    pindexLast.nBits = 0x1d00ffff;

    // Here (and below): expected_nbits is calculated in
    // CalculateNextWorkRequired(); redoing the calculation here would be just
    // reimplementing the same code that is written in pow.cpp. Rather than
    // copy that code, we just hardcode the expected result.
    unsigned int expected_nbits = 0x1d03fffcU;
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), expected_nbits);
    BOOST_CHECK(PermittedDifficultyTransition(chainParams->GetConsensus(), pindexLast.nHeight+1, pindexLast.nBits, expected_nbits));
}

/* Test the constraint on the upper bound for next work */
BOOST_AUTO_TEST_CASE(get_next_work_pow_limit)
{
    const auto chainParams = CreateChainParams(*m_node.args, ChainType::MAIN);
    int64_t nLastRetargetTime = 1231006505; // Block #0
    CBlockIndex pindexLast;
    pindexLast.nHeight = 2015;
    pindexLast.nTime = 1233061996;  // Block #2015
    pindexLast.nBits = 0x1d00ffff;
    unsigned int expected_nbits = 0x1d03fffcU;
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), expected_nbits);
    BOOST_CHECK(PermittedDifficultyTransition(chainParams->GetConsensus(), pindexLast.nHeight+1, pindexLast.nBits, expected_nbits));
}

/* Test the constraint on the lower bound for actual time taken */
BOOST_AUTO_TEST_CASE(get_next_work_lower_limit_actual)
{
    const auto chainParams = CreateChainParams(*m_node.args, ChainType::MAIN);
    int64_t nLastRetargetTime = 1279297670; // One second before the last block
    CBlockIndex pindexLast;
    pindexLast.nHeight = 68543;
    pindexLast.nTime = 1279297671;  // Block #68543
    pindexLast.nBits = 0x1c05a3f4;
    unsigned int expected_nbits = 0x1c0168fdU;
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), expected_nbits);
    BOOST_CHECK(PermittedDifficultyTransition(chainParams->GetConsensus(), pindexLast.nHeight+1, pindexLast.nBits, expected_nbits));
    // Test that reducing nbits further would not be a PermittedDifficultyTransition.
    unsigned int invalid_nbits = expected_nbits-1;
    BOOST_CHECK(!PermittedDifficultyTransition(chainParams->GetConsensus(), pindexLast.nHeight+1, pindexLast.nBits, invalid_nbits));
}

/* Test the constraint on the upper bound for actual time taken */
BOOST_AUTO_TEST_CASE(get_next_work_upper_limit_actual)
{
    const auto chainParams = CreateChainParams(*m_node.args, ChainType::MAIN);
    int64_t nLastRetargetTime = 1263163443; // NOTE: Not an actual block time
    CBlockIndex pindexLast;
    pindexLast.nHeight = 46367;
    pindexLast.nTime = 1269211443;  // Block #46367
    pindexLast.nBits = 0x1c387f6f;
    unsigned int expected_nbits = 0x1d00e1fdU;
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), expected_nbits);
    BOOST_CHECK(PermittedDifficultyTransition(chainParams->GetConsensus(), pindexLast.nHeight+1, pindexLast.nBits, expected_nbits));
    // Test that increasing nbits further would not be a PermittedDifficultyTransition.
    unsigned int invalid_nbits = expected_nbits+1;
    BOOST_CHECK(!PermittedDifficultyTransition(chainParams->GetConsensus(), pindexLast.nHeight+1, pindexLast.nBits, invalid_nbits));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_negative_target)
{
    const auto consensus = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    nBits = UintToArith256(consensus.powLimit).GetCompact(true);
    hash = uint256{1};
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_overflow_target)
{
    const auto consensus = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits{~0x00800000U};
    hash = uint256{1};
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_too_easy_target)
{
    const auto consensus = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    arith_uint256 nBits_arith = UintToArith256(consensus.powLimit);
    nBits_arith *= 2;
    nBits = nBits_arith.GetCompact();
    hash = uint256{1};
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_biger_hash_than_target)
{
    const auto consensus = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    arith_uint256 hash_arith = UintToArith256(consensus.powLimit);
    nBits = hash_arith.GetCompact();
    hash_arith *= 2; // hash > nBits
    hash = ArithToUint256(hash_arith);
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_zero_target)
{
    const auto consensus = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    arith_uint256 hash_arith{0};
    nBits = hash_arith.GetCompact();
    hash = ArithToUint256(hash_arith);
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(GetBlockProofEquivalentTime_test)
{
    const auto chainParams = CreateChainParams(*m_node.args, ChainType::MAIN);
    std::vector<CBlockIndex> blocks(10000);
    for (int i = 0; i < 10000; i++) {
        blocks[i].pprev = i ? &blocks[i - 1] : nullptr;
        blocks[i].nHeight = i;
        blocks[i].nTime = 1269211443 + i * chainParams->GetConsensus().nPowTargetSpacing;
        blocks[i].nBits = 0x207fffff; /* target 0x7fffff000... */
        blocks[i].nChainWork = i ? blocks[i - 1].nChainWork + GetBlockProof(blocks[i - 1]) : arith_uint256(0);
    }

    for (int j = 0; j < 1000; j++) {
        CBlockIndex *p1 = &blocks[m_rng.randrange(10000)];
        CBlockIndex *p2 = &blocks[m_rng.randrange(10000)];
        CBlockIndex *p3 = &blocks[m_rng.randrange(10000)];

        int64_t tdiff = GetBlockProofEquivalentTime(*p1, *p2, *p3, chainParams->GetConsensus());
        BOOST_CHECK_EQUAL(tdiff, p1->GetBlockTime() - p2->GetBlockTime());
    }
}

void sanity_check_chainparams(const ArgsManager& args, ChainType chain_type)
{
    const auto chainParams = CreateChainParams(args, chain_type);
    const auto consensus = chainParams->GetConsensus();

    // hash genesis is correct
    BOOST_CHECK_EQUAL(consensus.hashGenesisBlock, chainParams->GenesisBlock().GetHash());

    // target timespan is an even multiple of spacing
    BOOST_CHECK_EQUAL(consensus.nPowTargetTimespan % consensus.nPowTargetSpacing, 0);

    // genesis nBits is positive, doesn't overflow and is lower than powLimit
    arith_uint256 pow_compact;
    bool neg, over;
    pow_compact.SetCompact(chainParams->GenesisBlock().nBits, &neg, &over);
    BOOST_CHECK(!neg && pow_compact != 0);
    BOOST_CHECK(!over);
    BOOST_CHECK(UintToArith256(consensus.powLimit) >= pow_compact);

    // check max target * 4*nPowTargetTimespan doesn't overflow -- see pow.cpp:CalculateNextWorkRequired()
    if (!consensus.fPowNoRetargeting) {
        arith_uint256 targ_max{UintToArith256(uint256{"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"})};
        targ_max /= consensus.nPowTargetTimespan*4;
        BOOST_CHECK(UintToArith256(consensus.powLimit) < targ_max);
    }
}

BOOST_AUTO_TEST_CASE(ChainParams_MAIN_sanity)
{
    sanity_check_chainparams(*m_node.args, ChainType::MAIN);
}

BOOST_AUTO_TEST_CASE(ChainParams_REGTEST_sanity)
{
    sanity_check_chainparams(*m_node.args, ChainType::REGTEST);
}

BOOST_AUTO_TEST_CASE(ChainParams_TESTNET_sanity)
{
    BOOST_CHECK_THROW(sanity_check_chainparams(*m_node.args, ChainType::TESTNET), std::runtime_error);
}

BOOST_AUTO_TEST_CASE(ChainParams_TESTNET4_sanity)
{
    BOOST_CHECK_THROW(sanity_check_chainparams(*m_node.args, ChainType::TESTNET4), std::runtime_error);
}

BOOST_AUTO_TEST_CASE(ChainParams_SIGNET_sanity)
{
    BOOST_CHECK_THROW(sanity_check_chainparams(*m_node.args, ChainType::SIGNET), std::runtime_error);
}


// Verify the actual owner-approved mainnet activation policy.
BOOST_AUTO_TEST_CASE(taox_randomx_activation_boundary)
{
    auto params = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();

    BOOST_REQUIRE_EQUAL(params.randomx_activation_height, 6000);
    BOOST_REQUIRE_EQUAL(params.randomx_seed_epoch_length, 2048);

    using xnuva::consensus_pow::PoWAlgorithm;
    using xnuva::consensus_pow::SelectPoWAlgorithm;
    using xnuva::consensus_pow::RandomXSeedHeight;

    BOOST_REQUIRE(SelectPoWAlgorithm(5999, params));
    BOOST_CHECK(*SelectPoWAlgorithm(5999, params) == PoWAlgorithm::Scrypt);

    BOOST_REQUIRE(SelectPoWAlgorithm(6000, params));
    BOOST_CHECK(*SelectPoWAlgorithm(6000, params) == PoWAlgorithm::RandomX);

    BOOST_CHECK(!RandomXSeedHeight(5999, params));

    for (int height : {6000, 6001, 8047}) {
        BOOST_REQUIRE(RandomXSeedHeight(height, params));
        BOOST_CHECK_EQUAL(*RandomXSeedHeight(height, params), 5999);
    }

    BOOST_REQUIRE(RandomXSeedHeight(8048, params));
    BOOST_CHECK_EQUAL(*RandomXSeedHeight(8048, params), 8047);

    BOOST_REQUIRE(RandomXSeedHeight(10096, params));
    BOOST_CHECK_EQUAL(*RandomXSeedHeight(10096, params), 10095);
}

BOOST_AUTO_TEST_CASE(taox_randomx_initial_difficulty)
{
    auto params = CreateChainParams(*m_node.args, ChainType::MAIN)->GetConsensus();

    BOOST_REQUIRE_EQUAL(params.randomx_activation_height, 6000);
    BOOST_REQUIRE_EQUAL(params.randomx_seed_epoch_length, 2048);

    BOOST_REQUIRE_EQUAL(params.DifficultyAdjustmentInterval(), 2);
    BOOST_CHECK(!params.fPowNoRetargeting);

    // Artificial, isolated chain indexes: no real blocks or wallet data.
    CBlockIndex blocks[5];

    for (int i = 0; i < 5; ++i) {
        blocks[i].nHeight = 5997 + i;
        blocks[i].nTime = 1800000000 + 300 * i;
        blocks[i].nBits = 0x1e01103e;
        blocks[i].pprev = i ? &blocks[i - 1] : nullptr;
    }

    CBlockHeader candidate;

    const uint32_t initial = 0x1e0fffffU;
    BOOST_REQUIRE_EQUAL(params.randomx_initial_nbits, initial);
    BOOST_CHECK_EQUAL(initial, UintToArith256(params.powLimit).GetCompact());

    // Height 5999: historical Scrypt difficulty is untouched.
    candidate.nTime = blocks[1].nTime + 300;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&blocks[1], &candidate, params), 0x1e01103eU);
    BOOST_CHECK(PermittedDifficultyTransition(params, 5999, 0x1e01103eU, 0x1e01103eU));
    BOOST_CHECK(!PermittedDifficultyTransition(params, 5999, 0x1e01103eU, initial));

    // Height 6000: exactly one reset, even if the historical target differs.
    candidate.nTime = blocks[2].nTime + 300;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&blocks[2], &candidate, params), initial);
    BOOST_CHECK(PermittedDifficultyTransition(params, 6000, 0x1e01103eU, initial));
    BOOST_CHECK(!PermittedDifficultyTransition(params, 6000, 0x1e01103eU, 0x1e01103eU));
    BOOST_CHECK(!PermittedDifficultyTransition(params, 6000, 0x1e01103eU, 0x1e100000U));

    // Height 6001: normal non-retarget block.
    blocks[3].nBits = initial;
    candidate.nTime = blocks[3].nTime + 300;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&blocks[3], &candidate, params), initial);
    BOOST_CHECK(!PermittedDifficultyTransition(params, 6001, initial, 0x1e01103eU));

    // Height 6002: normal two-block retarget, not another reset.
    blocks[4].nBits = initial;
    blocks[3].nTime = blocks[2].nTime + 150;
    blocks[4].nTime = blocks[3].nTime + 150;
    candidate.nTime = blocks[4].nTime + 300;
    arith_uint256 expected;
    expected.SetCompact(initial);
    expected /= 2;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&blocks[4], &candidate, params), expected.GetCompact());
    BOOST_CHECK(PermittedDifficultyTransition(params, 6002, initial, expected.GetCompact()));
}

BOOST_AUTO_TEST_SUITE_END()
