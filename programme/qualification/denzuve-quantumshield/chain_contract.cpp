// SPDX-License-Identifier: MIT
// Disposable lab data only. Never fund these synthetic scripts.
#include "wallet_keys.hpp"
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>

using namespace profundus;
namespace {
void require(bool ok, const char* label)
{
    if (!ok) { std::cerr << "FAIL: " << label << '\n'; std::exit(1); }
}
struct WrappingKey {
    std::array<std::uint8_t,32> bytes{};
    ~WrappingKey() { OPENSSL_cleanse(bytes.data(),bytes.size()); }
};
// Explicit laboratory encoding: decode DISPLAY-order genesis hex, not
// uint256 internal byte order. This is not a production wire-domain choice.
consteval tx::Digest domain(std::string_view hex)
{
    if (hex.size() != 64) throw "invalid genesis hex length";
    auto nibble = [](char c) -> unsigned {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        throw "invalid genesis hex";
    };
    tx::Digest out{};
    for (std::size_t i=0;i<out.size();++i)
        out[i] = static_cast<std::uint8_t>((nibble(hex[2*i])<<4)|nibble(hex[2*i+1]));
    return out;
}
constexpr auto denzuve = domain("3feecd2d848a559f804e7738b06cff4b9cfa64e274756854c2983918a89af1ec");
constexpr auto denzuve_main = domain("41de2a4b7018115eae4a3e7e82189b551aaf871af66929fa28a49ee852abb67e");
constexpr auto aurzola = domain("ea1e2b682394b7d10fc4efcf1dc01d78abd886bd93f6809db52119e4c5af6000");
static_assert(denzuve != denzuve_main && denzuve != aurzola);
}
int main()
{
    WrappingKey key;
    require(RAND_priv_bytes(key.bytes.data(),32)==1,"disposable key");
    const auto made=wallet::generate(denzuve,key.bytes);
    require(bool(made),"candidate key generation");
    const auto& program=made->public_pair.commitment;
    const auto restored=wallet::recover_public(denzuve,program,key.bytes,made->encrypted);
    require(restored && restored->classical==made->public_pair.classical &&
            restored->post_quantum==made->public_pair.post_quantum &&
            restored->commitment==program,"restore both public keys");
    for (const auto& wrong : {denzuve_main,aurzola})
        require(!wallet::recover_public(wrong,program,key.bytes,made->encrypted),"cross-chain envelope refusal");
    std::array<std::uint8_t,34> fixture{};
    fixture[0]=validation::FIXTURE_MARKER;
    fixture[1]=32;
    std::copy(program.begin(),program.end(),fixture.begin()+2);
    const std::array<std::uint8_t,1> script{0x51};
    tx::Digest txid{},digest{},spending{};
    txid.fill(9);
    const std::array inputs{tx::Prevout{txid,0,1000,fixture,1}};
    std::array outputs{tx::Output{900,script}};
    require(tx::transaction_commitment(denzuve,2,inputs,outputs,0,digest)==tx::Result::ok,"commitment");
    require(tx::spending_commitment(digest,0,1,spending)==tx::Result::ok,"input commitment");
    const auto witness=wallet::sign_candidate(denzuve,program,spending,key.bytes,made->encrypted);
    require(bool(witness),"restored dual signing");
    require(!wallet::sign_candidate(aurzola,program,spending,key.bytes,made->encrypted),"cross-chain signing refusal");
    std::unique_ptr<secp256k1_context,decltype(&secp256k1_context_destroy)>
        ctx(secp256k1_context_create(SECP256K1_CONTEXT_NONE),secp256k1_context_destroy);
    require(bool(ctx),"classical context");
    pq::Provider verifier;
    const std::array auth{validation::InputAuthorization{*witness,true}};
    auto check=[&](const tx::Digest& chain,bool active) {
        return validation::check_protected_inputs(active,chain,2,inputs,outputs,0,auth,
            {0,5,5},ctx.get(),&verifier).result;
    };
    require(check(denzuve,true)==validation::Result::protected_inputs_valid,"local laboratory authorization");
    require(check(denzuve,false)==validation::Result::inactive,"inactive rules refuse fixture");
    require(check(denzuve_main,true)==validation::Result::invalid_signature_or_key,"mainnet replay refused");
    require(check(aurzola,true)==validation::Result::invalid_signature_or_key,"Aurzola replay refused");
    outputs[0].amount--;
    require(check(denzuve,true)==validation::Result::invalid_signature_or_key,"changed payment refused");
    std::cout << "PASS: disposable Denzuve hybrid signing, chain isolation and inactive-rule refusal\n";
}
