// SPDX-License-Identifier: MIT
// Disposable native coins-view candidate; no protected output is mined or funded.
#include <node/profundus_adapter.h>
#include <node/miner.h>
#include <txmempool.h>
#include <wallet_keys.hpp>
#include <coins.h>
#include <consensus/consensus.h>
#include <consensus/validation.h>
#include <primitives/transaction.h>
#include <test/util/setup_common.h>
#include <validation.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <array>

BOOST_FIXTURE_TEST_SUITE(profundus_adapter_tests, RegTestingSetup)
BOOST_AUTO_TEST_CASE(denzuve_native_coins_view)
{
    using namespace profundus;
    using R=validation::Result;
    using D=core_adapter::CandidateDisposition;
    struct Secret {
        std::array<std::uint8_t,32> bytes{};
        ~Secret(){OPENSSL_cleanse(bytes.data(),bytes.size());}
    } secret;
    BOOST_REQUIRE(RAND_priv_bytes(secret.bytes.data(),32)==1);
    const auto genesis=m_node.chainman->GetConsensus().hashGenesisBlock;
    BOOST_REQUIRE_EQUAL(genesis.GetHex(),"3feecd2d848a559f804e7738b06cff4b9cfa64e274756854c2983918a89af1ec");
    // The native adapter uses uint256 internal byte order. The earlier
    // standalone fixture used display-order hex; neither selects a production wire format.
    tx::Digest chain{},raw{};
    std::copy(genesis.begin(),genesis.end(),chain.begin());
    const auto pair=profundus::wallet::generate(chain,secret.bytes);
    BOOST_REQUIRE(pair.has_value());
    std::array<std::uint8_t,34> fixture{};
    fixture[0]=validation::FIXTURE_MARKER; fixture[1]=32;
    std::copy(pair->public_pair.commitment.begin(),pair->public_pair.commitment.end(),fixture.begin()+2);
    uint256 txid{};
    txid.begin()[0]=9;
    std::copy(txid.begin(),txid.end(),raw.begin());
    const COutPoint point(Txid::FromUint256(txid),0);
    CCoinsView base;
    CCoinsViewCache coins(&base);
    coins.AddCoin(point,Coin{CTxOut{1000,CScript(fixture.begin(),fixture.end())},1,false},false);
    CMutableTransaction spend;
    spend.version=2;
    spend.vin.emplace_back(point);
    spend.vin[0].nSequence=1;
    const std::array<std::uint8_t,1> script{0x51};
    spend.vout.emplace_back(900,CScript(script.begin(),script.end()));
    const std::array inputs{tx::Prevout{raw,0,1000,fixture,1}};
    const std::array outputs{tx::Output{900,script}};
    tx::Digest digest{},bound{};
    BOOST_REQUIRE(tx::transaction_commitment(chain,2,inputs,outputs,0,digest)==tx::Result::ok);
    BOOST_REQUIRE(tx::spending_commitment(digest,0,1,bound)==tx::Result::ok);
    const auto witness=profundus::wallet::sign_candidate(chain,pair->public_pair.commitment,
        bound,secret.bytes,pair->encrypted);
    BOOST_REQUIRE(witness.has_value());
    const auto parsed=tx::parse_witness(*witness);
    BOOST_REQUIRE(parsed.has_value());
    for(const auto item:{parsed->classical_key,parsed->pq_key,parsed->classical_signature,parsed->pq_signature})
        spend.vin[0].scriptWitness.stack.emplace_back(item.begin(),item.end());
    core_adapter::CandidateQueue queue(2,1);
    auto check=[&](const CMutableTransaction& item,const uint256& domain,bool active,
                   std::uint64_t limit=5) {
        return core_adapter::CheckCandidate(CTransaction(item),coins,domain,active,
            {0,5,limit},nullptr,nullptr,&queue);
    };
    BOOST_CHECK(check(spend,genesis,true).result==R::protected_inputs_valid);
    BOOST_CHECK(check(spend,genesis,false).result==R::inactive);
    BOOST_CHECK(check(spend,genesis,true,4).result==R::over_budget);
    constexpr uint256 main_genesis{"41de2a4b7018115eae4a3e7e82189b551aaf871af66929fa28a49ee852abb67e"};
    BOOST_CHECK(check(spend,main_genesis,true).result==R::invalid_signature_or_key);
    auto corrupt=spend;
    corrupt.vin[0].scriptWitness.stack[3][0]^=1;
    BOOST_CHECK(check(corrupt,genesis,true).result==R::invalid_signature_or_key);
    auto missing=spend;
    missing.vin[0].prevout.n=1;
    const auto unavailable=check(missing,genesis,true);
    BOOST_CHECK(unavailable.result==R::local_error);
    BlockValidationState state;
    BOOST_CHECK(core_adapter::TransportCandidate(unavailable.result,state)==D::defer_local);
    BOOST_CHECK(state.IsError() && !state.IsInvalid());
    core_adapter::CandidateBlockSession session(5,5);
    BOOST_CHECK(session.CheckNext(CTransaction(spend),coins,genesis,true,nullptr,nullptr,&queue).result==R::protected_inputs_valid);
    BOOST_CHECK_EQUAL(session.Used(),5U);
    BOOST_CHECK(session.CheckNext(CTransaction(spend),coins,genesis,true,nullptr,nullptr,&queue).result==R::over_budget);
    BOOST_CHECK(session.Stopped());
    BOOST_CHECK(coins.HaveCoin(point)); // the adapter never consumes the input
}
// Separate disposable witness-enabled fixture; never selects production rules.
struct DenzuveProtectedSetup : TestChain100Setup {
    DenzuveProtectedSetup()
        : TestChain100Setup(ChainType::REGTEST,
            TestOpts{.extra_args={"-acceptnonstdtxn=1"},.profundus_regtest_enforcement=true}) {}
};

