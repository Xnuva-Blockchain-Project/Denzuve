// SPDX-License-Identifier: MIT
#include <node/cpu_mining.h>
#include <chain.h>
#include <chain_identity_security.h>
#include <arith_uint256.h>
#include <chainparams.h>
#include <consensus/merkle.h>
#include <node/miner.h>
#include <node/context.h>
#include <net.h>
#include <common/args.h>
#include <util/time.h>
#include <pow.h>
#include <random.h>
#include <rpc/blockchain.h>
#include <script/script.h>
#include <consensus/pow/pow_algorithm.h>
#include <crypto/pow/randomx.h>
#include <util/chaintype.h>
#include <util/signalinterrupt.h>
#include <validation.h>
#include <xnuva/mining/engine.h>
#include <xnuva/resilience/controller.h>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

namespace node {
namespace {
using namespace xnuva::mining;
using namespace std::chrono_literals;
using xnuva::consensus_pow::PoWAlgorithm;
using Clock = std::chrono::steady_clock;
constexpr uint256 REGTEST_GENESIS{"3feecd2d848a559f804e7738b06cff4b9cfa64e274756854c2983918a89af1ec"};

// Mainnet manual mining is enabled unless explicitly disabled; canonical identity remains mandatory.
// Retain isolated regtest exemptions; never inherit another chain's recovery policy.
bool MiningReady(NodeContext& node, const uint256* expected_parent = nullptr)
{
    if (!node.chainman || !node.args || node.chainman->m_interrupt) return false;
    auto& chain = *node.chainman;
    if (chain.GetParams().GetChainType() == ChainType::MAIN) {
        if (!node.args->GetBoolArg("-enablemainnetmining", true)) return false;
        const auto& policy = tao::security::MAINNET_CHAIN_IDENTITY_POLICY;
        if (!tao::security::ProductionBlockCreationMayBeEnabled()) return false;
        const auto genesis_hash = uint256::FromHex(policy.genesis_hash);
        const auto block1_hash = uint256::FromHex(policy.block1_hash);
        const auto anchor_hash = uint256::FromHex(policy.buried_anchor_hash);
        const auto work = uint256::FromHex(policy.minimum_chainwork);
        if (!genesis_hash || !block1_hash || !anchor_hash || !work ||
            genesis_hash->IsNull() || block1_hash->IsNull() ||
            anchor_hash->IsNull() || work->IsNull() ||
            chain.GetConsensus().hashGenesisBlock != *genesis_hash) return false;
        // Check the connection manager before acquiring cs_main.
        if (!node.connman || !node.connman->GetNetworkActive() ||
            node.connman->GetNodeCount(ConnectionDirection::Both) == 0) return false;
        LOCK(cs_main);
        const auto* tip = chain.ActiveChain().Tip();
        namespace resilience = xnuva::resilience;
        resilience::Snapshot live;
        live.connected = true;
        live.loading = chain.m_blockman.LoadingBlocks();
        live.scripts_valid = tip && tip->phashBlock && tip->IsValid(BLOCK_VALID_SCRIPTS);
        live.active_tip_is_best_header = tip && tip == chain.m_best_header;
        live.fresh_tip = tip && tip->GetBlockTime() >= GetTime() - 2 * 60 * 60;
        live.template_matches_current_parent = tip && tip->phashBlock &&
            (!expected_parent || tip->GetBlockHash() == *expected_parent);
        if (live.loading || !live.scripts_valid || !live.active_tip_is_best_header ||
            !live.fresh_tip || !live.template_matches_current_parent) return false;
        live.initial_download = chain.IsInitialBlockDownload();
        if (live.initial_download) return false;
        if (tip->nHeight < policy.buried_anchor_height) return false;
        const auto* genesis = tip->GetAncestor(0);
        const auto* block1 = tip->GetAncestor(1);
        const auto* anchor = tip->GetAncestor(policy.buried_anchor_height);
        live.chain_identity_valid = genesis && genesis->phashBlock &&
            genesis->GetBlockHash() == *genesis_hash &&
            block1 && block1->phashBlock && block1->GetBlockHash() == *block1_hash &&
            anchor && anchor->phashBlock && anchor->GetBlockHash() == *anchor_hash &&
            anchor->nChainWork >= UintToArith256(*work) &&
            tip->nChainWork >= UintToArith256(*work);
        return resilience::decide(resilience::Intent::mine, live) ==
            resilience::Decision::mine_normal;
    }
    if (chain.GetParams().GetChainType() != ChainType::REGTEST ||
        chain.GetConsensus().hashGenesisBlock != REGTEST_GENESIS) return false;
    LOCK(cs_main);
    const auto* tip = chain.ActiveChain().Tip();
    namespace resilience = xnuva::resilience;
    resilience::Snapshot snapshot;
    // This adapter is exclusively a local regtest fixture. These three
    // fields represent the fixture exemption from live-network connectivity,
    // wall-clock freshness and IBD requirements, NOT observed peer evidence.
    // Never reuse this projection on a public network.
    snapshot.connected = true;
    snapshot.fresh_tip = true;
    snapshot.initial_download = false;
    snapshot.chain_identity_valid = true; // exact regtest identity above
    snapshot.loading = chain.m_blockman.LoadingBlocks();
    // ConnectBlock deliberately skips scripts for the unspendable genesis.
    // Accept only the exact connected regtest genesis at height zero, with
    // native transaction validity and a matching UTXO best-block marker.
    // Every post-genesis parent still requires full script validity.
    const bool connected_genesis = tip && tip->phashBlock &&
        tip->nHeight == 0 && tip->pprev == nullptr &&
        tip->GetBlockHash() == REGTEST_GENESIS &&
        tip->IsValid(BLOCK_VALID_TRANSACTIONS) &&
        chain.ActiveChainstate().CoinsTip().GetBestBlock() == REGTEST_GENESIS;
    snapshot.scripts_valid = tip && tip->phashBlock &&
        (tip->IsValid(BLOCK_VALID_SCRIPTS) || connected_genesis);
    snapshot.active_tip_is_best_header = tip && tip == chain.m_best_header;
    snapshot.template_matches_current_parent = tip && tip->phashBlock &&
        (!expected_parent || tip->GetBlockHash() == *expected_parent);
    // No recovery permission and no assertion of peer corroboration.
    return resilience::decide(resilience::Intent::mine, snapshot) ==
        resilience::Decision::mine_normal;
}

struct Candidate final : Work {
    CBlock block;
    std::optional<uint256> seed;
    Clock::time_point created;
};

class NativeAdapter final : public Adapter {
    ChainstateManager& chain;
    NodeContext& context;
    CScript reward;
    unsigned threads;
    std::shared_ptr<const Candidate> current;
    std::optional<uint256> dataset_seed;
    std::unique_ptr<xnuva::pow::RandomXFullHasher> dataset;
    std::atomic<CAmount> accepted_coinbase_value{0};
public:
    NativeAdapter(NodeContext& node, const CScript& script, unsigned count)
        : chain(*node.chainman), context(node),
          reward(script), threads(count) {}

