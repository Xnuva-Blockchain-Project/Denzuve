// SPDX-License-Identifier: MIT
// Adapted from Aurzola 115f276b: disposable native wallet fixture only.
#include <node/profundus_adapter.h>
#include <node/miner.h>
#include <txmempool.h>
#include <wallet/profundus_records.h>
#include <wallet/sqlite.h>
#include <wallet/crypter.h>
#include <wallet/wallet.h>
#include <wallet/context.h>
#include <wallet/receive.h>
#include <wallet/test/util.h>
#include <consensus/consensus.h>
#include <key_io.h>
#include <addresstype.h>
#include <outputtype.h>
#include <rpc/server.h>
#include <univalue.h>
#include <validation.h>
#include <coins.h>
#include <test/util/setup_common.h>
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <array>
#include <memory>
#include <vector>

struct DenzuveProtectedWalletSetup : TestChain100Setup {
    DenzuveProtectedWalletSetup()
        : TestChain100Setup(ChainType::REGTEST,
            TestOpts{.extra_args={"-acceptnonstdtxn=1"},.profundus_regtest_enforcement=true}) {}
};
BOOST_FIXTURE_TEST_SUITE(profundus_native_wallet_tests, BasicTestingSetup)
static UniValue ShieldStatus(node::NodeContext& node)
{
    JSONRPCRequest request;
    request.context=&node;
    request.strMethod="getquantumshieldinfo";
    request.params=UniValue(UniValue::VARR);
    if(RPCIsInWarmup(nullptr)) SetRPCWarmupFinished();
    return tableRPC.execute(request);
}
static void CheckInactiveProduction(const UniValue& status)
{
    BOOST_CHECK_EQUAL(status["schema_version"].getInt<int>(),1);
    BOOST_CHECK_EQUAL(status["status"].get_str(),"not_integrated");
    BOOST_CHECK_EQUAL(status["activation_status"].get_str(),"not_configured");
    BOOST_CHECK(status["candidate_native_paths_built"].get_bool());
    BOOST_CHECK(status["candidate_wallet_built"].get_bool());
    BOOST_CHECK(!status["consensus_integrated"].get_bool());
    BOOST_CHECK(!status["protected_receiving_enabled"].get_bool());
    BOOST_CHECK(!status["protected_spending_enabled"].get_bool());
    BOOST_CHECK(!status["legacy_outputs_protected"].get_bool());
}
BOOST_FIXTURE_TEST_CASE(mainnet_scheduled_shield_status, TestingSetup)
{
    const auto status=ShieldStatus(m_node);
    BOOST_CHECK_EQUAL(status["status"].get_str(),"consensus_scheduled_wallet_pending");
    BOOST_CHECK_EQUAL(status["activation_status"].get_str(),"scheduled");
    BOOST_CHECK_EQUAL(status["activation_height"].getInt<int>(),6000);
    BOOST_CHECK_EQUAL(status["protected_inputs_per_block"].getInt<int>(),32);
    BOOST_CHECK(!status["consensus_integrated"].get_bool());
    BOOST_CHECK(!status["protected_receiving_enabled"].get_bool());
    BOOST_CHECK(!status["protected_spending_enabled"].get_bool());
    BOOST_CHECK(!status["fixture_enforcement_enabled"].get_bool());
    const auto& params=m_node.chainman->GetConsensus();
    BOOST_CHECK(!params.QuantumShieldActiveAt(5999));
    BOOST_CHECK(params.QuantumShieldActiveAt(6000));
    BOOST_CHECK(params.QuantumShieldActiveAt(6001));
}
BOOST_FIXTURE_TEST_CASE(regtest_ordinary_shield_status, RegTestingSetup)
{
    const auto status=ShieldStatus(m_node);
    CheckInactiveProduction(status);
    BOOST_CHECK_EQUAL(status["activation_height"].getInt<int>(),-1);
    BOOST_CHECK(!status["fixture_enforcement_enabled"].get_bool());
}
BOOST_FIXTURE_TEST_CASE(regtest_connected_candidate, DenzuveProtectedWalletSetup)
{
    using namespace profundus;
    auto& manager=*m_node.chainman;
    auto& cs=manager.ActiveChainstate();
    // A detached real descriptor CWallet plus a separate laboratory
    // sidecar. Both must survive backup and reopening independently.
    ::wallet::WalletContext context;
    context.args=&m_args;
    m_args.ForceSetArg("-keypool","2");
    const auto wallet_dir=m_path_root/"profundus-native-wallet";
    const auto sidecar_dir=m_path_root/"profundus-native-sidecar";
    const auto restored_wallet=m_path_root/"profundus-restored-wallet";
    const auto restored_sidecar=m_path_root/"profundus-restored-sidecar";
    const auto damaged_sidecar=m_path_root/"profundus-damaged-sidecar";
    const auto funded_wallet=m_path_root/"profundus-funded-wallet";
    const auto funded_sidecar=m_path_root/"profundus-funded-sidecar";
    const auto unrelated_wallet=m_path_root/"profundus-unrelated-wallet";
    for(const auto& dir:{wallet_dir,sidecar_dir,restored_wallet,restored_sidecar,damaged_sidecar,
                         funded_wallet,funded_sidecar,unrelated_wallet})
        BOOST_REQUIRE(fs::create_directory(dir));
    ::wallet::DatabaseOptions db_options;
    db_options.require_format=::wallet::DatabaseFormat::SQLITE;
    db_options.require_create=true;
    db_options.use_unsafe_sync=false;
    ::wallet::DatabaseStatus status{};
    bilingual_str error;
    std::vector<bilingual_str> warnings;
    auto open=[&](const fs::path& dir) {
        auto db=::wallet::MakeSQLiteDatabase(dir,db_options,status,error);
        BOOST_REQUIRE(db && status==::wallet::DatabaseStatus::SUCCESS);
        return db;
    };
    auto owner=::wallet::CWallet::CreateNew(context,"profundus-native-fixture",open(wallet_dir),
        ::wallet::WALLET_FLAG_DESCRIPTORS,error,warnings);
    BOOST_REQUIRE(owner);
    auto sidecar=open(sidecar_dir);
    BOOST_CHECK(!wallet_lab::CreateWalletRecord(manager,*owner,*sidecar));
    const SecureString passphrase{"disposable native wallet passphrase"};
    const SecureString wrong_passphrase{"wrong native wallet passphrase"};
    BOOST_REQUIRE(owner->EncryptWallet(passphrase));
    BOOST_CHECK(owner->IsLocked());
    BOOST_CHECK(!wallet_lab::CreateWalletRecord(manager,*owner,*sidecar));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    BOOST_CHECK(!wallet_lab::CreateWalletRecord(manager,*owner,owner->GetDatabase()));
    const auto pair=wallet_lab::CreateWalletRecord(manager,*owner,*sidecar);
    BOOST_REQUIRE(pair.has_value());
    BOOST_REQUIRE(owner->Lock());
    BOOST_REQUIRE(owner->GetDatabase().Backup(fs::PathToString(::wallet::SQLiteDataFile(restored_wallet))));
    BOOST_REQUIRE(sidecar->Backup(fs::PathToString(::wallet::SQLiteDataFile(restored_sidecar))));
    BOOST_REQUIRE(sidecar->Backup(fs::PathToString(::wallet::SQLiteDataFile(damaged_sidecar))));
    owner.reset();
    sidecar.reset();
    db_options.require_create=false;
    db_options.require_existing=true;
    owner=::wallet::CWallet::LoadExisting(context,"profundus-restored-fixture",open(restored_wallet),error,warnings);
    BOOST_REQUIRE(owner);
    sidecar=open(restored_sidecar);
    BOOST_CHECK(owner->IsLocked());
    BOOST_CHECK(!owner->Unlock(wrong_passphrase));
    std::array<std::uint8_t,34> program_bytes{};
    program_bytes[0]=0x52; program_bytes[1]=32;
    std::copy(pair->commitment.begin(),pair->commitment.end(),program_bytes.begin()+2);
    const CScript program(program_bytes.begin(),program_bytes.end());
    const auto pubkey=coinbaseKey.GetPubKey();
    const CScript destination=CScript{} << std::vector<unsigned char>(pubkey.begin(),pubkey.end()) << OP_CHECKSIG;
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto legacy_dest=owner->GetNewDestination(OutputType::BECH32,"disposable migration source");
    BOOST_REQUIRE(legacy_dest);
    const auto legacy_script=GetScriptForDestination(*legacy_dest);
    const auto cb=m_coinbase_txns.front();
    const CAmount legacy_value=cb->vout[0].nValue-2000;
    const CAmount value=legacy_value-100000;
    BOOST_REQUIRE(value>100000);
    const auto funding=CreateValidTransaction({cb},{COutPoint(cb->GetHash(),0)},1,
        {coinbaseKey},{CTxOut{legacy_value,legacy_script}},std::nullopt,std::nullopt).first;
    CreateAndProcessBlock({funding},destination);
    const COutPoint legacy_point(CTransaction(funding).GetHash(),0);
    CMutableTransaction migration;
    migration.version=2;
    migration.vin.emplace_back(legacy_point);
    migration.vout.emplace_back(value,program);
    const CTransaction unsigned_migration(migration);
    const auto migration_approval=wallet_lab::PreviewMigration(manager,*owner,*sidecar,unsigned_migration,pair->commitment);
    BOOST_REQUIRE(migration_approval);
    BOOST_CHECK_EQUAL(migration_approval->input_value,legacy_value);
    BOOST_CHECK_EQUAL(migration_approval->protected_value,value);
    BOOST_CHECK_EQUAL(migration_approval->fee,100000);
    BOOST_CHECK(!wallet_lab::SignMigration(manager,*owner,*sidecar,unsigned_migration,*migration_approval,99999));
    auto redirected=migration;
    redirected.vout[0].scriptPubKey=destination;
    BOOST_CHECK(!wallet_lab::SignMigration(manager,*owner,*sidecar,CTransaction(redirected),*migration_approval,100000));
    BOOST_REQUIRE(owner->Lock());
    BOOST_CHECK(!wallet_lab::SignMigration(manager,*owner,*sidecar,unsigned_migration,*migration_approval,100000));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto signed_migration=wallet_lab::SignMigration(manager,*owner,*sidecar,unsigned_migration,*migration_approval,100000);
    BOOST_REQUIRE(signed_migration);
    const auto migration_tx=MakeTransactionRef(*signed_migration);
    const COutPoint point(migration_tx->GetHash(),0);
    {
        LOCK(cs_main);
        BOOST_CHECK(cs.CoinsTip().HaveCoin(legacy_point));
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(!m_node.mempool->exists(migration_tx->GetHash()));
        const auto accepted=manager.ProcessTransaction(migration_tx,false);
        BOOST_REQUIRE_MESSAGE(accepted.m_result_type==MempoolAcceptResult::ResultType::VALID,accepted.m_state.ToString());
    }
    auto snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_CHECK_EQUAL(snapshot->pending_incoming,value);
    BOOST_CHECK(!wallet_lab::PreviewMigration(manager,*owner,*sidecar,unsigned_migration,pair->commitment));
    const auto funded=CreateAndProcessBlock({*signed_migration},destination);
    {
        const auto status=ShieldStatus(m_node);
        CheckInactiveProduction(status);
        BOOST_CHECK(status["fixture_enforcement_enabled"].get_bool());
        BOOST_CHECK_EQUAL(status["chain"].get_str(),"regtest");
        BOOST_CHECK_EQUAL(status["bestblockhash"].get_str(),funded.GetHash().GetHex());
    }
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,legacy_point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,value);
    BOOST_CHECK_EQUAL(snapshot->pending_incoming,0);
    BOOST_CHECK_EQUAL(snapshot->absent_or_unrelated,1U);
    BOOST_CHECK(!wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,point}));
    // F4E2: a funded backup must preserve the same protected ownership
    // after closing both databases. No in-memory wallet state is reused.
    BOOST_REQUIRE(owner->Lock());
    BOOST_REQUIRE(owner->GetDatabase().Backup(fs::PathToString(::wallet::SQLiteDataFile(funded_wallet))));
    BOOST_REQUIRE(sidecar->Backup(fs::PathToString(::wallet::SQLiteDataFile(funded_sidecar))));
    owner.reset();
    sidecar.reset();
    owner=::wallet::CWallet::LoadExisting(context,"profundus-funded-restore",open(funded_wallet),error,warnings);
    BOOST_REQUIRE(owner);
    sidecar=open(funded_sidecar);
    BOOST_CHECK(owner->IsLocked());
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,legacy_point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->confirmed_unverified,value);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_CHECK(!owner->Unlock(wrong_passphrase));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,legacy_point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,value);
    BOOST_CHECK_EQUAL(snapshot->confirmed_unverified,0);
    BOOST_CHECK_EQUAL(snapshot->absent_or_unrelated,1U);
    BOOST_CHECK(snapshot->tip==funded.GetHash());
    // An independently encrypted wallet with the same passphrase must
    // never authenticate a different wallet's sidecar.
    {
        db_options.require_create=true;
        db_options.require_existing=false;
        auto unrelated=::wallet::CWallet::CreateNew(context,"profundus-unrelated",open(unrelated_wallet),
            ::wallet::WALLET_FLAG_DESCRIPTORS,error,warnings);
        db_options.require_create=false;
        db_options.require_existing=true;
        BOOST_REQUIRE(unrelated);
        BOOST_REQUIRE(unrelated->EncryptWallet(passphrase));
        BOOST_REQUIRE(unrelated->Unlock(passphrase));
        const auto mismatch=wallet_lab::InspectProtected(manager,*unrelated,*sidecar,pair->commitment,{point});
        BOOST_REQUIRE(mismatch);
        BOOST_CHECK_EQUAL(mismatch->confirmed_unverified,value);
        BOOST_CHECK_EQUAL(mismatch->available_verified,0);
        BOOST_REQUIRE(unrelated->Lock());
    }
    BOOST_REQUIRE(owner->Lock());
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->confirmed_unverified,value);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    CMutableTransaction spend;
    spend.version=2;
    spend.vin.emplace_back(point);
    spend.vin[0].nSequence=1;
    spend.vout.emplace_back(value-100000,destination);
    const CTransaction unsigned_spend(spend);
    BOOST_CHECK(!wallet_lab::PreviewWalletSpend(manager,*owner,*sidecar,unsigned_spend,pair->commitment));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto approved=wallet_lab::PreviewWalletSpend(manager,*owner,*sidecar,unsigned_spend,pair->commitment);
    BOOST_REQUIRE(approved.has_value());
    BOOST_CHECK_EQUAL(approved->fee,100000);
    // F4E1: deliberately damage only a disposable backup. A confirmed
    // output must remain observed but never spendable without its envelope.
    {
        auto damaged=open(damaged_sidecar);
        BOOST_CHECK(wallet_lab::PreviewWalletSpend(manager,*owner,*damaged,unsigned_spend,pair->commitment));
        tx::Digest chain{};
        const auto& genesis=manager.GetConsensus().hashGenesisBlock;
        std::copy(genesis.begin(),genesis.end(),chain.begin());
        {
            auto batch=damaged->MakeBatch();
            BOOST_REQUIRE(batch->TxnBegin());
            BOOST_REQUIRE(batch->Erase(wallet_lab::Key(chain,pair->commitment)));
            BOOST_REQUIRE(batch->TxnCommit());
        }
        const auto unavailable=wallet_lab::InspectProtected(manager,*owner,*damaged,pair->commitment,{point});
        BOOST_REQUIRE(unavailable);
        BOOST_CHECK_EQUAL(unavailable->confirmed_unverified,value);
        BOOST_CHECK_EQUAL(unavailable->available_verified,0);
        BOOST_CHECK(!wallet_lab::PreviewWalletSpend(manager,*owner,*damaged,unsigned_spend,pair->commitment));
        BOOST_CHECK(!wallet_lab::SignWalletSpend(manager,*owner,*damaged,unsigned_spend,*approved,100000));
        BOOST_CHECK(unsigned_spend.vin[0].scriptWitness.IsNull());
        // The untouched matched backup still recovers the original record.
        const auto recovered=wallet_lab::PreviewWalletSpend(manager,*owner,*sidecar,unsigned_spend,pair->commitment);
        BOOST_REQUIRE(recovered);
        BOOST_CHECK(*recovered==*approved);
    }
    // Native passphrase rotation rewraps the same wallet master key.
    // The matched protected record must remain recoverable, without a
    // second sidecar encryption format or plaintext export.
    const SecureString rotated_passphrase{"rotated disposable fixture passphrase"};
    BOOST_REQUIRE(owner->Lock());
    BOOST_REQUIRE(owner->ChangeWalletPassphrase(passphrase,rotated_passphrase));
    BOOST_CHECK(!owner->Unlock(passphrase));
    BOOST_REQUIRE(owner->Unlock(rotated_passphrase));
    const auto rotated_preview=wallet_lab::PreviewWalletSpend(manager,*owner,*sidecar,unsigned_spend,pair->commitment);
    BOOST_REQUIRE(rotated_preview);
    BOOST_CHECK(*rotated_preview==*approved);
    BOOST_REQUIRE(owner->Lock());
    BOOST_REQUIRE(owner->ChangeWalletPassphrase(rotated_passphrase,passphrase));
    BOOST_CHECK(!owner->Unlock(rotated_passphrase));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    BOOST_CHECK(!wallet_lab::SignWalletSpend(manager,*owner,*sidecar,unsigned_spend,*approved,99999));
    BOOST_REQUIRE(owner->Lock());
    BOOST_CHECK(!wallet_lab::SignWalletSpend(manager,*owner,*sidecar,unsigned_spend,*approved,100000));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto signed_spend=wallet_lab::SignWalletSpend(manager,*owner,*sidecar,unsigned_spend,*approved,100000);
    BOOST_REQUIRE(signed_spend.has_value());
    BOOST_CHECK(unsigned_spend.vin[0].scriptWitness.IsNull());
    spend=*signed_spend;
    BOOST_REQUIRE(owner->Lock());
    auto corrupt=spend;
    corrupt.vin[0].scriptWitness.stack[3][0]^=1;
    const auto invalid=std::make_shared<const CBlock>(CreateBlock({corrupt},destination,cs));
    const auto valid=std::make_shared<const CBlock>(CreateBlock({spend},destination,cs));
    BOOST_REQUIRE(invalid->GetHash()!=valid->GetHash());
    const COutPoint output(CTransaction(spend).GetHash(),0);
    auto unchanged=[&] {
        LOCK(cs_main);
        BOOST_CHECK(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        BOOST_CHECK(cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(output));
    };
    unchanged();
    const auto valid_tx=MakeTransactionRef(spend);
    const auto invalid_tx=MakeTransactionRef(corrupt);
    {
        LOCK(cs_main);
        const auto rejected=manager.ProcessTransaction(invalid_tx,false);
        BOOST_CHECK(rejected.m_state.IsInvalid());
        BOOST_CHECK_EQUAL(rejected.m_state.GetRejectReason(),"profundus-regtest-protected-rejected");
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
#ifdef PROFUNDUS_TEST_QUEUED_IMPORT_FAULT
        {
            ImportFaultScope fault;
            const auto deferred=manager.ProcessTransaction(valid_tx,false);
            BOOST_CHECK(deferred.m_state.IsError());
            BOOST_CHECK_EQUAL(injected_pq_imports.load(),1U);
            BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        }
#endif
        const auto preview=manager.ProcessTransaction(valid_tx,true);
        BOOST_CHECK(preview.m_result_type==MempoolAcceptResult::ResultType::VALID);
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        const auto accepted=manager.ProcessTransaction(valid_tx,false);
        BOOST_REQUIRE_MESSAGE(accepted.m_result_type==MempoolAcceptResult::ResultType::VALID,
                              accepted.m_state.ToString());
        BOOST_CHECK(m_node.mempool->exists(valid_tx->GetWitnessHash()));
    }
    BOOST_REQUIRE(owner->Unlock(passphrase));
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->confirmed_reserved,value);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_REQUIRE(owner->Lock());
    node::BlockAssembler::Options options;
    options.coinbase_output_script=destination;
    options.include_dummy_extranonce=true;
    const auto mined_template=node::BlockAssembler(cs,m_node.mempool.get(),options).CreateNewBlock();
    BOOST_REQUIRE(mined_template);
    BOOST_REQUIRE_EQUAL(mined_template->block.vtx.size(),2U);
    BOOST_CHECK(mined_template->block.vtx[1]->GetWitnessHash()==valid_tx->GetWitnessHash());
    // A local provider fault must prevent issuing a protected template,
    // even if the caller tries to disable ordinary template validation.