BOOST_FIXTURE_TEST_CASE(connected_protected_candidate, DenzuveProtectedSetup)
{
    using namespace profundus;
    auto& manager=*m_node.chainman;
    auto& cs=manager.ActiveChainstate();
    struct Secret {
        std::array<std::uint8_t,32> bytes{};
        ~Secret(){OPENSSL_cleanse(bytes.data(),bytes.size());}
    } secret;
    BOOST_REQUIRE(RAND_priv_bytes(secret.bytes.data(),32)==1);
    const auto genesis=manager.GetConsensus().hashGenesisBlock;
    BOOST_REQUIRE_EQUAL(genesis.GetHex(),"3feecd2d848a559f804e7738b06cff4b9cfa64e274756854c2983918a89af1ec");
    BOOST_REQUIRE_EQUAL(manager.GetConsensus().SegwitHeight,0);
    tx::Digest chain{};
    std::copy(genesis.begin(),genesis.end(),chain.begin());
    const auto pair=profundus::wallet::generate(chain,secret.bytes);
    BOOST_REQUIRE(pair);
    std::array<std::uint8_t,34> program_bytes{};
    program_bytes[0]=0x52; program_bytes[1]=32;
    std::copy(pair->public_pair.commitment.begin(),pair->public_pair.commitment.end(),program_bytes.begin()+2);
    const CScript program(program_bytes.begin(),program_bytes.end());
    const auto pubkey=coinbaseKey.GetPubKey();
    const CScript destination=CScript{} << std::vector<unsigned char>(pubkey.begin(),pubkey.end()) << OP_CHECKSIG;
    const auto cb=m_coinbase_txns.front();
    const CAmount value=cb->vout[0].nValue-100000;
    BOOST_REQUIRE(value>100000);
    const auto funding=CreateValidTransaction({cb},{COutPoint(cb->GetHash(),0)},1,
        {coinbaseKey},{CTxOut{value,program}},std::nullopt,std::nullopt).first;
    const auto funded=CreateAndProcessBlock({funding},destination);
    const COutPoint point(CTransaction(funding).GetHash(),0);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        BOOST_REQUIRE(cs.CoinsTip().HaveCoin(point));
    }
    CMutableTransaction spend;
    spend.version=2;
    spend.vin.emplace_back(point);
    spend.vin[0].nSequence=1;
    spend.vout.emplace_back(value-100000,destination);
    tx::Digest raw{},digest{},bound{};
    const auto parent_hash=point.hash.ToUint256();
    std::copy(parent_hash.begin(),parent_hash.end(),raw.begin());
    const std::array inputs{tx::Prevout{raw,0,static_cast<std::uint64_t>(value),program_bytes,1}};
    const std::array outputs{tx::Output{static_cast<std::uint64_t>(value-100000),
        tx::Bytes(destination.data(),destination.size())}};
    BOOST_REQUIRE(tx::transaction_commitment(chain,2,inputs,outputs,0,digest)==tx::Result::ok);
    BOOST_REQUIRE(tx::spending_commitment(digest,0,1,bound)==tx::Result::ok);
    const auto witness=profundus::wallet::sign_candidate(chain,pair->public_pair.commitment,
        bound,secret.bytes,pair->encrypted);
    BOOST_REQUIRE(witness);
    const auto parsed=tx::parse_witness(*witness);
    BOOST_REQUIRE(parsed);
    for(const auto item:{parsed->classical_key,parsed->pq_key,parsed->classical_signature,parsed->pq_signature})
        spend.vin[0].scriptWitness.stack.emplace_back(item.begin(),item.end());
    auto corrupt=spend;
    corrupt.vin[0].scriptWitness.stack[3][0]^=1;
    const auto valid_tx=MakeTransactionRef(spend);
    const auto invalid_tx=MakeTransactionRef(corrupt);
    const COutPoint output(valid_tx->GetHash(),0);
    const auto invalid=std::make_shared<const CBlock>(CreateBlock({corrupt},destination,cs));
    const auto valid=std::make_shared<const CBlock>(CreateBlock({spend},destination,cs));
    BOOST_REQUIRE(invalid->GetHash()!=valid->GetHash());
    {
        LOCK(cs_main);
        const auto rejected=manager.ProcessTransaction(invalid_tx,false);
        BOOST_REQUIRE(rejected.m_state.IsInvalid());
        BOOST_CHECK_EQUAL(rejected.m_state.GetRejectReason(),"profundus-regtest-protected-rejected");
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        const auto preview=manager.ProcessTransaction(valid_tx,true);
        BOOST_REQUIRE_MESSAGE(preview.m_result_type==MempoolAcceptResult::ResultType::VALID,preview.m_state.ToString());
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        const auto accepted=manager.ProcessTransaction(valid_tx,false);
        BOOST_REQUIRE_MESSAGE(accepted.m_result_type==MempoolAcceptResult::ResultType::VALID,accepted.m_state.ToString());
    }
    node::BlockAssembler::Options options;
    options.coinbase_output_script=destination;
    options.include_dummy_extranonce=true;
    const auto mined_template=node::BlockAssembler(cs,m_node.mempool.get(),options).CreateNewBlock();
    BOOST_REQUIRE(mined_template);
    BOOST_REQUIRE_EQUAL(mined_template->block.vtx.size(),2U);
    BOOST_CHECK(mined_template->block.vtx[1]->GetWitnessHash()==valid_tx->GetWitnessHash());
    (void)manager.ProcessNewBlock(invalid,true,true,nullptr);
    {
        LOCK(cs_main);
        BOOST_CHECK(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        BOOST_CHECK(cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(output));
        const auto* index=manager.m_blockman.LookupBlockIndex(invalid->GetHash());
        BOOST_REQUIRE(index);
        BOOST_CHECK((index->nStatus & BLOCK_FAILED_VALID)!=0);
    }
    BOOST_REQUIRE(manager.ProcessNewBlock(valid,true,true,nullptr));
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==valid->GetHash());
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(cs.CoinsTip().HaveCoin(output));
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
    }
}