    CAmount rewards() const { return accepted_coinbase_value.load(); }

    std::shared_ptr<const Work> acquire(std::optional<std::string> exhausted, std::stop_token stop) override
    {
        if (stop.stop_requested() || !MiningReady(context)) return {};
        {
            LOCK(cs_main);
            auto* tip=chain.ActiveChain().Tip();
            if (!tip) return {};
            if (current && current->block.hashPrevBlock==tip->GetBlockHash() &&
                (!exhausted || *exhausted!=current->id) && Clock::now()-current->created<10s)
                return current;
        }
        current.reset();
        BlockAssembler::Options options;
        options.coinbase_output_script=reward;
        options.include_dummy_extranonce=true;
        options.has_mining_peer = [node = &context] {
            return node->connman && node->connman->GetNetworkActive() &&
                node->connman->GetNodeCount(ConnectionDirection::Both) > 0;
        };
        ApplyArgsManOptions(*context.args,options);
        std::unique_ptr<CBlockTemplate> t;
        try {
            t=BlockAssembler{chain.ActiveChainstate(),context.mempool.get(),options}.CreateNewBlock();
        } catch (const MiningReadinessUnavailable&) {
            return {}; // transient readiness loss; genuine errors still fault
        }
        if (!t || stop.stop_requested() || chain.m_interrupt) return {};
        auto next=std::make_shared<Candidate>();
        next->block=t->block;
        {
            LOCK(cs_main);
            auto* tip=chain.ActiveChain().Tip();
            if (!tip || tip->GetBlockHash()!=next->block.hashPrevBlock) return {};
            auto algorithm=xnuva::consensus_pow::SelectPoWAlgorithm(tip->nHeight+1,chain.GetConsensus());
            if (!algorithm) throw std::runtime_error("invalid mining algorithm");
            next->algorithm=*algorithm==PoWAlgorithm::RandomX?"RandomX V2":"Scrypt";
            if (*algorithm==PoWAlgorithm::RandomX) {
                auto height=xnuva::consensus_pow::RandomXSeedHeight(tip->nHeight+1,chain.GetConsensus());
                if (!height || *height>tip->nHeight) throw std::runtime_error("invalid seed height");
                auto* seed=tip->GetAncestor(static_cast<int>(*height));
                if (!seed || !seed->phashBlock || !seed->IsValid(BLOCK_VALID_TREE)) throw std::runtime_error("invalid seed ancestor");
                next->seed=seed->GetBlockHash();
            }
        }
        // Change the coinbase extranonce for every new nonce search space.
        auto random=GetRandHash();
        CMutableTransaction coinbase{*next->block.vtx.at(0)};
        coinbase.vin.at(0).scriptSig << std::vector<unsigned char>(random.begin(),random.end());
        next->block.vtx[0]=MakeTransactionRef(std::move(coinbase));
        next->block.hashMerkleRoot=BlockMerkleRoot(next->block);
        next->block.nNonce=0;
        next->block.fChecked=false;
        next->block.m_checked_merkle_root=false;
        next->block.m_checked_witness_commitment=false;
        next->id=next->block.GetHash().GetHex();
        if (next->seed!=dataset_seed) {
            dataset.reset();
            dataset_seed.reset();
            if (next->seed) {
                const std::span<const unsigned char> bytes{next->seed->data(),next->seed->size()};
                try {
                    dataset=std::make_unique<xnuva::pow::RandomXFullHasher>(std::as_bytes(bytes),threads,stop);
                } catch (const xnuva::pow::MiningPreparationCancelled&) {
                    if (stop.stop_requested()) return {};
                    throw;
                }
                dataset_seed=next->seed;
            }
        }
        // Preparation can take time. Re-evaluate readiness against the exact parent.
        if (stop.stop_requested() || !MiningReady(context, &next->block.hashPrevBlock)) return {};
        next->created=Clock::now();
        current=next;
        return next;
    }