#ifdef PROFUNDUS_TEST_QUEUED_IMPORT_FAULT
    {
        ImportFaultScope fault;
        options.test_block_validity=false;
        BOOST_CHECK_THROW(node::BlockAssembler(cs,m_node.mempool.get(),options).CreateNewBlock(),std::runtime_error);
        BOOST_CHECK_EQUAL(injected_pq_imports.load(),1U);
    }
#endif
    // ProcessNewBlock's boolean reports processing success, not consensus
    // acceptance. Verify the actual index and UTXOs instead.
    (void)manager.ProcessNewBlock(invalid,true,true,nullptr);
    unchanged();
    {
        LOCK(cs_main);
        const auto* index=manager.m_blockman.LookupBlockIndex(invalid->GetHash());
        BOOST_REQUIRE(index);
        BOOST_CHECK((index->nStatus & BLOCK_FAILED_VALID)!=0);
    }
#ifdef PROFUNDUS_TEST_QUEUED_IMPORT_FAULT
    {
        ImportFaultScope fault;
        BOOST_CHECK(!manager.ProcessNewBlock(valid,true,true,nullptr));
        BOOST_CHECK_EQUAL(injected_pq_imports.load(),1U);
    }
    unchanged();
    {
        LOCK(cs_main);
        const auto* index=manager.m_blockman.LookupBlockIndex(valid->GetHash());
        BOOST_REQUIRE(index);
        BOOST_CHECK((index->nStatus & BLOCK_FAILED_VALID)==0);
    }