// This test uses a private in-memory chain with the production height
// predicate, without enabling the separate disposable enforcement switch.
// SegWit and Quantum Shield activate together, matching the mainnet schedule.
struct DenzuveQuantumShieldBoundarySetup : TestChain100Setup {
    DenzuveQuantumShieldBoundarySetup()
        : TestChain100Setup(ChainType::REGTEST,
            TestOpts{.extra_args={"-acceptnonstdtxn=1"},.quantumshield_activation_boundary_fixture=true}) {}
};
BOOST_FIXTURE_TEST_CASE(production_predicate_activation_boundary, DenzuveQuantumShieldBoundarySetup)
{
    using namespace profundus;
    auto& manager=*m_node.chainman;
    auto& cs=manager.ActiveChainstate();
    struct Secret {
        std::array<std::uint8_t,32> bytes{};
        ~Secret(){OPENSSL_cleanse(bytes.data(),bytes.size());}
    } secret;
    BOOST_REQUIRE(RAND_priv_bytes(secret.bytes.data(),32)==1);
    const auto genesis=manager.GetConsensus().hashGenesisBlock;
    BOOST_REQUIRE_EQUAL(genesis.GetHex(),"3feecd2d848a559f804e7738b06cff4b9cfa64e274756854c2983918a89af1ec");
    constexpr int activation_height = COINBASE_MATURITY + 1;
    BOOST_REQUIRE_EQUAL(manager.GetConsensus().SegwitHeight,activation_height);
    BOOST_REQUIRE_EQUAL(manager.GetConsensus().quantumshield_activation_height,activation_height);
    BOOST_REQUIRE(!manager.m_options.profundus_regtest_enforcement);
    {
        LOCK(cs_main);
        BOOST_REQUIRE_EQUAL(cs.m_chain.Height(),activation_height-1);
        BOOST_CHECK(!manager.GetConsensus().QuantumShieldActiveAt(cs.m_chain.Height()));
        BOOST_CHECK(manager.GetConsensus().QuantumShieldActiveAt(cs.m_chain.Height()+1));
        BOOST_CHECK(!(GetBlockScriptFlags(*cs.m_chain.Tip(),manager) & SCRIPT_VERIFY_WITNESS));
    }
    tx::Digest chain{};
    std::copy(genesis.begin(),genesis.end(),chain.begin());
    const auto pair=profundus::wallet::generate(chain,secret.bytes);
    BOOST_REQUIRE(pair);
    std::array<std::uint8_t,34> program_bytes{};
    program_bytes[0]=0x52; program_bytes[1]=32;
    std::copy(pair->public_pair.commitment.begin(),pair->public_pair.commitment.end(),program_bytes.begin()+2);
    const CScript program(program_bytes.begin(),program_bytes.end());
    const auto pubkey=coinbaseKey.GetPubKey();
    const CScript destination=CScript{} << std::vector<unsigned char>(pubkey.begin(),pubkey.end()) << OP_CHECKSIG;
    const auto cb=m_coinbase_txns.front();
    const CAmount value=cb->vout[0].nValue-100000;
    BOOST_REQUIRE(value>100000);
    const auto funding=CreateValidTransaction({cb},{COutPoint(cb->GetHash(),0)},1,
        {coinbaseKey},{CTxOut{value,program}},std::nullopt,std::nullopt).first;
    const auto funded=CreateAndProcessBlock({funding},destination);
    const COutPoint point(CTransaction(funding).GetHash(),0);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        BOOST_REQUIRE(cs.CoinsTip().HaveCoin(point));
        BOOST_REQUIRE_EQUAL(cs.m_chain.Height(),activation_height);
        BOOST_REQUIRE(manager.GetConsensus().QuantumShieldActiveAt(cs.m_chain.Height()));
        BOOST_CHECK(GetBlockScriptFlags(*cs.m_chain.Tip(),manager) & SCRIPT_VERIFY_WITNESS);
    }
    CMutableTransaction spend;
    spend.version=2;
    spend.vin.emplace_back(point);
    spend.vin[0].nSequence=1;
    spend.vout.emplace_back(value-100000,destination);
    tx::Digest raw{},digest{},bound{};
    const auto parent_hash=point.hash.ToUint256();
    std::copy(parent_hash.begin(),parent_hash.end(),raw.begin());
    const std::array inputs{tx::Prevout{raw,0,static_cast<std::uint64_t>(value),program_bytes,1}};
    const std::array outputs{tx::Output{static_cast<std::uint64_t>(value-100000),
        tx::Bytes(destination.data(),destination.size())}};
    BOOST_REQUIRE(tx::transaction_commitment(chain,2,inputs,outputs,0,digest)==tx::Result::ok);
    BOOST_REQUIRE(tx::spending_commitment(digest,0,1,bound)==tx::Result::ok);
    const auto witness=profundus::wallet::sign_candidate(chain,pair->public_pair.commitment,
        bound,secret.bytes,pair->encrypted);
    BOOST_REQUIRE(witness);
    const auto parsed=tx::parse_witness(*witness);
    BOOST_REQUIRE(parsed);
    for(const auto item:{parsed->classical_key,parsed->pq_key,parsed->classical_signature,parsed->pq_signature})
        spend.vin[0].scriptWitness.stack.emplace_back(item.begin(),item.end());
    auto corrupt=spend;
    corrupt.vin[0].scriptWitness.stack[3][0]^=1;
    const auto valid_tx=MakeTransactionRef(spend);
    const auto invalid_tx=MakeTransactionRef(corrupt);
    const COutPoint output(valid_tx->GetHash(),0);
    const auto invalid=std::make_shared<const CBlock>(CreateBlock({corrupt},destination,cs));
    const auto valid=std::make_shared<const CBlock>(CreateBlock({spend},destination,cs));
    BOOST_REQUIRE(invalid->GetHash()!=valid->GetHash());
    {
        LOCK(cs_main);
        const auto rejected=manager.ProcessTransaction(invalid_tx,false);
        BOOST_REQUIRE(rejected.m_state.IsInvalid());
        BOOST_CHECK_EQUAL(rejected.m_state.GetRejectReason(),"profundus-regtest-protected-rejected");
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        const auto preview=manager.ProcessTransaction(valid_tx,true);
        BOOST_REQUIRE_MESSAGE(preview.m_result_type==MempoolAcceptResult::ResultType::VALID,preview.m_state.ToString());
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        const auto accepted=manager.ProcessTransaction(valid_tx,false);
        BOOST_REQUIRE_MESSAGE(accepted.m_result_type==MempoolAcceptResult::ResultType::VALID,accepted.m_state.ToString());
    }
    // Verify actual block acceptance rather than ProcessNewBlock's return alone.
    (void)manager.ProcessNewBlock(invalid,true,true,nullptr);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        const auto* index=manager.m_blockman.LookupBlockIndex(invalid->GetHash());
        BOOST_REQUIRE(index);
        BOOST_CHECK((index->nStatus & BLOCK_FAILED_VALID)!=0);
        BOOST_CHECK(cs.CoinsTip().HaveCoin(point));
    }
    BOOST_REQUIRE(manager.ProcessNewBlock(valid,true,true,nullptr));
    CBlockIndex* activation_block;
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==valid->GetHash());
        BOOST_REQUIRE_EQUAL(cs.m_chain.Height(),activation_height+1);
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(cs.CoinsTip().HaveCoin(output));
        activation_block=manager.m_blockman.LookupBlockIndex(funded.GetHash());
        BOOST_REQUIRE(activation_block);
    }
    BlockValidationState state;
    BOOST_REQUIRE(cs.InvalidateBlock(state,activation_block));
    BOOST_REQUIRE(cs.ActivateBestChain(state));
    {
        LOCK(cs_main);
        BOOST_REQUIRE_EQUAL(cs.m_chain.Height(),activation_height-1);
        BOOST_CHECK(!manager.GetConsensus().QuantumShieldActiveAt(cs.m_chain.Height()));
        BOOST_CHECK(!(GetBlockScriptFlags(*cs.m_chain.Tip(),manager) & SCRIPT_VERIFY_WITNESS));
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(output));
    }
}


 // Native security delta: use mainnet-equivalent standard relay policy and the
 // real block budget, rather than the permissive laboratory fixture.
