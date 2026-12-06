cmake_minimum_required(VERSION 3.22)
project(QuantumShieldFuzz LANGUAGES C CXX)
find_package(OpenSSL 3.5 REQUIRED COMPONENTS Crypto)
if(NOT IS_DIRECTORY "${QS_SOURCE}/programme/modules" OR NOT IS_DIRECTORY "${SECP_SOURCE}")
  message(FATAL_ERROR "Exact pinned module and native secp sources required")
endif()
add_compile_options(-fsanitize=address,undefined,fuzzer-no-link -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
add_link_options(-fsanitize=address,undefined)
set(SECP256K1_ENABLE_MODULE_EXTRAKEYS ON CACHE BOOL "" FORCE)
set(SECP256K1_ENABLE_MODULE_SCHNORRSIG ON CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_EXHAUSTIVE_TESTS OFF CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_BENCHMARK OFF CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${SECP_SOURCE}" secp)
set(modules "${QS_SOURCE}/programme/modules")
add_executable(qs_fuzz qs_fuzz.cpp
  "${modules}/profundus-pq-provider/provider.cpp"
  "${modules}/profundus-protected-tx/protected_tx.cpp"
  "${modules}/profundus-validation/validation.cpp"
  "${modules}/profundus-wallet-keys/wallet_keys.cpp")
target_compile_features(qs_fuzz PRIVATE cxx_std_20)
target_include_directories(qs_fuzz PRIVATE
  "${modules}/profundus-pq-provider"
  "${modules}/profundus-protected-tx"
  "${modules}/profundus-validation"
  "${modules}/profundus-wallet-keys")
target_link_libraries(qs_fuzz PRIVATE secp256k1 OpenSSL::Crypto)
target_link_options(qs_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
