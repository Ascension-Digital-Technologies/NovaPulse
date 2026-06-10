cmake_minimum_required(VERSION 3.20)
project(NovaPulsePulseDancer VERSION 4.6.0 LANGUAGES C CXX)

find_package(OpenSSL QUIET)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NOVAPULSE_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)

add_library(novapulse_hot STATIC
    src/hot/hash.c
    src/hot/ring.c
    src/hot/slab.c
    src/hot/frame.c
    src/hot/metrics.c
    src/hot/affinity.c
    src/hot/router.c
    src/hot/linux.c
    src/hot/crypto.c
    src/hot/multisig.c
    src/hot/aggregate.c
    src/hot/proof.c
    src/hot/proof_backend.c
    src/hot/peer.c
    src/hot/discovery.c
    src/hot/cell.c
    src/hot/state.c
    src/hot/checkpoint.c
    src/hot/wan.c
    src/hot/stability.c
    src/hot/runtime.c
    src/hot/netfanout.c
    src/hot/txbatch.c
    src/hot/iouring.c
    src/hot/egress.c
    src/hot/qos.c
    src/hot/ingress.c
    src/hot/edge.c
)

target_include_directories(novapulse_hot PUBLIC include)
if(OpenSSL_FOUND)
    target_compile_definitions(novapulse_hot PUBLIC NP_USE_OPENSSL=1)
    target_link_libraries(novapulse_hot PUBLIC OpenSSL::Crypto)
endif()

target_compile_options(novapulse_hot PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<C_COMPILER_ID:MSVC>:/W4>
)

add_library(novapulse
    src/core/hash.cpp
    src/core/slab.cpp
    src/sim/sim.cpp
    src/sim/invariant.cpp
)

target_include_directories(novapulse PUBLIC include)
target_link_libraries(novapulse PUBLIC novapulse_hot)