struct DenzuveScheduledSecuritySetup : TestChain100Setup {
    DenzuveScheduledSecuritySetup()
        : TestChain100Setup(ChainType::REGTEST,
            TestOpts{.extra_args={"-acceptnonstdtxn=0"},.quantumshield_activation_boundary_fixture=true}) {}
};
BOOST_FIXTURE_TEST_CASE(scheduled_security_relay_and_block_budget, DenzuveScheduledSecuritySetup)
{
    using namespace profundus;
    auto& manager=*m_node.chainman;
    auto& cs=manager.ActiveChainstate();
    constexpr auto limit=Consensus::Params::QUANTUMSHIELD_PROTECTED_INPUT_LIMIT;
    static_assert(limit==32);
    BOOST_REQUIRE(m_node.mempool->m_opts.require_standard);
    BOOST_REQUIRE(!manager.m_options.profundus_regtest_enforcement);
    struct Secret {
        std::array<std::uint8_t,32> bytes{};
        ~Secret(){OPENSSL_cleanse(bytes.data(),bytes.size());}
    } secret;
    BOOST_REQUIRE(RAND_priv_bytes(secret.bytes.data(),32)==1);
    const auto genesis=manager.GetConsensus().hashGenesisBlock;
    tx::Digest chain{};
    std::copy(genesis.begin(),genesis.end(),chain.begin());
    const auto pair=profundus::wallet::generate(chain,secret.bytes);
    BOOST_REQUIRE(pair);
    std::array<std::uint8_t,34> program_bytes{};
    program_bytes[0]=0x52; program_bytes[1]=32;
    std::copy(pair->public_pair.commitment.begin(),pair->public_pair.commitment.end(),program_bytes.begin()+2);
    const CScript program(program_bytes.begin(),program_bytes.end());
    const auto pubkey=coinbaseKey.GetPubKey();
    const CScript destination=CScript{} << std::vector<unsigned char>(pubkey.begin(),pubkey.end()) << OP_CHECKSIG;
    const auto cb=m_coinbase_txns.front();
    constexpr CAmount fee=100000;
    const CAmount value=(cb->vout[0].nValue-fee)/static_cast<CAmount>(limit+1);
    BOOST_REQUIRE(value>fee);
    const std::vector<CTxOut> recipients(limit+1,CTxOut{value,program});
    const auto funding=CreateValidTransaction({cb},{COutPoint(cb->GetHash(),0)},1,
        {coinbaseKey},recipients,std::nullopt,std::nullopt).first;
    const auto funding_tx=MakeTransactionRef(funding);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(!manager.GetConsensus().QuantumShieldActiveAt(cs.m_chain.Height()));
        const auto premature=manager.ProcessTransaction(funding_tx,false);
        BOOST_REQUIRE(premature.m_state.IsInvalid());
        BOOST_CHECK_EQUAL(premature.m_state.GetRejectReason(),"quantumshield-receive-before-activation");
        BOOST_CHECK(!m_node.mempool->exists(funding_tx->GetHash()));
    }
    const auto activation_block=CreateAndProcessBlock({},destination);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==activation_block.GetHash());
        BOOST_REQUIRE(manager.GetConsensus().QuantumShieldActiveAt(cs.m_chain.Height()));
        const auto admitted=manager.ProcessTransaction(funding_tx,false);
        BOOST_REQUIRE_MESSAGE(admitted.m_result_type==MempoolAcceptResult::ResultType::VALID,admitted.m_state.ToString());
    }
    const auto funded=CreateAndProcessBlock({funding},destination);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
    }
    const auto hash=funding_tx->GetHash();
    tx::Digest raw{};
    const auto hash256=hash.ToUint256();
    std::copy(hash256.begin(),hash256.end(),raw.begin());
    std::vector<CMutableTransaction> spends;
    spends.reserve(limit+1);
    for (unsigned i=0;i<limit+1;++i) {
        CMutableTransaction spend;
        spend.version=2;
        spend.vin.emplace_back(COutPoint(hash,i));
        spend.vin[0].nSequence=1;
        spend.vout.emplace_back(value-fee,destination);
        const std::array inputs{tx::Prevout{raw,i,static_cast<std::uint64_t>(value),program_bytes,1}};
        const std::array outputs{tx::Output{static_cast<std::uint64_t>(value-fee),
            tx::Bytes(destination.data(),destination.size())}};
        tx::Digest digest{},bound{};
        BOOST_REQUIRE(tx::transaction_commitment(chain,2,inputs,outputs,0,digest)==tx::Result::ok);
        BOOST_REQUIRE(tx::spending_commitment(digest,0,1,bound)==tx::Result::ok);
        const auto witness=profundus::wallet::sign_candidate(chain,pair->public_pair.commitment,
            bound,secret.bytes,pair->encrypted);
        BOOST_REQUIRE(witness);
        const auto parsed=tx::parse_witness(*witness);
        BOOST_REQUIRE(parsed);
        for(const auto item:{parsed->classical_key,parsed->pq_key,parsed->classical_signature,parsed->pq_signature})
            spend.vin[0].scriptWitness.stack.emplace_back(item.begin(),item.end());
        spends.push_back(std::move(spend));
    }
    {
        LOCK(cs_main);
        // Each authorization component is mandatory; a corrected witness
        // with the same txid must still be admitted afterwards.
        for (unsigned item=0;item<4;++item) {
            auto invalid=spends.front();
            invalid.vin[0].scriptWitness.stack[item][0]^=1;
            const auto rejected=manager.ProcessTransaction(MakeTransactionRef(invalid),false);
            BOOST_REQUIRE_MESSAGE(rejected.m_state.IsInvalid(),rejected.m_state.ToString());
            BOOST_CHECK(!m_node.mempool->exists(MakeTransactionRef(spends.front())->GetHash()));
        }
        auto stripped=spends.front();
        stripped.vin[0].scriptWitness.stack.pop_back();
        BOOST_CHECK(manager.ProcessTransaction(MakeTransactionRef(stripped),false).m_state.IsInvalid());
        auto replay=spends.front();
        replay.vin[0].prevout.n=1;
        BOOST_CHECK(manager.ProcessTransaction(MakeTransactionRef(replay),false).m_state.IsInvalid());
        for (const auto& spend:spends) {
            const auto admitted=manager.ProcessTransaction(MakeTransactionRef(spend),false);
            BOOST_REQUIRE_MESSAGE(admitted.m_result_type==MempoolAcceptResult::ResultType::VALID,admitted.m_state.ToString());
        }
        BOOST_REQUIRE_EQUAL(m_node.mempool->size(),limit+1);
    }
    // Real miner selection must honour the cumulative block budget.
    node::BlockAssembler::Options options;
    options.coinbase_output_script=destination;
    options.include_dummy_extranonce=true;
    const auto tpl=node::BlockAssembler(cs,m_node.mempool.get(),options).CreateNewBlock();
    BOOST_REQUIRE(tpl);
    BOOST_REQUIRE_EQUAL(tpl->block.vtx.size(),limit+1); // 32 spends plus coinbase
    // Construct a competing over-budget block from individually valid spends.
    const auto over=std::make_shared<const CBlock>(CreateBlock(spends,destination,cs));
    (void)manager.ProcessNewBlock(over,true,true,nullptr);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        const auto* index=manager.m_blockman.LookupBlockIndex(over->GetHash());
        BOOST_REQUIRE(index);
        BOOST_CHECK((index->nStatus & BLOCK_FAILED_VALID)!=0);
        for (unsigned i=0;i<limit+1;++i) BOOST_CHECK(cs.CoinsTip().HaveCoin(COutPoint(hash,i)));
    }
    spends.pop_back();
    const auto at_limit=CreateAndProcessBlock(spends,destination);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==at_limit.GetHash());
        for (unsigned i=0;i<limit;++i) BOOST_CHECK(!cs.CoinsTip().HaveCoin(COutPoint(hash,i)));
        BOOST_CHECK(cs.CoinsTip().HaveCoin(COutPoint(hash,limit)));
        BOOST_CHECK_EQUAL(m_node.mempool->size(),1U);
    }
}

BOOST_AUTO_TEST_SUITE_END()
