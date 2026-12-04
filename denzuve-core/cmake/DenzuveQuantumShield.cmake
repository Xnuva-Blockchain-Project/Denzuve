# SPDX-License-Identifier: MIT
# Development-only native adapter. No consensus or wallet activation.
include(FetchContent)
find_package(OpenSSL 3.5 REQUIRED COMPONENTS Crypto)
FetchContent_Declare(denzuve_quantumshield_reference
  GIT_REPOSITORY https://github.com/Xnuva-Blockchain-Project/Aurzola.git
  GIT_TAG ${XNUVA_QUANTUMSHIELD_REFERENCE_REVISION}
  GIT_SHALLOW FALSE
  GIT_SUBMODULES ""
  SOURCE_SUBDIR denzuve-headers-only)
FetchContent_MakeAvailable(denzuve_quantumshield_reference)
FetchContent_GetProperties(denzuve_quantumshield_reference SOURCE_DIR qs_source)
set(qs_modules "${qs_source}/programme/modules")

function(denzuve_qs_library target directory source)
  add_library(${target} STATIC "${qs_modules}/${directory}/${source}")
  target_compile_features(${target} PUBLIC cxx_std_20)
  target_include_directories(${target} PUBLIC "${qs_modules}/${directory}")
  target_link_libraries(${target} PRIVATE core_interface OpenSSL::Crypto)
endfunction()
denzuve_qs_library(profundus_pq_provider profundus-pq-provider provider.cpp)
denzuve_qs_library(profundus_protected_tx profundus-protected-tx protected_tx.cpp)
denzuve_qs_library(profundus_validation profundus-validation validation.cpp)
target_link_libraries(profundus_validation PUBLIC profundus_pq_provider profundus_protected_tx secp256k1)
target_sources(xnuva_core_node PRIVATE node/profundus_adapter.cpp)
target_compile_definitions(xnuva_core_node PRIVATE DENZUVE_ENABLE_QUANTUMSHIELD=1)
target_link_libraries(xnuva_core_node PRIVATE profundus_validation)
# Build the existing candidate wallet library for the native wallet target or tests.
if(ENABLE_WALLET OR BUILD_TESTS)
  denzuve_qs_library(profundus_wallet_keys profundus-wallet-keys wallet_keys.cpp)
  target_link_libraries(profundus_wallet_keys PUBLIC profundus_validation)
endif()

# Compile the candidate bridge into the native wallet as in Aurzola.
# Its disposable regtest scope remains unchanged; no mainnet activation.
if(ENABLE_WALLET)
  target_sources(xnuva_core_wallet PRIVATE wallet/profundus_records.cpp)
  target_compile_definitions(xnuva_core_wallet PRIVATE PROFUNDUS_NATIVE_WALLET_CUSTODY=1)
  target_link_libraries(xnuva_core_wallet PRIVATE profundus_wallet_keys)
  # The native custody bridge references chainstate and mempool functions.
  # The standalone wallet tool previously linked only the wallet archive.
  # Keep all custody code enabled and resolve the static archive dependency
  # without starting a node or changing the wallet tool's runtime interface.
  if(TARGET xnuva_wallet_tool)
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(xnuva_wallet_tool "$<LINK_GROUP:RESCAN,xnuva_core_wallet,xnuva_core_node>")
    else()
      target_link_libraries(xnuva_wallet_tool xnuva_core_node xnuva_core_wallet xnuva_core_node)
    endif()
  endif()
  target_compile_definitions(xnuva_core_node PRIVATE DENZUVE_QUANTUMSHIELD_WALLET_CANDIDATE=1)
endif()