#endif
    // Retry the same stored block, not an easier replacement.
    BOOST_REQUIRE(manager.ProcessNewBlock(valid,true,true,nullptr));
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==valid->GetHash());
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(cs.CoinsTip().HaveCoin(output));
        BOOST_CHECK(!m_node.mempool->exists(valid_tx->GetHash()));
        const auto* index=manager.m_blockman.LookupBlockIndex(valid->GetHash());
        BOOST_REQUIRE(index);
        BOOST_CHECK(index->IsValid(BLOCK_VALID_SCRIPTS));
        BOOST_CHECK((index->nStatus & BLOCK_FAILED_VALID)==0);
    }
    BOOST_REQUIRE(owner->Unlock(passphrase));
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,output});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_CHECK_EQUAL(snapshot->confirmed_reserved,0);
    BOOST_CHECK_EQUAL(snapshot->absent_or_unrelated,2U);
    // Exercise native disconnect/reconsider, not synthetic coins edits.
    // Reorg admission may restore a valid transaction to the mempool.
    CBlockIndex* disconnected;
    {
        LOCK(cs_main);
        disconnected=manager.m_blockman.LookupBlockIndex(valid->GetHash());
        BOOST_REQUIRE(disconnected);
    }
    BlockValidationState reorg_state;
    BOOST_REQUIRE(cs.InvalidateBlock(reorg_state,disconnected));
    BOOST_REQUIRE(cs.ActivateBestChain(reorg_state));
    BOOST_REQUIRE(reorg_state.IsValid());
    unchanged();
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,output});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_CHECK_EQUAL(snapshot->confirmed_reserved,value);
    BOOST_CHECK(!wallet_lab::PreviewWalletSpend(manager,*owner,*sidecar,unsigned_spend,pair->commitment));
    BOOST_CHECK(!wallet_lab::SignWalletSpend(manager,*owner,*sidecar,unsigned_spend,*approved,100000));
    BOOST_CHECK_EQUAL(ShieldStatus(m_node)["bestblockhash"].get_str(),funded.GetHash().GetHex());
    {
        LOCK(cs_main);
        cs.ResetBlockFailureFlags(disconnected);
        manager.RecalculateBestHeader();
    }
    BlockValidationState reconnect_state;
    BOOST_REQUIRE(cs.ActivateBestChain(reconnect_state));
    BOOST_REQUIRE(reconnect_state.IsValid());
    snapshot=wallet_lab::InspectProtected(manager,*owner,*sidecar,pair->commitment,{point,output});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK(snapshot->tip==valid->GetHash());
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_CHECK_EQUAL(snapshot->confirmed_reserved,0);
    BOOST_CHECK_EQUAL(snapshot->absent_or_unrelated,2U);
    BOOST_CHECK_EQUAL(ShieldStatus(m_node)["bestblockhash"].get_str(),valid->GetHash().GetHex());
    BOOST_REQUIRE(owner->Lock());
}


 // Exercise the production custody primitives on the already qualified isolated
 // positive-height deployment. No laboratory sidecar and no real funds.
