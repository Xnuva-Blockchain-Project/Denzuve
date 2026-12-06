// SPDX-License-Identifier: MIT
// Coverage-guided, disposable-input security harness. No production keys.
#include "wallet_keys.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <vector>
using namespace profundus;
using tx::Bytes;
using tx::Digest;
namespace {
void require(bool ok) { if (!ok) std::abort(); }
struct Fixture {
    Digest chain{}, wrap{}, spending{};
    wallet::Created pair;
    std::vector<std::uint8_t> witness;
    std::array<std::uint8_t,34> script{};
    std::array<std::uint8_t,1> dest{0x51};
    pq::Provider provider;
    std::unique_ptr<secp256k1_context, decltype(&secp256k1_context_destroy)>
        classical{secp256k1_context_create(SECP256K1_CONTEXT_NONE),secp256k1_context_destroy};
    Fixture() {
        chain[0]=1; wrap[0]=2; // disposable fixture only
        require(provider.ready() && bool(classical));
        auto created=wallet::generate(chain,wrap);
        require(bool(created)); pair=*created;
        script[0]=0x52; script[1]=32;
        std::copy(pair.public_pair.commitment.begin(),pair.public_pair.commitment.end(),script.begin()+2);
        const auto in=inputs(); const auto out=outputs();
        Digest digest{};
        require(tx::transaction_commitment(chain,2,in,out,0,digest)==tx::Result::ok);
        require(tx::spending_commitment(digest,0,1,spending)==tx::Result::ok);
        auto signed_witness=wallet::sign_candidate(chain,pair.public_pair.commitment,spending,wrap,pair.encrypted);
        require(bool(signed_witness)); witness=std::move(*signed_witness);
        require(check(witness)==validation::Result::protected_inputs_valid);
    }
    std::array<tx::Prevout,1> inputs() const { return {tx::Prevout{Digest{},0,100000,script,1}}; }
    std::array<tx::Output,1> outputs() const { return {tx::Output{90000,dest}}; }
    validation::Result check(Bytes raw) const {
        const auto in=inputs(); const auto out=outputs();
        const std::array auth{validation::InputAuthorization{raw,true}};
        return validation::check_protected_inputs(true,chain,2,in,out,0,auth,{0,1,32},
            classical.get(),&provider,{},validation::LabEncoding::regtest_v2).result;
    }
};
void roundtrip(Bytes raw) {
    if (auto parsed=tx::parse_witness(raw)) {
        const auto encoded=tx::encode_witness(*parsed);
        require(encoded && std::ranges::equal(*encoded,raw));
        Digest key{};
        require(tx::key_commitment(parsed->classical_key,parsed->pq_key,key)==tx::Result::ok);
        require(tx::matches_output(key,raw)==tx::Result::ok);
        key[0]^=1;
        require(tx::matches_output(key,raw)==tx::Result::mismatch);
    }
}
void mutate(std::vector<std::uint8_t>& target,Bytes raw) {
    for (std::size_t i=0;i+2<raw.size() && i<96;i+=3) {
        const auto index=(std::size_t(raw[i])*256+raw[i+1])%target.size();
        target[index]^=raw[i+2];
    }
}
}
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,std::size_t size) {
    if (!size) return 0;
    static const Fixture f;
    const Bytes raw(data+1,size-1);
    switch (data[0]%4) {
    case 0: {
        roundtrip(raw);
        const auto result=f.check(raw);
        if (!tx::parse_witness(raw)) require(result==validation::Result::malformed);
        break;
    }
    case 1: {
        auto candidate=f.witness;
        mutate(candidate,raw);
        roundtrip(candidate);
        const auto result=f.check(candidate);
        if(candidate==f.witness) require(result==validation::Result::protected_inputs_valid);
        else require(result!=validation::Result::protected_inputs_valid);
        break;
    }
    case 2: {
        std::vector<std::uint8_t> envelope(f.pair.encrypted.begin(),f.pair.encrypted.end());
        mutate(envelope,raw);
        const auto recovered=wallet::recover_public(f.chain,f.pair.public_pair.commitment,f.wrap,envelope);
        const bool unchanged=std::ranges::equal(envelope,f.pair.encrypted);
        require(bool(recovered)==unchanged);
        if (recovered) require(recovered->commitment==f.pair.public_pair.commitment);
        if (raw.size()!=wallet::ENVELOPE_BYTES)
            require(!wallet::recover_public(f.chain,f.pair.public_pair.commitment,f.wrap,raw));
        break;
    }
    case 3: {
        std::uint64_t x[4]{};
        for(std::size_t i=0;i<std::min<std::size_t>(raw.size(),32);++i)
            x[i/8]|=std::uint64_t(raw[i])<<(8*(i%8));
        const auto r=tx::charge(x[0],x[1],x[2],x[3]);
        const bool fits=x[2]!=0 && x[0]<=x[3] && x[1]<=(x[3]-x[0])/x[2];
        require(bool(r)==fits);
        if(r) require(*r==x[0]+x[1]*x[2] && *r<=x[3]);
        const std::array in{tx::Prevout{Digest{},0,x[0],raw,1}};
        const std::array out{tx::Output{x[1],raw}};
        Digest digest{};
        const auto status=tx::transaction_commitment(f.chain,2,in,out,0,digest);
        if(raw.size()>tx::MAX_SCRIPT) require(status==tx::Result::malformed);
        else require(status==tx::Result::ok);
        break;
    }
    }
    return 0;
}