    bool hash(const Work& work,std::uint32_t nonce,unsigned worker,std::stop_token stop) override
    {
        if (stop.stop_requested() || chain.m_interrupt) return false;
        const auto& job=static_cast<const Candidate&>(work);
        CBlockHeader header=static_cast<const CBlockHeader&>(job.block);
        header.nNonce=nonce;
        auto proof=job.seed?dataset->HashHeaderForWorker(worker,header):header.GetPoWHash();
        return CheckProofOfWork(proof,header.nBits,chain.GetConsensus());
    }

    Submission submit(const Work& work,std::uint32_t nonce,std::stop_token stop) override
    {
        const auto& job=static_cast<const Candidate&>(work);
        CBlock block=job.block;
        block.nNonce=nonce;
        if (stop.stop_requested() || !MiningReady(context, &block.hashPrevBlock)) return Submission::stale;
        {
            LOCK(cs_main);
            auto* tip=chain.ActiveChain().Tip();
            if (!tip || tip->GetBlockHash()!=block.hashPrevBlock) return Submission::stale;
        }
        auto proof=job.seed?xnuva::pow::RandomXHeaderHashV2(block,*job.seed):block.GetPoWHash();
        if (!CheckProofOfWork(proof,block.nBits,chain.GetConsensus()))
            throw std::runtime_error("local proof mismatch");
        if (stop.stop_requested() || !MiningReady(context, &block.hashPrevBlock)) return Submission::stale;
        const auto id=block.GetHash();
        const CAmount coinbase_value=block.vtx.at(0)->GetValueOut();
        {
            LOCK(cs_main);
            const auto* tip = chain.ActiveChain().Tip();
            if (!tip || tip->GetBlockHash() != block.hashPrevBlock) return Submission::stale;
        }
        // The local proof was independently checked above. The existing
        // ProcessNewBlock path still performs contextual consensus validation.
        if (!chain.ProcessNewBlock(std::make_shared<const CBlock>(std::move(block)),
                                   /*force_processing=*/true, /*min_pow_checked=*/true, nullptr))
            return Submission::rejected;
        LOCK(cs_main);
        auto* tip=chain.ActiveChain().Tip();
        if (!tip || tip->GetBlockHash()!=id) return Submission::stale;
        accepted_coinbase_value.fetch_add(coinbase_value);
        return Submission::accepted;
    }
};
}

bool CpuMiningReady(NodeContext& node) { return MiningReady(node); }

std::optional<CpuMiningNetworkStatus> GetCpuMiningNetworkStatus(NodeContext& node)
{
    if (!node.chainman) return std::nullopt;
    TRY_LOCK(cs_main, lock);
    if (!lock) return std::nullopt;
    const auto* tip=node.chainman->ActiveChain().Tip();
    if (!tip) return std::nullopt;
    return CpuMiningNetworkStatus{tip->nHeight, GetDifficulty(*tip),
        GetBlockSubsidy(tip->nHeight+1,node.chainman->GetConsensus())};
}

struct CpuMiningSession::Impl {
    std::shared_ptr<NativeAdapter> adapter;
    Engine engine;
    std::jthread stopper;
    std::atomic<bool> stopping{false};
    std::atomic<bool> finished{false};
};

CpuMiningSession::CpuMiningSession(NodeContext& node,const CScript& reward,unsigned threads)
    : m_impl(std::make_unique<Impl>())
{
    if (!MiningReady(node) || reward.empty() || threads<1 || threads>16)
        throw std::runtime_error("CPU mining requires a qualified network, ready node and reward destination");
    m_impl->adapter=std::make_shared<NativeAdapter>(node,reward,threads);
    m_impl->engine.start(m_impl->adapter,{threads,32,250ms});
}
CpuMiningSession::~CpuMiningSession()
{
    if (m_impl->stopper.joinable()) m_impl->stopper.join();
    else m_impl->engine.stop();
}
void CpuMiningSession::requestStop()
{
    if (m_impl->stopping.exchange(true)) return;
    auto* p=m_impl.get();
    try {
        p->stopper=std::jthread([p]{
            p->engine.stop();
            p->finished.store(true);
        });
    } catch (...) {
        p->stopping.store(false);
        throw;
    }
}
CpuMiningStatus CpuMiningSession::status() const
{
    auto s=m_impl->engine.status();
    CpuMiningStatus result;
    switch(s.state) {
        case State::stopped: result.state="Stopped"; break;
        case State::starting: result.state="Preparing"; break;
        case State::waiting: result.state="Waiting"; break;
        case State::hashing: result.state="Mining"; break;
        case State::faulted: result.state="Mining error"; break;
    }
    result.algorithm=s.algorithm;
    result.hashes=s.hashes;
    result.accepted=s.accepted;
    result.rejected=s.rejected;
    result.stale=s.stale;
    result.accepted_coinbase_value=m_impl->adapter->rewards();
    result.hashes_per_second=s.hashes_per_second;
    result.stopping=m_impl->stopping.load();
    result.finished=m_impl->finished.load() || s.state==State::faulted;
    return result;
}
}