struct DenzuveScheduledWalletSetup : TestChain100Setup {
    DenzuveScheduledWalletSetup()
        : TestChain100Setup(ChainType::REGTEST,
            TestOpts{.extra_args={"-acceptnonstdtxn=1"},.quantumshield_activation_boundary_fixture=true}) {}
};
BOOST_FIXTURE_TEST_CASE(scheduled_native_custody_receive_restore_spend, DenzuveScheduledWalletSetup)
{
    auto& manager=*m_node.chainman;
    auto& cs=manager.ActiveChainstate();
    constexpr int activation=COINBASE_MATURITY+1;
    BOOST_REQUIRE_EQUAL(manager.GetConsensus().quantumshield_activation_height,activation);
    BOOST_REQUIRE(!manager.m_options.profundus_regtest_enforcement);
    ::wallet::WalletContext context;
    context.args=&m_args;
    context.chain=m_node.chain.get();
    m_args.ForceSetArg("-keypool","2");
    const auto original=m_path_root/"qs-native-original";
    const auto restored=m_path_root/"qs-native-restored";
    BOOST_REQUIRE(fs::create_directory(original));
    BOOST_REQUIRE(fs::create_directory(restored));
    ::wallet::DatabaseOptions db_options;
    db_options.require_format=::wallet::DatabaseFormat::SQLITE;
    db_options.require_create=true;
    db_options.use_unsafe_sync=false;
    ::wallet::DatabaseStatus status{};
    bilingual_str error;
    auto open=[&](const fs::path& dir) {
        auto db=::wallet::MakeSQLiteDatabase(dir,db_options,status,error);
        BOOST_REQUIRE(db && status==::wallet::DatabaseStatus::SUCCESS);
        return db;
    };
    auto owner=::wallet::TestCreateWallet(open(original),context,::wallet::WALLET_FLAG_DESCRIPTORS);
    BOOST_REQUIRE(owner);
    const SecureString passphrase{"disposable QS native custody password"};
    const SecureString wrong{"incorrect disposable password"};
    BOOST_REQUIRE(owner->EncryptWallet(passphrase));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    BOOST_CHECK(!profundus::wallet_native::CreateCustodyRecord(manager,*owner));
    const auto pubkey=coinbaseKey.GetPubKey();
    const CScript destination=CScript{} << std::vector<unsigned char>(pubkey.begin(),pubkey.end()) << OP_CHECKSIG;
    const auto activation_block=CreateAndProcessBlock({},destination);
    owner->BlockUntilSyncedToCurrentChain();
    {
        LOCK(cs_main);
        BOOST_REQUIRE_EQUAL(cs.m_chain.Height(),activation);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==activation_block.GetHash());
    }
    BOOST_REQUIRE(owner->Lock());
    BOOST_CHECK(!profundus::wallet_native::CreateCustodyRecord(manager,*owner));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto pair=profundus::wallet_native::CreateCustodyRecord(manager,*owner);
    BOOST_REQUIRE(pair);
    const auto commitment=pair->commitment;
    const CTxDestination address=WitnessUnknown(2,std::vector<unsigned char>(commitment.begin(),commitment.end()));
    const auto encoded=EncodeDestination(address);
    BOOST_REQUIRE(!encoded.empty());
    BOOST_REQUIRE(DecodeDestination(encoded)==address);
    const auto program=GetScriptForDestination(address);
    {
        LOCK(owner->cs_wallet);
        BOOST_CHECK(owner->IsQuantumShieldMine(program));
        BOOST_CHECK(owner->IsWalletFlagSet(::wallet::WALLET_FLAG_QUANTUMSHIELD));
    }
    // Fund only after creating a recoverable native record and backup.
    const auto backup=fs::PathToString(::wallet::SQLiteDataFile(restored));
    BOOST_REQUIRE(owner->BackupWallet(backup));
    const auto cb=m_coinbase_txns.front();
    const CAmount value=cb->vout[0].nValue-100000;
    BOOST_REQUIRE(value>100000);
    const auto funding=CreateValidTransaction({cb},{COutPoint(cb->GetHash(),0)},1,
        {coinbaseKey},{CTxOut{value,program}},std::nullopt,std::nullopt).first;
    const COutPoint point(CTransaction(funding).GetHash(),0);
    const auto funded=CreateAndProcessBlock({funding},destination);
    owner->BlockUntilSyncedToCurrentChain();
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==funded.GetHash());
        BOOST_REQUIRE(cs.CoinsTip().HaveCoin(point));
    }
    BOOST_CHECK_EQUAL(::wallet::GetBalance(*owner).m_mine_trusted,value);
    auto snapshot=profundus::wallet_native::InspectCustodyOutputs(manager,*owner,commitment,{point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,value);
    // Restore the PRE-funding backup: ownership must survive a chain rescan.
    BOOST_REQUIRE(owner->Lock());
    ::wallet::TestUnloadWallet(std::move(owner));
    db_options.require_create=false;
    db_options.require_existing=true;
    owner=::wallet::TestLoadWallet(open(restored),context);
    BOOST_REQUIRE(owner);
    owner->BlockUntilSyncedToCurrentChain();
    BOOST_REQUIRE(owner->IsLocked());
    BOOST_CHECK(!owner->Unlock(wrong));
    BOOST_CHECK(!profundus::wallet_native::RecoverCustodyRecord(manager,*owner,commitment));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto recovered=profundus::wallet_native::RecoverCustodyRecord(manager,*owner,commitment);
    BOOST_REQUIRE(recovered);
    BOOST_CHECK(recovered->classical==pair->classical);
    BOOST_CHECK(recovered->post_quantum==pair->post_quantum);
    BOOST_CHECK(recovered->commitment==commitment);
    BOOST_CHECK_EQUAL(::wallet::GetBalance(*owner).m_mine_trusted,value);
    snapshot=profundus::wallet_native::InspectCustodyOutputs(manager,*owner,commitment,{point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,value);
    CMutableTransaction spend;
    spend.version=2;
    spend.vin.emplace_back(point);
    spend.vin[0].nSequence=1;
    constexpr CAmount fee=100000;
    spend.vout.emplace_back(value-fee,destination);
    const CTransaction unsigned_tx(spend);
    const auto approval=profundus::wallet_native::PreviewProtectedSpend(manager,*owner,unsigned_tx,commitment);
    BOOST_REQUIRE(approval);
    BOOST_CHECK_EQUAL(approval->fee,fee);
    BOOST_CHECK(!profundus::wallet_native::SignProtectedSpend(manager,*owner,unsigned_tx,*approval,fee-1));
    auto altered=spend;
    altered.vout[0].nValue--;
    BOOST_CHECK(!profundus::wallet_native::SignProtectedSpend(manager,*owner,CTransaction(altered),*approval,fee+1));
    BOOST_REQUIRE(owner->Lock());
    BOOST_CHECK(!profundus::wallet_native::SignProtectedSpend(manager,*owner,unsigned_tx,*approval,fee));
    BOOST_REQUIRE(owner->Unlock(passphrase));
    const auto signed_tx=profundus::wallet_native::SignProtectedSpend(manager,*owner,unsigned_tx,*approval,fee);
    BOOST_REQUIRE(signed_tx);
    BOOST_REQUIRE_EQUAL(signed_tx->vin[0].scriptWitness.stack.size(),4U);
    const auto tx=MakeTransactionRef(*signed_tx);
    {
        LOCK(cs_main);
        const auto accepted=manager.ProcessTransaction(tx,false);
        BOOST_REQUIRE_MESSAGE(accepted.m_result_type==MempoolAcceptResult::ResultType::VALID,accepted.m_state.ToString());
    }
    owner->BlockUntilSyncedToCurrentChain();
    const auto spent=CreateAndProcessBlock({*signed_tx},destination);
    owner->BlockUntilSyncedToCurrentChain();
    {
        LOCK(cs_main);
        BOOST_REQUIRE(cs.m_chain.Tip()->GetBlockHash()==spent.GetHash());
        BOOST_CHECK(!cs.CoinsTip().HaveCoin(point));
        BOOST_CHECK(cs.CoinsTip().HaveCoin(COutPoint(tx->GetHash(),0)));
    }
    BOOST_CHECK_EQUAL(::wallet::GetBalance(*owner).m_mine_trusted,0);
    snapshot=profundus::wallet_native::InspectCustodyOutputs(manager,*owner,commitment,{point});
    BOOST_REQUIRE(snapshot);
    BOOST_CHECK_EQUAL(snapshot->available_verified,0);
    BOOST_CHECK_EQUAL(snapshot->absent_or_unrelated,1U);
    BOOST_REQUIRE(owner->Lock());
    ::wallet::TestUnloadWallet(std::move(owner));
}

BOOST_AUTO_TEST_SUITE_END()