target_compile_options(novapulse PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

if(NOVAPULSE_WARNINGS_AS_ERRORS)
    target_compile_options(novapulse_hot PRIVATE
        $<$<C_COMPILER_ID:GNU,Clang>:-Werror>
        $<$<C_COMPILER_ID:MSVC>:/WX>
    )
    target_compile_options(novapulse PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Werror>
        $<$<CXX_COMPILER_ID:MSVC>:/WX>
    )
endif()

add_executable(novasim apps/sim.cpp)
target_link_libraries(novasim PRIVATE novapulse)

add_executable(novanode apps/node.cpp)
target_link_libraries(novanode PRIVATE novapulse)

add_executable(novaflood apps/flooder.cpp)
target_link_libraries(novaflood PRIVATE novapulse)

add_executable(novakeygen apps/keygen.cpp)
target_link_libraries(novakeygen PRIVATE novapulse)

if(WIN32)
    target_link_libraries(novanode PRIVATE ws2_32)
    target_link_libraries(novaflood PRIVATE ws2_32)
endif()

add_executable(safetytest tests/safetytest.cpp)
target_link_libraries(safetytest PRIVATE novapulse)

add_executable(hotpathtest tests/hotpathtest.c)
target_link_libraries(hotpathtest PRIVATE novapulse_hot)

add_executable(certtest tests/certtest.cpp)
target_link_libraries(certtest PRIVATE novapulse)

add_executable(recoverytest tests/recoverytest.cpp)
target_link_libraries(recoverytest PRIVATE novapulse)

add_executable(cryptotest tests/cryptotest.c)
target_link_libraries(cryptotest PRIVATE novapulse_hot)

add_executable(aggregatetest tests/aggregatetest.c)
target_link_libraries(aggregatetest PRIVATE novapulse_hot)

add_executable(prooftest tests/prooftest.c)
target_link_libraries(prooftest PRIVATE novapulse_hot)

add_executable(proofbackendtest tests/proofbackendtest.c)
target_link_libraries(proofbackendtest PRIVATE novapulse_hot)

add_executable(novareplay apps/replay.cpp)
target_link_libraries(novareplay PRIVATE novapulse)

enable_testing()
add_test(NAME safetytest COMMAND safetytest)
add_test(NAME hotpathtest COMMAND hotpathtest)
add_test(NAME certtest COMMAND certtest)
add_test(NAME recoverytest COMMAND recoverytest)
add_test(NAME cryptotest COMMAND cryptotest)
add_test(NAME aggregatetest COMMAND aggregatetest)
add_test(NAME prooftest COMMAND prooftest)
add_test(NAME proofbackendtest COMMAND proofbackendtest)


add_executable(peertest tests/peertest.c)
target_link_libraries(peertest PRIVATE novapulse_hot)
add_test(NAME peertest COMMAND peertest)

add_executable(discoverytest tests/discoverytest.c)
target_link_libraries(discoverytest PRIVATE novapulse_hot)
add_test(NAME discoverytest COMMAND discoverytest)

add_executable(novasnapshot apps/snapshot.cpp)
target_link_libraries(novasnapshot PRIVATE novapulse)

add_executable(novasoakreport apps/soakreport.cpp)
target_link_libraries(novasoakreport PRIVATE novapulse)

add_executable(novapeers apps/peers.cpp)
target_link_libraries(novapeers PRIVATE novapulse)

add_executable(celltest tests/celltest.c)
target_link_libraries(celltest PRIVATE novapulse_hot)
add_test(NAME celltest COMMAND celltest)

add_executable(statetest tests/statetest.c)
target_link_libraries(statetest PRIVATE novapulse_hot)
add_test(NAME statetest COMMAND statetest)

add_executable(novacatchup apps/catchup.cpp)
target_link_libraries(novacatchup PRIVATE novapulse)

add_executable(novastate apps/state.cpp)
target_link_libraries(novastate PRIVATE novapulse)


add_executable(checkpointtest tests/checkpointtest.c)
target_link_libraries(checkpointtest PRIVATE novapulse_hot)
add_test(NAME checkpointtest COMMAND checkpointtest)

add_executable(novacheckpoint apps/checkpoint.cpp)
target_link_libraries(novacheckpoint PRIVATE novapulse)

add_executable(checkpointwiretest tests/checkpointwiretest.c)
target_link_libraries(checkpointwiretest PRIVATE novapulse_hot)
add_test(NAME checkpointwiretest COMMAND checkpointwiretest)

add_executable(wantest tests/wantest.c)
target_link_libraries(wantest PRIVATE novapulse_hot)
add_test(NAME wantest COMMAND wantest)
add_executable(stabilitytest tests/stabilitytest.c)
target_link_libraries(stabilitytest PRIVATE novapulse_hot)
add_test(NAME stabilitytest COMMAND stabilitytest)

add_executable(novafailurematrix apps/failurematrix.cpp)
target_link_libraries(novafailurematrix PRIVATE novapulse)


add_executable(linuxbatchtest tests/linuxbatchtest.c)
target_link_libraries(linuxbatchtest PRIVATE novapulse_hot)
add_test(NAME linuxbatchtest COMMAND linuxbatchtest)


add_executable(runtimetest tests/runtimetest.c)
target_link_libraries(runtimetest PRIVATE novapulse_hot)
add_test(NAME runtimetest COMMAND runtimetest)


add_executable(nettiletest tests/nettiletest.c)
target_link_libraries(nettiletest PRIVATE novapulse_hot)
add_test(NAME nettiletest COMMAND nettiletest)

add_executable(netfanouttest tests/netfanouttest.c)
target_link_libraries(netfanouttest PRIVATE novapulse_hot)
add_test(NAME netfanouttest COMMAND netfanouttest)

add_executable(novanetbench apps/netbench.cpp)
target_link_libraries(novanetbench PRIVATE novapulse)
if(WIN32)
    target_link_libraries(novanetbench PRIVATE ws2_32)
endif()


add_executable(txbatchtest tests/txbatchtest.c)
target_link_libraries(txbatchtest PRIVATE novapulse_hot)
add_test(NAME txbatchtest COMMAND txbatchtest)

add_executable(iouringtest tests/iouringtest.c)
target_link_libraries(iouringtest PRIVATE novapulse_hot)
add_test(NAME iouringtest COMMAND iouringtest)


add_executable(egresstest tests/egresstest.c)
target_link_libraries(egresstest PRIVATE novapulse_hot)
add_test(NAME egresstest COMMAND egresstest)

add_executable(qostest tests/qostest.c)
target_link_libraries(qostest PRIVATE novapulse_hot)
add_test(NAME qostest COMMAND qostest)


add_executable(ingresstest tests/ingresstest.c)
target_link_libraries(ingresstest PRIVATE novapulse_hot)
add_test(NAME ingresstest COMMAND ingresstest)

add_executable(edgetest tests/edgetest.c)
target_link_libraries(edgetest PRIVATE novapulse_hot)
add_test(NAME edgetest COMMAND edgetest)

add_executable(edgetabletest tests/edgetabletest.c)
target_link_libraries(edgetabletest PRIVATE novapulse_hot)
add_test(NAME edgetabletest COMMAND edgetabletest)

add_executable(novaedge apps/edgereport.cpp)
target_link_libraries(novaedge PRIVATE novapulse)

add_executable(invarianttest tests/invarianttest.cpp)
target_link_libraries(invarianttest PRIVATE novapulse)
add_test(NAME invarianttest COMMAND invarianttest)

add_executable(partitiontest tests/partitiontest.cpp)
target_link_libraries(partitiontest PRIVATE novapulse)
add_test(NAME partitiontest COMMAND partitiontest)

add_executable(byzantinematrixtest tests/byzantinematrixtest.cpp)
target_link_libraries(byzantinematrixtest PRIVATE novapulse)
add_test(NAME byzantinematrixtest COMMAND byzantinematrixtest)

add_executable(recoveryconvergencetest tests/recoveryconvergencetest.cpp)
target_link_libraries(recoveryconvergencetest PRIVATE novapulse)
add_test(NAME recoveryconvergencetest COMMAND recoveryconvergencetest)

add_executable(conflictcerttest tests/conflictcerttest.cpp)
target_link_libraries(conflictcerttest PRIVATE novapulse)
add_test(NAME conflictcerttest COMMAND conflictcerttest)

add_executable(multisigtest tests/multisigtest.c)
target_link_libraries(multisigtest PRIVATE novapulse_hot)
add_test(NAME multisigtest COMMAND multisigtest)
