#include "novapulse/c/affinity.h"
#include "novapulse/c/aggregate.h"
#include "novapulse/c/proof.h"
#include "novapulse/c/proof_backend.h"
#include "novapulse/c/crypto.h"
#include "novapulse/c/discovery.h"
#include "novapulse/c/frame.h"
#include "novapulse/c/hash.h"
#include "novapulse/c/linux.h"
#include "novapulse/c/iouring.h"
#include "novapulse/c/egress.h"
#include "novapulse/c/ingress.h"
#include "novapulse/c/edge.h"
#include "novapulse/c/qos.h"
#include "novapulse/c/metrics.h"
#include "novapulse/c/netfanout.h"
#include "novapulse/c/peer.h"
#include "novapulse/c/ring.h"
#include "novapulse/c/router.h"
#include "novapulse/c/runtime.h"
#include "novapulse/c/checkpoint.h"
#include "novapulse/c/state.h"
#include "novapulse/c/txbatch.h"
#include "novapulse/c/wan.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
static constexpr SocketHandle InvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle InvalidSocket = -1;
#endif

namespace {

std::atomic_bool running{true};

constexpr uint32_t MaxPacketBytes = 2048u;
constexpr uint32_t MaxInlinePayload = 128u;
constexpr uint32_t SignatureBytes = NP_SIGNATURE_BYTES;
constexpr uint32_t AggregateTagBytes = NP_AGGREGATE_TAG_BYTES;
constexpr uint32_t MaxVerifyTiles = 8u;
constexpr uint32_t MaxLockTiles = 8u;
constexpr uint32_t MaxExecuteTiles = 8u;
constexpr uint32_t MaxNetTiles = 8u;
constexpr uint64_t RingSmall = 1024u;
constexpr uint64_t RingLarge = 8192u;

constexpr uint16_t NP_FRAME_EQUIVOCATION_PROOF = 12u;
constexpr uint16_t NP_FRAME_CONFLICT_PROOF = 13u;

struct Endpoint {
    std::string host = "127.0.0.1";
    uint16_t port = 0;
    sockaddr_in addr{};
};

struct FaultConfig {
    uint64_t dropEvery = 0;
    uint64_t corruptLockEvery = 0;
    uint64_t corruptProofEvery = 0;
    uint64_t delayNetUs = 0;
    bool equivocatePulse = false;
};

struct Config {
    uint16_t id = 0;
    uint16_t validators = 4;
    uint16_t faults = 1;
    uint16_t lanes = 6;
    uint64_t pulseMs = 40;
    uint64_t networkId = 1;
    uint64_t epoch = 1;
    uint64_t sessionNonce = 0;
    Endpoint bind;
    std::vector<Endpoint> peers;
    std::vector<Endpoint> receiptTargets;
    std::string peerConfigFile;
    std::string nodeConfigFile;
    Endpoint metricsBind;
    bool metricsHttp = false;
    Endpoint advertisedAddress;
    bool hasAdvertisedAddress = false;
    bool peerExchange = true;
    std::string discoveredPeerFile;
    int32_t quarantineScore = -500;
    uint64_t quarantineMs = 30000;
    uint64_t latencyQuarantineUs = 1500000;
    bool foreverMode = true;
    bool requireKnownPeers = false;
    int32_t peerThrottleScore = -250;
    std::string layout = "basic";
    uint32_t verifyTiles = 1;
    uint32_t lockTiles = 1;
    uint32_t executeTiles = 1;
    bool pinTiles = false;
    uint32_t pinBase = 0;
    bool requireDataAvailability = true;
    std::string walDir = "data";
    bool strictAuth = true;
    bool requireSignatures = false;
    bool replayWal = true;
    bool walSync = false;
    std::string keyFile;
    std::string genesisFile;
    std::string snapshotFile;
    uint64_t certBackfillEveryMs = 2000;
    uint64_t peerRefreshEveryMs = 1000;
    uint64_t checkpointEveryBatches = 10;
    np_keypair keypair{};
    bool hasKeypair = false;
    std::array<np_public_key, 64> validatorKeys{};
    std::array<bool, 64> hasValidatorKey{};
    bool linuxPerf = false;
    bool mlockWorkspace = false;
    bool udpBatch = false;
    uint32_t udpBatchSize = 32;
    uint32_t netRxTiles = 1;
    uint32_t netTxTiles = 1;
    uint32_t reuseportFanout = 1;
    uint32_t rxPacketBudget = 128;
    uint32_t txPacketBudget = 128;
    bool txSourceBatch = false;
    uint32_t txSourceBatchSize = 8;
    uint32_t txSourceBatchBytes = 64u * 1024u;
    uint64_t txSourceBatchDelayNs = 250000ull;
    bool iouringExperiment = false;
    uint32_t iouringQueueDepth = 128;
    bool iouringSqpoll = false;
    bool peerEgressQueues = false;
    uint32_t egressGroupSize = 32;
    uint32_t egressPeerPacketBudget = 256;
    uint32_t egressPeerByteBudget = 1024u * 1024u;
    int32_t egressThrottleScore = -500;
    uint32_t egressFairnessQuantum = 8;
    bool transportQos = false;
    uint32_t qosMaxTokens = 1024;
    uint32_t qosRefillPerTick = 64;
    uint32_t qosCongestionLow = 256;
    uint32_t qosCongestionHigh = 1024;
    int32_t qosLowPriorityDropScore = -250;
    bool ingressProtection = false;
    uint32_t ingressMaxTokens = 2048;
    uint32_t ingressRefillPerTick = 128;
    uint32_t ingressQueueHigh = 4096;
    uint32_t ingressMalformedBurst = 32;
    int32_t ingressLowScoreDrop = -300;
    bool ingressQuarantineUnknown = false;
    uint64_t ingressQuarantineMs = 30000;
    bool edgeGuard = false;
    int32_t edgeQuarantineScore = -1000;
    int32_t edgePenaltyQuarantineScore = -250;
    uint64_t edgeQuarantineMs = 30000;
    uint32_t edgeDecayPerTick = 2;
    std::string edgeWalFile;
    bool edgePeerState = false;
    bool edgeReloadQuarantine = true;
    bool edgeAwareRouting = false;
    std::string edgeReportFile;
    bool numaAware = false;
    uint32_t preferredNumaNode = 0;
    bool kernelBypassBoundary = false;
    bool ioUringUdp = false;
    bool afxdp = false;
    bool hugeWorkspace = false;
    uint64_t hugeWorkspaceBytes = 64ull * 1024ull * 1024ull;
    int busyPollUs = 0;
    int socketRecvBuf = 4 * 1024 * 1024;
    int socketSendBuf = 4 * 1024 * 1024;
    FaultConfig faultsMode{};
    uint16_t proofBackend = NP_PROOF_BACKEND_COMPACT_TAG;
};

struct TxPayload {
    uint64_t batch;
    uint64_t txCount;
    uint64_t clientSendNs;
    uint64_t cell;
    uint64_t payloadRoot;
    uint32_t txClass;       // 0 green, 1 yellow, 2 red
    uint32_t reserved;
};
static_assert(sizeof(TxPayload) <= MaxInlinePayload);

struct CertPayload {
    uint64_t batch;
    uint64_t txCount;
    uint64_t clientSendNs;
    uint64_t finalizedNs;
    uint64_t signers;
    uint64_t digestLow;
    uint64_t digestHigh;
    uint64_t cell;
    uint32_t reason;
    uint16_t proofVersion;
    uint16_t proofKind;
    uint8_t aggregateTag[AggregateTagBytes];
};
static_assert(sizeof(CertPayload) <= MaxInlinePayload);

struct RecoveryPayload {
    uint64_t batch;
    uint64_t cell;
    uint64_t digestLow;
    uint64_t digestHigh;
    uint64_t observedLow;
    uint64_t observedHigh;
    uint32_t reason;
    uint32_t signer;
};
static_assert(sizeof(RecoveryPayload) <= MaxInlinePayload);

struct CheckpointPayload {
    uint64_t epoch;
    uint64_t sequence;
    uint64_t fromBatch;
    uint64_t toBatch;
    uint64_t stateRootLow;
    uint64_t stateRootHigh;
    uint64_t certRootLow;
    uint64_t certRootHigh;
    uint64_t checkpointRootLow;
    uint64_t checkpointRootHigh;
    uint64_t totalTx;
    uint64_t signerBitmap;
};
static_assert(sizeof(CheckpointPayload) <= MaxInlinePayload);

struct PeerAdvertPayload {
    uint64_t network;
    uint64_t epoch;
    uint64_t sessionNonce;
    uint64_t sentNs;
    uint64_t discoveryDigest;
    uint64_t identityDigest;
    uint64_t capabilities;
    uint32_t advertisedIpBe;
    uint16_t advertisedPort;
    uint16_t validatorId;
    uint16_t metricsPort;
    uint16_t qualityHint;
    int32_t scoreHint;
};
static_assert(sizeof(PeerAdvertPayload) <= MaxInlinePayload);


CheckpointPayload ToCheckpointPayload(const np_checkpoint_record& record) {
    CheckpointPayload payload{};
    payload.epoch = record.epoch;
    payload.sequence = record.sequence;
    payload.fromBatch = record.from_batch;
    payload.toBatch = record.to_batch;
    payload.stateRootLow = record.state_root_low;
    payload.stateRootHigh = record.state_root_high;
    payload.certRootLow = record.cert_root_low;
    payload.certRootHigh = record.cert_root_high;
    payload.checkpointRootLow = record.checkpoint_root_low;
    payload.checkpointRootHigh = record.checkpoint_root_high;
    payload.totalTx = record.total_tx;
    payload.signerBitmap = record.signer_bitmap;
    return payload;
}

np_checkpoint_record FromCheckpointPayload(const CheckpointPayload& payload) {
    np_checkpoint_record record{};
    record.epoch = payload.epoch;
    record.sequence = payload.sequence;
    record.from_batch = payload.fromBatch;
    record.to_batch = payload.toBatch;
    record.state_root_low = payload.stateRootLow;
    record.state_root_high = payload.stateRootHigh;
    record.cert_root_low = payload.certRootLow;
    record.cert_root_high = payload.certRootHigh;
    record.checkpoint_root_low = payload.checkpointRootLow;
    record.checkpoint_root_high = payload.checkpointRootHigh;
    record.total_tx = payload.totalTx;
    record.signer_bitmap = payload.signerBitmap;
    return record;
}

struct NetPacket {
    uint32_t size;
    uint32_t fromIp;
    uint16_t fromPort;
    uint8_t bytes[MaxPacketBytes];
};

struct FramePacket {
    np_frame_header header;
    uint32_t payloadSize;
    uint32_t signedSize;
    bool hasSignature = false;
    uint32_t fromIp;
    uint16_t fromPort;
    uint8_t payload[MaxInlinePayload];
    uint8_t signature[SignatureBytes];
};

struct TxEvent {
    np_frame_header source;
    TxPayload payload;
    uint32_t fromIp;
    uint16_t fromPort;
};

struct LockRequest {
    np_frame_header source;
    TxPayload payload;
};

struct LockEvent {
    np_frame_header lock;
    TxPayload payload;
};

struct RecoveryEvent {
    RecoveryPayload payload;
    uint16_t lane;
    uint16_t kind = 0;
    uint64_t pulse;
};

struct FinalityEvent {
    CertPayload cert;
    uint16_t lane;
};

struct ExecuteEvent {
    CertPayload cert;
    uint16_t lane;
};

struct NetOut {
    np_frame_header header;
    uint32_t payloadSize;
    uint32_t targetMask; // bit0 peers, bit1 receipts
    bool forceUnsigned = false;
    uint8_t payload[MaxInlinePayload];
};

struct CertKey {
    uint64_t low = 0;
    uint64_t high = 0;
    uint64_t batch = 0;
    uint16_t lane = 0;
    bool operator==(const CertKey& other) const noexcept {
        return low == other.low && high == other.high && batch == other.batch && lane == other.lane;
    }
};

struct CertKeyHash {
    std::size_t operator()(const CertKey& key) const noexcept {
        const uint64_t value = np_mix64(key.low ^ np_mix64(key.high) ^ np_mix64(key.batch) ^ key.lane);
        return static_cast<std::size_t>(value);
    }
};

struct CellKey {
    uint64_t epoch = 0;
    uint64_t pulse = 0;
    uint16_t lane = 0;
    uint64_t cell = 0;
    bool operator==(const CellKey& other) const noexcept {
        return epoch == other.epoch && pulse == other.pulse && lane == other.lane && cell == other.cell;
    }
};

struct CellKeyHash {
    std::size_t operator()(const CellKey& key) const noexcept {
        return static_cast<std::size_t>(np_mix64(key.epoch ^ np_mix64(key.pulse) ^ np_mix64(key.cell) ^ key.lane));
    }
};

struct RecoveryKey {
    uint64_t batch = 0;
    uint64_t cell = 0;
    uint16_t lane = 0;
    uint32_t reason = 0;
    bool operator==(const RecoveryKey& other) const noexcept {
        return batch == other.batch && cell == other.cell && lane == other.lane && reason == other.reason;
    }
};

struct RecoveryKeyHash {
    std::size_t operator()(const RecoveryKey& key) const noexcept {
        return static_cast<std::size_t>(np_mix64(key.batch ^ np_mix64(key.cell) ^ (static_cast<uint64_t>(key.lane) << 16u) ^ key.reason));
    }
};

struct RecoveryVoteState {
    uint64_t signers = 0;
    bool certified = false;
};

struct ReplayState {
    std::unordered_set<uint64_t> certKeys;
    uint64_t certsLoaded = 0;
    uint64_t txFinalized = 0;
    uint64_t duplicateKeys = 0;
};

struct CertState {
    uint64_t signers = 0;
    uint64_t txCount = 0;
    uint64_t clientSendNs = 0;
    uint64_t cell = 0;
    bool certified = false;
};

struct NodeCounters {
    std::atomic_uint_fast64_t rxPackets{0};
    std::atomic_uint_fast64_t txPackets{0};
    std::atomic_uint_fast64_t rxPulses{0};
    std::atomic_uint_fast64_t txPulses{0};
    std::atomic_uint_fast64_t rxLocks{0};
    std::atomic_uint_fast64_t txLocks{0};
    std::atomic_uint_fast64_t rxCerts{0};
    std::atomic_uint_fast64_t txCerts{0};
    std::atomic_uint_fast64_t txAccepted{0};
    std::atomic_uint_fast64_t txFinalized{0};
    std::atomic_uint_fast64_t txExecuted{0};
    std::atomic_uint_fast64_t certificates{0};
    std::atomic_uint_fast64_t finalReceipts{0};
    std::atomic_uint_fast64_t dataOk{0};
    std::atomic_uint_fast64_t dataMissing{0};
    std::atomic_uint_fast64_t yellowFallback{0};
    std::atomic_uint_fast64_t redRejected{0};
    std::atomic_uint_fast64_t hotCellConflicts{0};
    std::atomic_uint_fast64_t incompatibleLocks{0};
    std::atomic_uint_fast64_t duplicateLocks{0};
    std::atomic_uint_fast64_t equivocationProofs{0};
    std::atomic_uint_fast64_t recoveryFrames{0};
    std::atomic_uint_fast64_t recoveryVotes{0};
    std::atomic_uint_fast64_t recoveryCertificates{0};
    std::atomic_uint_fast64_t invalidSigners{0};
    std::atomic_uint_fast64_t missingSignatures{0};
    std::atomic_uint_fast64_t invalidSignatures{0};
    std::atomic_uint_fast64_t peerHellos{0};
    std::atomic_uint_fast64_t txPeerHellos{0};
    std::atomic_uint_fast64_t peerGoodFrames{0};
    std::atomic_uint_fast64_t peerBadFrames{0};
    std::atomic_uint_fast64_t peerThrottled{0};
    std::atomic_uint_fast64_t knownPeerRejects{0};
    std::atomic_uint_fast64_t frameReplayRejects{0};
    std::atomic_uint_fast64_t repairRequests{0};
    std::atomic_uint_fast64_t repairResponses{0};
    std::atomic_uint_fast64_t invalidCertificates{0};
    std::atomic_uint_fast64_t replayRejects{0};
    std::atomic_uint_fast64_t duplicateCertificates{0};
    std::atomic_uint_fast64_t certIndexEntries{0};
    std::atomic_uint_fast64_t replayLoaded{0};
    std::atomic_uint_fast64_t replayTxFinalized{0};
    std::atomic_uint_fast64_t aggregateTagsBuilt{0};
    std::atomic_uint_fast64_t aggregateTagsInvalid{0};
    std::atomic_uint_fast64_t quorumProofsBuilt{0};
    std::atomic_uint_fast64_t quorumProofsInvalid{0};
    std::atomic_uint_fast64_t certGossipDuplicates{0};
    std::atomic_uint_fast64_t certRepairRequests{0};
    std::atomic_uint_fast64_t snapshotKeysLoaded{0};
    std::atomic_uint_fast64_t discoveryDigest{0};
    std::atomic_uint_fast64_t metricsHttpRequests{0};
    std::atomic_uint_fast64_t metricsHttpErrors{0};
    std::atomic_uint_fast64_t configReloads{0};
    std::atomic_uint_fast64_t linuxTuneOk{0};
    std::atomic_uint_fast64_t udpBatchRecvCalls{0};
    std::atomic_uint_fast64_t udpBatchRecvPackets{0};
    std::atomic_uint_fast64_t udpBatchSendCalls{0};
    std::atomic_uint_fast64_t udpBatchSendPackets{0};
    std::atomic_uint_fast64_t hugeWorkspaceOk{0};
    std::atomic_uint_fast64_t reuseportOk{0};
    std::atomic_uint_fast64_t netRxTilesStarted{0};
    std::atomic_uint_fast64_t netTxTilesStarted{0};
    std::atomic_uint_fast64_t netRxSockets{0};
    std::atomic_uint_fast64_t netTxSockets{0};
    std::atomic_uint_fast64_t ingressFanoutPicks{0};
    std::atomic_uint_fast64_t egressFanoutPicks{0};
    std::atomic_uint_fast64_t egressRings{0};
    std::atomic_uint_fast64_t ingressRings{0};
    std::atomic_uint_fast64_t netFanoutDigest{0};
    std::atomic_uint_fast64_t txDrainRounds{0};
    std::atomic_uint_fast64_t txSourceBatchFrames{0};
    std::atomic_uint_fast64_t txSourceBatchFlushes{0};
    std::atomic_uint_fast64_t txSourceBatchDigest{0};
    std::atomic_uint_fast64_t iouringPlanDigest{0};
    std::atomic_uint_fast64_t iouringBoundaryOnly{0};
    std::atomic_uint_fast64_t egressPeerQueues{0};
    std::atomic_uint_fast64_t egressGroupedPackets{0};
    std::atomic_uint_fast64_t egressGroupFlushes{0};
    std::atomic_uint_fast64_t egressPeerDrops{0};
    std::atomic_uint_fast64_t egressPeerThrottles{0};
    std::atomic_uint_fast64_t egressFairRounds{0};
    std::atomic_uint_fast64_t egressPlanDigest{0};
    std::atomic_uint_fast64_t iouringPrototypeAttempts{0};
    std::atomic_uint_fast64_t qosAllowed{0};
    std::atomic_uint_fast64_t qosDropped{0};
    std::atomic_uint_fast64_t qosCongested{0};
    std::atomic_uint_fast64_t qosDigest{0};
    std::atomic_uint_fast64_t ingressAllowed{0};
    std::atomic_uint_fast64_t ingressDropped{0};
    std::atomic_uint_fast64_t ingressMalformed{0};
    std::atomic_uint_fast64_t ingressUnknownRejects{0};
    std::atomic_uint_fast64_t ingressQuarantined{0};
    std::atomic_uint_fast64_t ingressLowScoreDrops{0};
    std::atomic_uint_fast64_t ingressQueueDrops{0};
    std::atomic_uint_fast64_t ingressTokenDrops{0};
    std::atomic_uint_fast64_t ingressDigest{0};
    std::atomic_uint_fast64_t edgeEvents{0};
    std::atomic_uint_fast64_t edgePenalties{0};
    std::atomic_uint_fast64_t edgeQuarantined{0};
    std::atomic_uint_fast64_t edgeScore{0};
    std::atomic_uint_fast64_t edgePersistWrites{0};
    std::atomic_uint_fast64_t edgeDigest{0};
    std::atomic_uint_fast64_t edgePeerStates{0};
    std::atomic_uint_fast64_t edgeReloads{0};
    std::atomic_uint_fast64_t edgeRouteDecisions{0};
    std::atomic_uint_fast64_t edgeWorstScore{0};
    std::atomic_uint_fast64_t runtimePlanDigest{0};
    std::atomic_uint_fast64_t runtimePlanTiles{0};
    std::atomic_uint_fast64_t runtimeRingBytes{0};
    std::atomic_uint_fast64_t runtimeSlabBytes{0};
    std::atomic_uint_fast64_t ioUringSelected{0};
    std::atomic_uint_fast64_t afxdpSelected{0};
    std::atomic_uint_fast64_t decodeDrops{0};
    std::atomic_uint_fast64_t sendDrops{0};
    std::atomic_uint_fast64_t verifyDrops{0};
    std::atomic_uint_fast64_t faultDrops{0};
    std::atomic_uint_fast64_t corruptLocks{0};
    std::atomic_uint_fast64_t corruptProofs{0};
    std::atomic_uint_fast64_t unsupportedProofs{0};
    std::atomic_uint_fast64_t equivocatedPulses{0};
    std::atomic_uint_fast64_t currentPulse{0};
    std::atomic_uint_fast64_t checkpointsBuilt{0};
    std::atomic_uint_fast64_t checkpointVotes{0};
    std::atomic_uint_fast64_t checkpointCertificates{0};
    std::atomic_uint_fast64_t checkpointFramesTx{0};
    std::atomic_uint_fast64_t checkpointFramesRx{0};
    std::atomic_uint_fast64_t checkpointGossip{0};
    std::atomic_uint_fast64_t checkpointInvalid{0};
    std::atomic_uint_fast64_t checkpointPruneHints{0};
    std::atomic_uint_fast64_t peerAdvertises{0};
    std::atomic_uint_fast64_t peerStatusFrames{0};
    std::atomic_uint_fast64_t peerIdentityRejects{0};
    std::atomic_uint_fast64_t peerQuarantined{0};
    std::atomic_uint_fast64_t peerExcellent{0};
    std::atomic_uint_fast64_t peerGood{0};
    std::atomic_uint_fast64_t peerFair{0};
    std::atomic_uint_fast64_t peerBadQuality{0};
    std::atomic_uint_fast64_t peerExchangeWrites{0};
};

struct TileMetrics {
    np_tile_metrics net{};
    np_tile_metrics parse{};
    std::array<np_tile_metrics, MaxVerifyTiles> verify{};
    np_tile_metrics data{};
    np_tile_metrics pulse{};
    std::array<np_tile_metrics, MaxLockTiles> lock{};
    np_tile_metrics cert{};
    np_tile_metrics finality{};
    np_tile_metrics recover{};
    std::array<np_tile_metrics, MaxExecuteTiles> execute{};
};

struct Rings {
    std::array<np_ring, MaxNetTiles> netToParse{};
    std::array<np_ring, MaxVerifyTiles> parseToVerify{};
    std::array<np_ring, MaxVerifyTiles> verifyToData{};
    std::array<np_ring, MaxVerifyTiles> verifyToCert{};
    std::array<np_ring, MaxVerifyTiles> verifyToFinality{};
    std::array<np_ring, MaxVerifyTiles> verifyToRecover{};
    np_ring dataToPulse{};
    std::array<np_ring, MaxLockTiles> pulseToLock{};
    std::array<np_ring, MaxLockTiles> lockToCert{};
    std::array<np_ring, MaxLockTiles> lockToRecover{};
    np_ring certToFinality{};
    std::array<np_ring, MaxNetTiles> certToNet{};
    std::array<np_ring, MaxNetTiles> finalityToNet{};
    std::array<np_ring, MaxExecuteTiles> finalityToExecute{};
    std::array<np_ring, MaxNetTiles> recoverToNet{};
    std::array<np_ring, MaxNetTiles> checkpointToNet{};
    std::array<np_ring, MaxNetTiles> pulseToNet{};
    std::array<std::array<np_ring, MaxNetTiles>, MaxLockTiles> lockToNet{};
};

struct RingStorage {
    std::array<std::vector<NetPacket>, MaxNetTiles> netToParse{};
    std::array<std::vector<FramePacket>, MaxVerifyTiles> parseToVerify{};
    std::array<std::vector<TxEvent>, MaxVerifyTiles> verifyToData{};
    std::array<std::vector<LockEvent>, MaxVerifyTiles> verifyToCert{};
    std::array<std::vector<FinalityEvent>, MaxVerifyTiles> verifyToFinality{};
    std::array<std::vector<RecoveryEvent>, MaxVerifyTiles> verifyToRecover{};
    std::vector<TxEvent> dataToPulse{RingLarge};
    std::array<std::vector<LockRequest>, MaxLockTiles> pulseToLock{};
    std::array<std::vector<LockEvent>, MaxLockTiles> lockToCert{};
    std::array<std::vector<RecoveryEvent>, MaxLockTiles> lockToRecover{};
    std::vector<FinalityEvent> certToFinality{RingLarge};
    std::array<std::vector<NetOut>, MaxNetTiles> certToNet{};
    std::array<std::vector<NetOut>, MaxNetTiles> finalityToNet{};
    std::array<std::vector<ExecuteEvent>, MaxExecuteTiles> finalityToExecute{};
    std::array<std::vector<NetOut>, MaxNetTiles> recoverToNet{};
    std::array<std::vector<NetOut>, MaxNetTiles> checkpointToNet{};
    std::array<std::vector<NetOut>, MaxNetTiles> pulseToNet{};
    std::array<std::array<std::vector<NetOut>, MaxNetTiles>, MaxLockTiles> lockToNet{};

    RingStorage() {
        for (auto& item : netToParse) item.resize(RingLarge);
        for (auto& item : parseToVerify) item.resize(RingLarge);
        for (auto& item : verifyToData) item.resize(RingLarge);
        for (auto& item : verifyToCert) item.resize(RingLarge);
        for (auto& item : verifyToFinality) item.resize(RingLarge);
        for (auto& item : verifyToRecover) item.resize(RingLarge);
        for (auto& item : pulseToLock) item.resize(RingLarge);
        for (auto& item : lockToCert) item.resize(RingLarge);
        for (auto& item : lockToRecover) item.resize(RingLarge);
        for (auto& item : finalityToExecute) item.resize(RingLarge);
        for (auto& item : certToNet) item.resize(RingLarge);
        for (auto& item : finalityToNet) item.resize(RingLarge);
        for (auto& item : recoverToNet) item.resize(RingLarge);
        for (auto& item : checkpointToNet) item.resize(RingLarge);
        for (auto& item : pulseToNet) item.resize(RingSmall);
        for (auto& lockArray : lockToNet) for (auto& item : lockArray) item.resize(RingLarge);
    }
};

std::string ToHex(const uint8_t* bytes, uint32_t size) {
    std::string out;
    out.resize(static_cast<std::size_t>(size) * 2u);
    if (!np_crypto_hex_encode(bytes, size, out.data(), static_cast<uint32_t>(out.size() + 1u))) return {};
    return out;
}

std::array<uint8_t, 64> ValidatorKeyMask(const Config& config) {
    std::array<uint8_t, 64> mask{};
    for (uint32_t i = 0; i < mask.size(); ++i) mask[i] = config.hasValidatorKey[i] ? 1u : 0u;
    return mask;
}

struct WalWriter {
    std::mutex mutex;
    bool syncEveryWrite = false;
    std::ofstream locks;
    std::ofstream certs;
    std::ofstream evidence;
    std::ofstream certIndex;
    std::ofstream recoveryCerts;
    std::ofstream stateDeltas;
    std::ofstream recoveryFinals;
    std::ofstream checkpoints;
    std::ofstream checkpointVotesWal;
    std::ofstream checkpointCertsWal;
    std::ofstream checkpointPruneWal;
    std::array<np_state_lane, NP_STATE_MAX_LANES> checkpointLanes{};
    uint64_t checkpointSeq = 0;
    uint64_t checkpointFromBatch = 1;
    uint64_t checkpointCertLow = 0xC3A5C85C97CB3127ull;
    uint64_t checkpointCertHigh = 0xB492B66FBE98F273ull;
    uint64_t checkpointEveryBatches = 10;
    uint64_t checkpointEpoch = 1;
    uint16_t checkpointLanesCount = 6;
    uint16_t checkpointValidators = 4;

    void open(const Config& config) {
        syncEveryWrite = config.walSync;
        std::filesystem::create_directories(config.walDir);
        const std::string prefix = config.walDir + "/validator-" + std::to_string(config.id) + "-";
        locks.open(prefix + "locks.wal", std::ios::app);
        certs.open(prefix + "certs.wal", std::ios::app);
        evidence.open(prefix + "evidence.wal", std::ios::app);
        certIndex.open(prefix + "cert-index.wal", std::ios::app);
        recoveryCerts.open(prefix + "recovery-certs.wal", std::ios::app);
        stateDeltas.open(prefix + "state-deltas.wal", std::ios::app);
        recoveryFinals.open(prefix + "recovery-finals.wal", std::ios::app);
        checkpoints.open(prefix + "checkpoints.wal", std::ios::app);
        checkpointVotesWal.open(prefix + "checkpoint-votes.wal", std::ios::app);
        checkpointCertsWal.open(prefix + "checkpoint-certs.wal", std::ios::app);
        checkpointPruneWal.open(prefix + "checkpoint-prune.wal", std::ios::app);
        checkpointEveryBatches = config.checkpointEveryBatches;
        checkpointEpoch = config.epoch;
        checkpointLanesCount = config.lanes;
        checkpointValidators = config.validators;
        for (uint32_t i = 0; i < checkpointLanes.size(); ++i) np_state_lane_init(&checkpointLanes[i]);
    }

    void flushIfNeeded(std::ofstream& out) { if (syncEveryWrite) out.flush(); }

    void lockLine(const LockEvent& ev) {
        std::lock_guard<std::mutex> guard(mutex);
        locks << ev.lock.epoch << ',' << ev.lock.pulse << ',' << ev.lock.lane << ',' << ev.payload.batch << ','
              << ev.payload.cell << ',' << ev.lock.digest_low << ',' << ev.lock.digest_high << ',' << ev.lock.flags << '\n';
        flushIfNeeded(locks);
    }

    void certLine(const CertPayload& cert, uint16_t lane) {
        std::lock_guard<std::mutex> guard(mutex);
        certs << lane << ',' << cert.batch << ',' << cert.txCount << ',' << cert.signers << ','
              << cert.digestLow << ',' << cert.digestHigh << ',' << cert.cell << ',' << cert.finalizedNs << ',' << ToHex(cert.aggregateTag, AggregateTagBytes) << '\n';
        flushIfNeeded(certs);
    }

    void certIndexLine(const CertPayload& cert, uint16_t lane, uint64_t replayKey) {
        std::lock_guard<std::mutex> guard(mutex);
        certIndex << replayKey << ',' << lane << ',' << cert.batch << ',' << cert.signers << ','
                  << cert.digestLow << ',' << cert.digestHigh << ',' << cert.cell << ',' << ToHex(cert.aggregateTag, AggregateTagBytes) << '\n';
        flushIfNeeded(certIndex);
    }

    void recoveryCertLine(const RecoveryPayload& ev, uint16_t lane, uint64_t signers) {
        std::lock_guard<std::mutex> guard(mutex);
        recoveryCerts << lane << ',' << ev.batch << ',' << ev.cell << ',' << ev.reason << ',' << signers << ','
                      << ev.digestLow << ',' << ev.digestHigh << '\n';
        flushIfNeeded(recoveryCerts);
    }

    void evidenceLine(const RecoveryPayload& ev, uint16_t lane, uint64_t pulse) {
        std::lock_guard<std::mutex> guard(mutex);
        evidence << lane << ',' << pulse << ',' << ev.batch << ',' << ev.cell << ',' << ev.reason << ','
                 << ev.digestLow << ',' << ev.digestHigh << ',' << ev.observedLow << ',' << ev.observedHigh << ',' << ev.signer << '\n';
        flushIfNeeded(evidence);
    }

    bool stateDeltaLine(const CertPayload& cert, uint16_t lane, uint16_t op, uint32_t flags, np_checkpoint_record* checkpointOut = nullptr) {
        std::lock_guard<std::mutex> guard(mutex);
        stateDeltas << lane << ',' << cert.batch << ',' << cert.txCount << ',' << cert.cell << ','
                    << cert.digestLow << ',' << cert.digestHigh << ',' << op << ',' << flags << '\n';
        flushIfNeeded(stateDeltas);
        np_state_delta delta{};
        delta.lane = lane; delta.op = op; delta.flags = flags; delta.batch = cert.batch; delta.cell = cert.cell;
        delta.tx_count = cert.txCount; delta.digest_low = cert.digestLow; delta.digest_high = cert.digestHigh;
        if (lane < checkpointLanesCount && lane < checkpointLanes.size()) np_state_apply_delta(&checkpointLanes[lane], &delta);
        checkpointCertLow = np_mix64(checkpointCertLow ^ cert.batch ^ (static_cast<uint64_t>(lane) << 32u) ^ cert.cell);
        checkpointCertHigh = np_mix64(checkpointCertHigh ^ cert.txCount ^ cert.digestLow ^ cert.digestHigh);
        if (checkpointEveryBatches > 0 && cert.batch > 0 && (cert.batch % checkpointEveryBatches) == 0) {
            np_state_checkpoint state{};
            np_state_checkpoint_build(checkpointLanes.data(), checkpointLanesCount, ++checkpointSeq, &state);
            np_checkpoint_record record{};
            const uint64_t signerBitmap = checkpointValidators >= 64 ? ~0ull : ((1ull << checkpointValidators) - 1ull);
            np_checkpoint_record_build(checkpointEpoch, checkpointSeq, checkpointFromBatch, cert.batch, &state, checkpointCertLow, checkpointCertHigh, signerBitmap, &record);
            checkpoints << record.sequence << ',' << record.from_batch << ',' << record.to_batch << ','
                        << record.state_root_low << ',' << record.state_root_high << ','
                        << record.cert_root_low << ',' << record.cert_root_high << ','
                        << record.checkpoint_root_low << ',' << record.checkpoint_root_high << ','
                        << record.signer_bitmap << ',' << record.total_tx << '\n';
            flushIfNeeded(checkpoints);
            checkpointFromBatch = cert.batch + 1;
            if (checkpointOut != nullptr) *checkpointOut = record;
            return true;
        }
        return false;
    }

    void checkpointVoteLine(const CheckpointPayload& payload, uint16_t signer) {
        std::lock_guard<std::mutex> guard(mutex);
        checkpointVotesWal << payload.sequence << ',' << payload.fromBatch << ',' << payload.toBatch << ','
                           << payload.checkpointRootLow << ',' << payload.checkpointRootHigh << ',' << signer << '\n';
        flushIfNeeded(checkpointVotesWal);
    }

    void checkpointCertLine(const CheckpointPayload& payload) {
        std::lock_guard<std::mutex> guard(mutex);
        checkpointCertsWal << payload.sequence << ',' << payload.fromBatch << ',' << payload.toBatch << ','
                           << payload.checkpointRootLow << ',' << payload.checkpointRootHigh << ','
                           << payload.signerBitmap << ',' << payload.totalTx << '\n';
        flushIfNeeded(checkpointCertsWal);
    }

    void checkpointPruneLine(const CheckpointPayload& payload) {
        std::lock_guard<std::mutex> guard(mutex);
        checkpointPruneWal << payload.sequence << ',' << payload.toBatch << ','
                           << payload.checkpointRootLow << ',' << payload.checkpointRootHigh << '\n';
        flushIfNeeded(checkpointPruneWal);
    }

    void recoveryFinalLine(const RecoveryPayload& ev, uint16_t lane, uint64_t signers) {
        std::lock_guard<std::mutex> guard(mutex);
        recoveryFinals << lane << ',' << ev.batch << ',' << ev.cell << ',' << ev.reason << ',' << signers << ','
                       << ev.digestLow << ',' << ev.digestHigh << '\n';
        flushIfNeeded(recoveryFinals);
    }
};

void OnSignal(int) { running.store(false, std::memory_order_relaxed); }

uint64_t NowNs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint16_t PopCount64(uint64_t value);
uint16_t Quorum(const Config& config) { return static_cast<uint16_t>(2u * config.faults + 1u); }

uint64_t ValidatorMask(const Config& config) {
    if (config.validators >= 64u) return UINT64_MAX;
    return (UINT64_C(1) << config.validators) - 1u;
}

bool IsValidSigner(const Config& config, uint16_t signer) {
    return signer < config.validators && signer < 64u;
}

bool IsValidatorFrame(uint16_t kind) {
    return kind == NP_FRAME_DATA_REQUEST || kind == NP_FRAME_DATA_SHARD || kind == NP_FRAME_PEER_HELLO || kind == NP_FRAME_PEER_STATUS || kind == NP_FRAME_PULSE || kind == NP_FRAME_CELL_LOCK || kind == NP_FRAME_CERT ||
           kind == NP_FRAME_RECOVERY || kind == NP_FRAME_RECOVERY_VOTE || kind == NP_FRAME_RECOVERY_CERT ||
           kind == NP_FRAME_EQUIVOCATION_PROOF || kind == NP_FRAME_CONFLICT_PROOF || kind == NP_FRAME_FINAL_RECEIPT ||
           kind == NP_FRAME_CHECKPOINT_FRAME || kind == NP_FRAME_CHECKPOINT_VOTE || kind == NP_FRAME_CHECKPOINT_CERT || kind == NP_FRAME_CHECKPOINT_PRUNE_HINT;
}

bool ValidateSignerBitmap(const Config& config, uint64_t signers) {
    return signers != 0u && (signers & ~ValidatorMask(config)) == 0u && PopCount64(signers) >= Quorum(config);
}

uint32_t EndpointKey(uint32_t ip, uint16_t port) {
    return ip ^ (static_cast<uint32_t>(port) << 16u) ^ static_cast<uint32_t>(port);
}

uint32_t EndpointKey(const Endpoint& endpoint) {
    return EndpointKey(endpoint.addr.sin_addr.s_addr, ntohs(endpoint.addr.sin_port));
}

uint64_t ReplayKeyForCert(const CertPayload& cert, uint16_t lane) {
    return np_mix64(cert.batch ^ np_mix64(cert.digestLow) ^ np_mix64(cert.digestHigh) ^ (static_cast<uint64_t>(lane) << 48u));
}

std::vector<std::string> SplitCsv(const std::string& line) {
    std::vector<std::string> out;
    std::string part;
    std::istringstream in(line);
    while (std::getline(in, part, ',')) out.push_back(part);
    return out;
}

ReplayState LoadReplayState(const Config& config) {
    ReplayState replay{};
    if (!config.replayWal) return replay;
    const std::string prefix = config.walDir + "/validator-" + std::to_string(config.id) + "-";
    {
        std::ifstream in(prefix + "cert-index.wal");
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            const auto parts = SplitCsv(line);
            if (parts.empty()) continue;
            const uint64_t key = std::stoull(parts[0]);
            if (!replay.certKeys.insert(key).second) ++replay.duplicateKeys;
        }
    }
    {
        std::ifstream in(prefix + "certs.wal");
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            const auto parts = SplitCsv(line);
            if (parts.size() < 3u) continue;
            replay.txFinalized += std::stoull(parts[2]);
            ++replay.certsLoaded;
        }
    }
    if (!config.snapshotFile.empty()) {
        std::ifstream in(config.snapshotFile);
        std::string line;
        while (std::getline(in, line)) {
            while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
            std::size_t start = 0;
            while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) ++start;
            if (start != 0u) line.erase(0, start);
            if (line.rfind("key=", 0) == 0) {
                const uint64_t key = std::stoull(line.substr(4));
                if (!replay.certKeys.insert(key).second) ++replay.duplicateKeys;
            } else if (line.rfind("tx_finalized=", 0) == 0 && replay.txFinalized == 0u) {
                replay.txFinalized = std::stoull(line.substr(13));
            } else if (line.rfind("certs=", 0) == 0 && replay.certsLoaded == 0u) {
                replay.certsLoaded = std::stoull(line.substr(6));
            }
        }
    }
    return replay;
}

uint16_t PopCount64(uint64_t value) {
#ifdef _WIN32
    uint16_t count = 0;
    while (value != 0u) { value &= value - 1u; ++count; }
    return count;
#else
    return static_cast<uint16_t>(__builtin_popcountll(value));
#endif
}

Endpoint ParseEndpoint(const std::string& text) {
    const std::size_t colon = text.rfind(':');
    if (colon == std::string::npos) throw std::invalid_argument("endpoint must be host:port: " + text);
    Endpoint endpoint{};
    endpoint.host = text.substr(0, colon);
    endpoint.port = static_cast<uint16_t>(std::stoul(text.substr(colon + 1)));
    endpoint.addr.sin_family = AF_INET;
    endpoint.addr.sin_port = htons(endpoint.port);
    if (inet_pton(AF_INET, endpoint.host.c_str(), &endpoint.addr.sin_addr) != 1) {
        throw std::invalid_argument("only IPv4 endpoints are supported: " + text);
    }
    return endpoint;
}

std::string EndpointText(const Endpoint& endpoint) {
    std::ostringstream out; out << endpoint.host << ':' << endpoint.port; return out.str();
}

uint32_t EndpointIpBe(const Endpoint& endpoint) {
    return endpoint.addr.sin_addr.s_addr;
}

std::string IpBeText(uint32_t ipBe) {
    in_addr addr{}; addr.s_addr = ipBe;
    char buffer[INET_ADDRSTRLEN]{};
    if (inet_ntop(AF_INET, &addr, buffer, sizeof(buffer)) == nullptr) return "0.0.0.0";
    return std::string(buffer);
}


std::string Trim(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.erase(text.begin());
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    return text;
}

bool ParseBoolValue(const std::string& value) {
    const std::string v = Trim(value);
    return v == "1" || v == "true" || v == "yes" || v == "on" || v == "enabled";
}

bool DecodeFixedHex(const std::string& hex, uint8_t* out, uint32_t size) {
    uint32_t count = 0;
    return np_crypto_hex_decode(hex.c_str(), out, size, &count) && count == size;
}

void LoadKeyFile(Config& config, const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("could not open key file: " + path);
    std::string line;
    uint16_t idInFile = UINT16_MAX;
    bool hasPublic = false;
    bool hasPrivate = false;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if (key == "id") idInFile = static_cast<uint16_t>(std::stoul(value));
        else if (key == "public") hasPublic = DecodeFixedHex(value, config.keypair.public_key.bytes, NP_PUBLIC_KEY_BYTES);
        else if (key == "private") hasPrivate = DecodeFixedHex(value, config.keypair.private_key.bytes, NP_PRIVATE_KEY_BYTES);
    }
    if (idInFile != UINT16_MAX && idInFile != config.id) throw std::runtime_error("key file id does not match --id");
    if (!hasPublic || !hasPrivate) throw std::runtime_error("key file missing public/private material: " + path);
    config.hasKeypair = true;
    config.validatorKeys[config.id] = config.keypair.public_key;
    config.hasValidatorKey[config.id] = true;
}

void LoadGenesisFile(Config& config, const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("could not open genesis file: " + path);
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if (key == "network") {
            // v2.6 keeps network id explicit on the wire; key file keeps the value visible for later multi-network support.
            continue;
        } else if (key == "validators") {
            const auto v = static_cast<uint16_t>(std::stoul(value));
            if (v != config.validators) throw std::runtime_error("genesis validators mismatch --validators");
        } else if (key == "faults") {
            const auto f = static_cast<uint16_t>(std::stoul(value));
            if (f != config.faults) throw std::runtime_error("genesis faults mismatch --faults");
        } else if (key == "validator") {
            const auto colon = value.find(':');
            if (colon == std::string::npos) throw std::runtime_error("bad validator genesis line");
            const auto id = static_cast<uint16_t>(std::stoul(value.substr(0, colon)));
            if (!IsValidSigner(config, id)) throw std::runtime_error("genesis validator id out of range");
            if (!DecodeFixedHex(value.substr(colon + 1), config.validatorKeys[id].bytes, NP_PUBLIC_KEY_BYTES)) throw std::runtime_error("bad validator public key hex");
            config.hasValidatorKey[id] = true;
        }
    }
}


void ApplyConfigValue(Config& config, const std::string& key, const std::string& value) {
    if (key == "id") config.id = static_cast<uint16_t>(std::stoul(value));
    else if (key == "bind") config.bind = ParseEndpoint(value);
    else if (key == "peer" || key == "bootstrap") config.peers.push_back(ParseEndpoint(value));
    else if (key == "receipt" || key == "receipt_target") config.receiptTargets.push_back(ParseEndpoint(value));
    else if (key == "metrics_bind") { config.metricsBind = ParseEndpoint(value); config.metricsHttp = true; }
    else if (key == "metrics_http") config.metricsHttp = ParseBoolValue(value);
    else if (key == "advertised_address") { config.advertisedAddress = ParseEndpoint(value); config.hasAdvertisedAddress = true; }
    else if (key == "peer_exchange") config.peerExchange = ParseBoolValue(value);
    else if (key == "discovered_peer_file") config.discoveredPeerFile = value;
    else if (key == "quarantine_score") config.quarantineScore = std::stoi(value);
    else if (key == "quarantine_ms") config.quarantineMs = std::stoull(value);
    else if (key == "latency_quarantine_us") config.latencyQuarantineUs = std::stoull(value);
    else if (key == "network") config.networkId = std::stoull(value);
    else if (key == "epoch") config.epoch = std::stoull(value);
    else if (key == "session_id") config.sessionNonce = std::stoull(value);
    else if (key == "require_known_peers") config.requireKnownPeers = ParseBoolValue(value);
    else if (key == "peer_throttle_score") config.peerThrottleScore = std::stoi(value);
    else if (key == "validators") config.validators = static_cast<uint16_t>(std::stoul(value));
    else if (key == "faults") config.faults = static_cast<uint16_t>(std::stoul(value));
    else if (key == "lanes") config.lanes = static_cast<uint16_t>(std::max<unsigned long>(1u, std::stoul(value)));
    else if (key == "pulse_ms") config.pulseMs = std::stoull(value);
    else if (key == "layout") config.layout = value;
    else if (key == "verify_tiles") config.verifyTiles = static_cast<uint32_t>(std::stoul(value));
    else if (key == "lock_tiles") config.lockTiles = static_cast<uint32_t>(std::stoul(value));
    else if (key == "execute_tiles") config.executeTiles = static_cast<uint32_t>(std::stoul(value));
    else if (key == "pin") config.pinTiles = ParseBoolValue(value);
    else if (key == "pin_base") config.pinBase = static_cast<uint32_t>(std::stoul(value));
    else if (key == "wal_dir") config.walDir = value;
    else if (key == "wal_sync") config.walSync = ParseBoolValue(value);
    else if (key == "replay") config.replayWal = ParseBoolValue(value);
    else if (key == "strict_auth") config.strictAuth = ParseBoolValue(value);
    else if (key == "require_signatures") config.requireSignatures = ParseBoolValue(value);
    else if (key == "key_file") config.keyFile = value;
    else if (key == "genesis_file") config.genesisFile = value;
    else if (key == "snapshot_file") config.snapshotFile = value;
    else if (key == "cert_backfill_ms") config.certBackfillEveryMs = std::stoull(value);
    else if (key == "peer_refresh_ms") config.peerRefreshEveryMs = std::stoull(value);
    else if (key == "checkpoint_every_batches") config.checkpointEveryBatches = std::stoull(value);
    else if (key == "data_availability") config.requireDataAvailability = ParseBoolValue(value);
    else if (key == "proof_backend") {
        uint16_t parsed = 0;
        if (!np_proof_backend_parse(value.c_str(), &parsed)) throw std::invalid_argument("unknown proof backend in config: " + value);
        config.proofBackend = parsed;
    }
    else if (key == "linux_perf") config.linuxPerf = ParseBoolValue(value);
    else if (key == "mlock") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.mlockWorkspace = ParseBoolValue(value); }
    else if (key == "busy_poll_us") { config.linuxPerf = true; config.busyPollUs = std::stoi(value); }
    else if (key == "socket_rxbuf") { config.linuxPerf = true; config.socketRecvBuf = std::stoi(value); }
    else if (key == "socket_txbuf") { config.linuxPerf = true; config.socketSendBuf = std::stoi(value); }
    else if (key == "udp_batch") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.udpBatch = ParseBoolValue(value); }
    else if (key == "udp_batch_size") { config.linuxPerf = true; config.udpBatch = true; config.udpBatchSize = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "net_rx_tiles") { config.linuxPerf = true; config.netRxTiles = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "net_tx_tiles") { config.linuxPerf = true; config.netTxTiles = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "reuseport_fanout") { config.linuxPerf = true; config.reuseportFanout = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "rx_packet_budget") { config.linuxPerf = true; config.rxPacketBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "tx_packet_budget") { config.linuxPerf = true; config.txPacketBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "tx_source_batch") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.txSourceBatch = ParseBoolValue(value); }
    else if (key == "tx_source_batch_size") { config.linuxPerf = true; config.txSourceBatch = true; config.txSourceBatchSize = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "tx_source_batch_bytes") { config.linuxPerf = true; config.txSourceBatch = true; config.txSourceBatchBytes = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "tx_source_batch_delay_ns") { config.linuxPerf = true; config.txSourceBatch = true; config.txSourceBatchDelayNs = std::stoull(value); }
    else if (key == "peer_egress_queues") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.peerEgressQueues = ParseBoolValue(value); }
    else if (key == "egress_group_size") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressGroupSize = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "egress_peer_packet_budget") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressPeerPacketBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "egress_peer_byte_budget") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressPeerByteBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "egress_throttle_score") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressThrottleScore = std::stoi(value); }
    else if (key == "egress_fairness_quantum") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressFairnessQuantum = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "transport_qos") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.transportQos = ParseBoolValue(value); }
    else if (key == "qos_max_tokens") { config.linuxPerf = true; config.transportQos = true; config.qosMaxTokens = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "qos_refill_per_tick") { config.linuxPerf = true; config.transportQos = true; config.qosRefillPerTick = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "qos_congestion_low") { config.linuxPerf = true; config.transportQos = true; config.qosCongestionLow = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "qos_congestion_high") { config.linuxPerf = true; config.transportQos = true; config.qosCongestionHigh = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "qos_low_priority_drop_score") { config.linuxPerf = true; config.transportQos = true; config.qosLowPriorityDropScore = std::stoi(value); }
    else if (key == "ingress_protection") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.ingressProtection = ParseBoolValue(value); }
    else if (key == "ingress_max_tokens") { config.linuxPerf = true; config.ingressProtection = true; config.ingressMaxTokens = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "ingress_refill_per_tick") { config.linuxPerf = true; config.ingressProtection = true; config.ingressRefillPerTick = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "ingress_queue_high") { config.linuxPerf = true; config.ingressProtection = true; config.ingressQueueHigh = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "ingress_malformed_burst") { config.linuxPerf = true; config.ingressProtection = true; config.ingressMalformedBurst = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "ingress_low_score_drop") { config.linuxPerf = true; config.ingressProtection = true; config.ingressLowScoreDrop = std::stoi(value); }
    else if (key == "ingress_quarantine_unknown") { config.linuxPerf = true; config.ingressProtection = true; config.ingressQuarantineUnknown = ParseBoolValue(value); }
    else if (key == "ingress_quarantine_ms") { config.linuxPerf = true; config.ingressProtection = true; config.ingressQuarantineMs = std::stoull(value); }
    else if (key == "edge_guard") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.edgeGuard = ParseBoolValue(value); }
    else if (key == "edge_quarantine_score") { config.linuxPerf = true; config.edgeGuard = true; config.edgeQuarantineScore = std::stoi(value); }
    else if (key == "edge_penalty_quarantine_score") { config.linuxPerf = true; config.edgeGuard = true; config.edgePenaltyQuarantineScore = std::stoi(value); }
    else if (key == "edge_quarantine_ms") { config.linuxPerf = true; config.edgeGuard = true; config.edgeQuarantineMs = std::stoull(value); }
    else if (key == "edge_decay_per_tick") { config.linuxPerf = true; config.edgeGuard = true; config.edgeDecayPerTick = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "edge_wal_file") { config.edgeWalFile = value; }
    else if (key == "edge_peer_state") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.edgeGuard = ParseBoolValue(value) || config.edgeGuard; config.edgePeerState = ParseBoolValue(value); }
    else if (key == "edge_reload_quarantine") { config.edgeReloadQuarantine = ParseBoolValue(value); }
    else if (key == "edge_aware_routing") { config.edgeAwareRouting = ParseBoolValue(value); }
    else if (key == "edge_report_file") { config.edgeReportFile = value; }
    else if (key == "iouring_experiment") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.kernelBypassBoundary = ParseBoolValue(value) || config.kernelBypassBoundary; config.iouringExperiment = ParseBoolValue(value); }
    else if (key == "iouring_queue_depth") { config.linuxPerf = true; config.kernelBypassBoundary = true; config.iouringExperiment = true; config.iouringQueueDepth = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(value))); }
    else if (key == "iouring_sqpoll") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.kernelBypassBoundary = ParseBoolValue(value) || config.kernelBypassBoundary; config.iouringExperiment = ParseBoolValue(value); config.iouringSqpoll = ParseBoolValue(value); }
    else if (key == "numa_aware") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.numaAware = ParseBoolValue(value); }
    else if (key == "numa_node") { config.linuxPerf = true; config.numaAware = true; config.preferredNumaNode = static_cast<uint32_t>(std::stoul(value)); }
    else if (key == "kernel_bypass") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.kernelBypassBoundary = ParseBoolValue(value); }
    else if (key == "iouring_udp") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.ioUringUdp = ParseBoolValue(value); config.kernelBypassBoundary = config.ioUringUdp || config.kernelBypassBoundary; }
    else if (key == "afxdp") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.afxdp = ParseBoolValue(value); config.kernelBypassBoundary = config.afxdp || config.kernelBypassBoundary; }
    else if (key == "huge_workspace") { config.linuxPerf = ParseBoolValue(value) || config.linuxPerf; config.hugeWorkspace = ParseBoolValue(value); }
    else if (key == "huge_workspace_bytes") { config.linuxPerf = true; config.hugeWorkspace = true; config.hugeWorkspaceBytes = std::stoull(value); }
    else if (key == "drop_every") config.faultsMode.dropEvery = std::stoull(value);
    else if (key == "delay_net_us") config.faultsMode.delayNetUs = std::stoull(value);
    else if (key == "corrupt_lock_every") config.faultsMode.corruptLockEvery = std::stoull(value);
    else if (key == "corrupt_proof_every") config.faultsMode.corruptProofEvery = std::stoull(value);
    else if (key == "equivocate_pulse") config.faultsMode.equivocatePulse = ParseBoolValue(value);
}

void LoadPeerConfig(Config& config, const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("could not open config file: " + path);
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        ApplyConfigValue(config, key, value);
    }
}

void LoadNodeConfig(Config& config, const std::string& path) {
    config.nodeConfigFile = path;
    LoadPeerConfig(config, path);
}

void DeduplicateEndpoints(std::vector<Endpoint>& endpoints) {
    std::unordered_set<uint32_t> seen;
    std::vector<Endpoint> deduped;
    for (const Endpoint& endpoint : endpoints) {
        const uint32_t key = EndpointKey(endpoint);
        if (seen.insert(key).second) deduped.push_back(endpoint);
    }
    endpoints.swap(deduped);
}

void ValidateSignatureConfig(Config& config) {
    if (!config.keyFile.empty()) LoadKeyFile(config, config.keyFile);
    if (!config.genesisFile.empty()) LoadGenesisFile(config, config.genesisFile);
    if (!config.keyFile.empty() || !config.genesisFile.empty()) config.requireSignatures = true;
    if (config.requireSignatures) {
        if (!config.hasKeypair) throw std::runtime_error("--require-signatures needs --key-file");
        for (uint16_t i = 0; i < config.validators; ++i) {
            if (!config.hasValidatorKey[i]) throw std::runtime_error("--require-signatures missing validator public key in genesis");
        }
    }
}

Config ParseArgs(int argc, char** argv) {
    Config config{};
    config.bind = ParseEndpoint("127.0.0.1:9000");
    config.metricsBind = ParseEndpoint("127.0.0.1:9900");
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (arg == "--config") LoadNodeConfig(config, need("--config"));
        else if (arg == "--id") config.id = static_cast<uint16_t>(std::stoul(need("--id")));
        else if (arg == "--bind") config.bind = ParseEndpoint(need("--bind"));
        else if (arg == "--peer") config.peers.push_back(ParseEndpoint(need("--peer")));
        else if (arg == "--bootstrap") config.peers.push_back(ParseEndpoint(need("--bootstrap")));
        else if (arg == "--peer-config") config.peerConfigFile = need("--peer-config");
        else if (arg == "--metrics-bind") { config.metricsBind = ParseEndpoint(need("--metrics-bind")); config.metricsHttp = true; }
        else if (arg == "--metrics-http") config.metricsHttp = true;
        else if (arg == "--advertised-address") { config.advertisedAddress = ParseEndpoint(need("--advertised-address")); config.hasAdvertisedAddress = true; }
        else if (arg == "--peer-exchange") config.peerExchange = true;
        else if (arg == "--no-peer-exchange") config.peerExchange = false;
        else if (arg == "--discovered-peer-file") config.discoveredPeerFile = need("--discovered-peer-file");
        else if (arg == "--quarantine-score") config.quarantineScore = std::stoi(need("--quarantine-score"));
        else if (arg == "--quarantine-ms") config.quarantineMs = std::stoull(need("--quarantine-ms"));
        else if (arg == "--latency-quarantine-us") config.latencyQuarantineUs = std::stoull(need("--latency-quarantine-us"));
        else if (arg == "--no-metrics-http") config.metricsHttp = false;
        else if (arg == "--forever") config.foreverMode = true;
        else if (arg == "--network") config.networkId = std::stoull(need("--network"));
        else if (arg == "--epoch") config.epoch = std::stoull(need("--epoch"));
        else if (arg == "--session-id") config.sessionNonce = std::stoull(need("--session-id"));
        else if (arg == "--require-known-peers") config.requireKnownPeers = true;
        else if (arg == "--peer-throttle-score") config.peerThrottleScore = std::stoi(need("--peer-throttle-score"));
        else if (arg == "--receipt-target") config.receiptTargets.push_back(ParseEndpoint(need("--receipt-target")));
        else if (arg == "--validators") config.validators = static_cast<uint16_t>(std::stoul(need("--validators")));
        else if (arg == "--faults") config.faults = static_cast<uint16_t>(std::stoul(need("--faults")));
        else if (arg == "--lanes") config.lanes = static_cast<uint16_t>(std::max<unsigned long>(1u, std::stoul(need("--lanes"))));
        else if (arg == "--pulse-ms") config.pulseMs = std::stoull(need("--pulse-ms"));
        else if (arg == "--layout") config.layout = need("--layout");
        else if (arg == "--verify-tiles") config.verifyTiles = static_cast<uint32_t>(std::stoul(need("--verify-tiles")));
        else if (arg == "--lock-tiles") config.lockTiles = static_cast<uint32_t>(std::stoul(need("--lock-tiles")));
        else if (arg == "--execute-tiles") config.executeTiles = static_cast<uint32_t>(std::stoul(need("--execute-tiles")));
        else if (arg == "--pin") config.pinTiles = true;
        else if (arg == "--no-pin") config.pinTiles = false;
        else if (arg == "--pin-base") config.pinBase = static_cast<uint32_t>(std::stoul(need("--pin-base")));
        else if (arg == "--wal-dir") config.walDir = need("--wal-dir");
        else if (arg == "--no-strict-auth") config.strictAuth = false;
        else if (arg == "--require-signatures") config.requireSignatures = true;
        else if (arg == "--no-signatures") config.requireSignatures = false;
        else if (arg == "--no-replay") config.replayWal = false;
        else if (arg == "--wal-sync") config.walSync = true;
        else if (arg == "--key-file") config.keyFile = need("--key-file");
        else if (arg == "--genesis-file") config.genesisFile = need("--genesis-file");
        else if (arg == "--snapshot-file") config.snapshotFile = need("--snapshot-file");
        else if (arg == "--cert-backfill-ms") config.certBackfillEveryMs = std::stoull(need("--cert-backfill-ms"));
        else if (arg == "--peer-refresh-ms") config.peerRefreshEveryMs = std::stoull(need("--peer-refresh-ms"));
        else if (arg == "--checkpoint-every") config.checkpointEveryBatches = std::stoull(need("--checkpoint-every"));
        else if (arg == "--linux-perf") config.linuxPerf = true;
        else if (arg == "--mlock") { config.linuxPerf = true; config.mlockWorkspace = true; }
        else if (arg == "--busy-poll-us") { config.linuxPerf = true; config.busyPollUs = std::stoi(need("--busy-poll-us")); }
        else if (arg == "--socket-rxbuf") { config.linuxPerf = true; config.socketRecvBuf = std::stoi(need("--socket-rxbuf")); }
        else if (arg == "--socket-txbuf") { config.linuxPerf = true; config.socketSendBuf = std::stoi(need("--socket-txbuf")); }
        else if (arg == "--udp-batch") { config.linuxPerf = true; config.udpBatch = true; }
        else if (arg == "--udp-batch-size") { config.linuxPerf = true; config.udpBatch = true; config.udpBatchSize = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--udp-batch-size")))); }
        else if (arg == "--net-rx-tiles") { config.linuxPerf = true; config.netRxTiles = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--net-rx-tiles")))); }
        else if (arg == "--net-tx-tiles") { config.linuxPerf = true; config.netTxTiles = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--net-tx-tiles")))); }
        else if (arg == "--reuseport-fanout") { config.linuxPerf = true; config.reuseportFanout = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--reuseport-fanout")))); }
        else if (arg == "--rx-packet-budget") { config.linuxPerf = true; config.rxPacketBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--rx-packet-budget")))); }
        else if (arg == "--tx-packet-budget") { config.linuxPerf = true; config.txPacketBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--tx-packet-budget")))); }
        else if (arg == "--tx-source-batch") { config.linuxPerf = true; config.txSourceBatch = true; }
        else if (arg == "--tx-source-batch-size") { config.linuxPerf = true; config.txSourceBatch = true; config.txSourceBatchSize = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--tx-source-batch-size")))); }
        else if (arg == "--tx-source-batch-bytes") { config.linuxPerf = true; config.txSourceBatch = true; config.txSourceBatchBytes = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--tx-source-batch-bytes")))); }
        else if (arg == "--tx-source-batch-delay-ns") { config.linuxPerf = true; config.txSourceBatch = true; config.txSourceBatchDelayNs = std::stoull(need("--tx-source-batch-delay-ns")); }
        else if (arg == "--peer-egress-queues") { config.linuxPerf = true; config.peerEgressQueues = true; }
        else if (arg == "--egress-group-size") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressGroupSize = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--egress-group-size")))); }
        else if (arg == "--egress-peer-packet-budget") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressPeerPacketBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--egress-peer-packet-budget")))); }
        else if (arg == "--egress-peer-byte-budget") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressPeerByteBudget = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--egress-peer-byte-budget")))); }
        else if (arg == "--egress-throttle-score") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressThrottleScore = std::stoi(need("--egress-throttle-score")); }
        else if (arg == "--egress-fairness-quantum") { config.linuxPerf = true; config.peerEgressQueues = true; config.egressFairnessQuantum = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--egress-fairness-quantum")))); }
        else if (arg == "--transport-qos") { config.linuxPerf = true; config.transportQos = true; }
        else if (arg == "--qos-max-tokens") { config.linuxPerf = true; config.transportQos = true; config.qosMaxTokens = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--qos-max-tokens")))); }
        else if (arg == "--qos-refill-per-tick") { config.linuxPerf = true; config.transportQos = true; config.qosRefillPerTick = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--qos-refill-per-tick")))); }
        else if (arg == "--qos-congestion-high") { config.linuxPerf = true; config.transportQos = true; config.qosCongestionHigh = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--qos-congestion-high")))); }
        else if (arg == "--qos-low-priority-drop-score") { config.linuxPerf = true; config.transportQos = true; config.qosLowPriorityDropScore = std::stoi(need("--qos-low-priority-drop-score")); }
        else if (arg == "--ingress-protection") { config.linuxPerf = true; config.ingressProtection = true; }
        else if (arg == "--ingress-max-tokens") { config.linuxPerf = true; config.ingressProtection = true; config.ingressMaxTokens = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--ingress-max-tokens")))); }
        else if (arg == "--ingress-refill-per-tick") { config.linuxPerf = true; config.ingressProtection = true; config.ingressRefillPerTick = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--ingress-refill-per-tick")))); }
        else if (arg == "--ingress-queue-high") { config.linuxPerf = true; config.ingressProtection = true; config.ingressQueueHigh = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--ingress-queue-high")))); }
        else if (arg == "--ingress-malformed-burst") { config.linuxPerf = true; config.ingressProtection = true; config.ingressMalformedBurst = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--ingress-malformed-burst")))); }
        else if (arg == "--ingress-low-score-drop") { config.linuxPerf = true; config.ingressProtection = true; config.ingressLowScoreDrop = std::stoi(need("--ingress-low-score-drop")); }
        else if (arg == "--ingress-quarantine-unknown") { config.linuxPerf = true; config.ingressProtection = true; config.ingressQuarantineUnknown = true; }
        else if (arg == "--ingress-quarantine-ms") { config.linuxPerf = true; config.ingressProtection = true; config.ingressQuarantineMs = std::stoull(need("--ingress-quarantine-ms")); }
        else if (arg == "--edge-guard") { config.linuxPerf = true; config.edgeGuard = true; config.ingressProtection = true; config.transportQos = true; config.peerEgressQueues = true; }
        else if (arg == "--edge-quarantine-score") { config.linuxPerf = true; config.edgeGuard = true; config.edgeQuarantineScore = std::stoi(need("--edge-quarantine-score")); }
        else if (arg == "--edge-penalty-quarantine-score") { config.linuxPerf = true; config.edgeGuard = true; config.edgePenaltyQuarantineScore = std::stoi(need("--edge-penalty-quarantine-score")); }
        else if (arg == "--edge-quarantine-ms") { config.linuxPerf = true; config.edgeGuard = true; config.edgeQuarantineMs = std::stoull(need("--edge-quarantine-ms")); }
        else if (arg == "--edge-decay-per-tick") { config.linuxPerf = true; config.edgeGuard = true; config.edgeDecayPerTick = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--edge-decay-per-tick")))); }
        else if (arg == "--edge-wal-file") { config.edgeWalFile = need("--edge-wal-file"); }
        else if (arg == "--edge-peer-state") { config.linuxPerf = true; config.edgeGuard = true; config.edgePeerState = true; }
        else if (arg == "--edge-no-reload") { config.edgeReloadQuarantine = false; }
        else if (arg == "--edge-aware-routing") { config.edgeAwareRouting = true; }
        else if (arg == "--edge-report-file") { config.edgeReportFile = need("--edge-report-file"); }
        else if (arg == "--iouring-experiment") { config.linuxPerf = true; config.kernelBypassBoundary = true; config.iouringExperiment = true; }
        else if (arg == "--iouring-queue-depth") { config.linuxPerf = true; config.kernelBypassBoundary = true; config.iouringExperiment = true; config.iouringQueueDepth = static_cast<uint32_t>(std::max<unsigned long>(1u, std::stoul(need("--iouring-queue-depth")))); }
        else if (arg == "--iouring-sqpoll") { config.linuxPerf = true; config.kernelBypassBoundary = true; config.iouringExperiment = true; config.iouringSqpoll = true; }
        else if (arg == "--numa-aware") { config.linuxPerf = true; config.numaAware = true; }
        else if (arg == "--numa-node") { config.linuxPerf = true; config.numaAware = true; config.preferredNumaNode = static_cast<uint32_t>(std::stoul(need("--numa-node"))); }
        else if (arg == "--kernel-bypass") { config.linuxPerf = true; config.kernelBypassBoundary = true; }
        else if (arg == "--iouring-udp") { config.linuxPerf = true; config.kernelBypassBoundary = true; config.ioUringUdp = true; }
        else if (arg == "--afxdp") { config.linuxPerf = true; config.kernelBypassBoundary = true; config.afxdp = true; }
        else if (arg == "--huge-workspace") { config.linuxPerf = true; config.hugeWorkspace = true; }
        else if (arg == "--huge-workspace-bytes") { config.linuxPerf = true; config.hugeWorkspace = true; config.hugeWorkspaceBytes = std::stoull(need("--huge-workspace-bytes")); }
        else if (arg == "--no-da") config.requireDataAvailability = false;
        else if (arg == "--drop-every") config.faultsMode.dropEvery = std::stoull(need("--drop-every"));
        else if (arg == "--delay-net-us") config.faultsMode.delayNetUs = std::stoull(need("--delay-net-us"));
        else if (arg == "--corrupt-lock-every") config.faultsMode.corruptLockEvery = std::stoull(need("--corrupt-lock-every"));
        else if (arg == "--corrupt-proof-every") config.faultsMode.corruptProofEvery = std::stoull(need("--corrupt-proof-every"));
        else if (arg == "--proof-backend") {
            const std::string value = need("--proof-backend");
            uint16_t parsed = 0;
            if (!np_proof_backend_parse(value.c_str(), &parsed)) throw std::invalid_argument("unknown proof backend: " + value);
            config.proofBackend = parsed;
        }
        else if (arg == "--equivocate-pulse") config.faultsMode.equivocatePulse = true;
        else if (arg == "--help") {
            std::cout << "novanode [--config config/node0.conf] --id N --bind 127.0.0.1:9000 --bootstrap 127.0.0.1:9001 [--peer-config peers/node0.conf]\n"
                      << "         [--receipt-target 127.0.0.1:9100] [--metrics-bind 127.0.0.1:9900] [--metrics-http] [--layout basic|performance]\n"
                      << "         [--advertised-address 203.0.113.10:9000] [--peer-exchange|--no-peer-exchange] [--discovered-peer-file peers.out]\n"
                      << "         [--verify-tiles N] [--lock-tiles N] [--execute-tiles N]\n"
                      << "         [--pin --pin-base N] [--wal-dir data] [--wal-sync] [--no-replay] [--no-da] [--no-strict-auth]\n"
                      << "         [--require-signatures --key-file keys/validator-N.key --genesis-file keys/genesis.txt]\n"
                      << "         [--snapshot-file data/validator-N-snapshot.txt] [--cert-backfill-ms N] [--peer-refresh-ms N] [--checkpoint-every N]\n"
                      << "         [--drop-every N] [--delay-net-us N] [--corrupt-lock-every N] [--corrupt-proof-every N] [--equivocate-pulse]\n"
                      << "         [--proof-backend compact|ed25519-set|bls-ready]\n"
                      << "         [--linux-perf] [--mlock] [--busy-poll-us N] [--socket-rxbuf N] [--socket-txbuf N]\n"
                      << "         [--udp-batch] [--udp-batch-size N] [--net-rx-tiles N] [--net-tx-tiles N] [--reuseport-fanout N]\n"
                      << "         [--rx-packet-budget N] [--tx-packet-budget N] [--numa-aware] [--numa-node N]\n"
                      << "         [--peer-egress-queues] [--egress-group-size N] [--egress-peer-packet-budget N] [--egress-throttle-score N]\n"
                      << "         [--transport-qos] [--qos-max-tokens N] [--qos-refill-per-tick N] [--qos-congestion-high N]\n"
                      << "         [--ingress-protection] [--ingress-quarantine-unknown] [--ingress-queue-high N]\n"
                      << "         [--edge-guard] [--edge-peer-state] [--edge-aware-routing] [--edge-quarantine-score N] [--edge-wal-file path]\n"
                      << "         [--kernel-bypass] [--iouring-udp] [--afxdp] [--huge-workspace] [--huge-workspace-bytes N]\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown argument: " + arg);
    }
    if (!config.peerConfigFile.empty()) LoadPeerConfig(config, config.peerConfigFile);
    DeduplicateEndpoints(config.peers);
    DeduplicateEndpoints(config.receiptTargets);
    if (config.sessionNonce == 0u) config.sessionNonce = np_peer_session_nonce(config.networkId, config.epoch, config.id, NowNs());
    if (!config.hasAdvertisedAddress) { config.advertisedAddress = config.bind; config.hasAdvertisedAddress = true; }
    if (config.layout == "performance") {
        config.verifyTiles = std::max<uint32_t>(config.verifyTiles, 2u);
        config.lockTiles = std::max<uint32_t>(config.lockTiles, 2u);
        config.executeTiles = std::max<uint32_t>(config.executeTiles, 2u);
    }
    config.verifyTiles = std::clamp<uint32_t>(config.verifyTiles, 1u, MaxVerifyTiles);
    config.lockTiles = std::clamp<uint32_t>(config.lockTiles, 1u, MaxLockTiles);
    config.executeTiles = std::clamp<uint32_t>(config.executeTiles, 1u, MaxExecuteTiles);
    config.netRxTiles = std::clamp<uint32_t>(config.netRxTiles, 1u, MaxNetTiles);
    config.netTxTiles = std::clamp<uint32_t>(config.netTxTiles, 1u, MaxNetTiles);
    config.reuseportFanout = std::clamp<uint32_t>(config.reuseportFanout, 1u, config.netRxTiles);
    config.txSourceBatchSize = np_txbatch_clamp_frames(config.txSourceBatchSize);
    config.txSourceBatchBytes = std::max<uint32_t>(1u, config.txSourceBatchBytes);
    config.iouringQueueDepth = std::max<uint32_t>(1u, config.iouringQueueDepth);
    if (config.validators < static_cast<uint16_t>(3u * config.faults + 1u)) throw std::invalid_argument("validators must satisfy n >= 3f + 1");
    if (config.validators > 63u) throw std::invalid_argument("v2.7 signer bitmap supports at most 63 validators");
    if (config.requireSignatures && !np_proof_backend_available(config.proofBackend)) {
        throw std::invalid_argument(std::string("proof backend unavailable: ") + np_proof_backend_name(config.proofBackend));
    }
    if (config.id >= config.validators) throw std::invalid_argument("validator id must be less than validator count");
    ValidateSignatureConfig(config);
    return config;
}

void StartupSockets() {
#ifdef _WIN32
    WSADATA data{}; if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("WSAStartup failed");
#endif
}
void CleanupSockets() {
#ifdef _WIN32
    WSACleanup();
#endif
}

void CloseSocket(SocketHandle sock) {
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}
void SetNonBlocking(SocketHandle sock) {
#ifdef _WIN32
    u_long mode = 1; ioctlsocket(sock, FIONBIO, &mode);
#else
    const int flags = fcntl(sock, F_GETFL, 0); fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif
}

SocketHandle OpenSocket(const Endpoint& bindEp, bool reuseport, NodeCounters* counters) {
    SocketHandle sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == InvalidSocket) throw std::runtime_error("socket failed");
    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
    if (reuseport && np_linux_enable_reuseport(static_cast<int>(sock))) { if (counters) counters->reuseportOk.fetch_add(1u); }
    if (::bind(sock, reinterpret_cast<const sockaddr*>(&bindEp.addr), sizeof(bindEp.addr)) != 0) {
        CloseSocket(sock); throw std::runtime_error("bind failed for " + EndpointText(bindEp));
    }
    SetNonBlocking(sock);
    return sock;
}

uint64_t PayloadRootFor(uint64_t batch, uint64_t txCount, uint64_t cell, uint32_t txClass) {
    const uint64_t words[5] = {batch, txCount, cell, static_cast<uint64_t>(txClass), UINT64_C(0x44415441524f4f54)};
    return np_hash_words(words, 5u).word[0];
}

np_hash256 DigestFor(const TxPayload& payload, uint16_t lane) {
    const uint64_t words[8] = {payload.batch, payload.txCount, lane, payload.cell, payload.payloadRoot,
                               static_cast<uint64_t>(payload.txClass), payload.clientSendNs, UINT64_C(0x4e6f766150756c73)};
    return np_hash_words(words, 8u);
}

np_hash256 DigestForCert(const CertPayload& payload, uint16_t lane) {
    const uint64_t words[8] = {payload.batch, payload.txCount, lane, payload.cell, payload.signers,
                               payload.digestLow, payload.digestHigh, UINT64_C(0x43455254494c4f43)};
    return np_hash_words(words, 8u);
}

bool BuildCertAggregateMessage(const CertPayload& payload, uint16_t lane, uint8_t* out, uint32_t capacity, uint32_t& outSize) {
    if (capacity < 80u) return false;
    uint64_t words[10] = {payload.batch, payload.txCount, payload.clientSendNs, payload.finalizedNs, payload.signers,
                          payload.digestLow, payload.digestHigh, payload.cell, lane, UINT64_C(0x4147474345525431)};
    std::memcpy(out, words, sizeof(words));
    outSize = static_cast<uint32_t>(sizeof(words));
    return true;
}

bool BuildQuorumProof(const Config& config, CertPayload& payload, uint16_t lane) {
    uint8_t message[96];
    uint32_t messageSize = 0;
    if (!BuildCertAggregateMessage(payload, lane, message, sizeof(message), messageSize)) return false;
    const auto keyMask = ValidatorKeyMask(config);
    np_quorum_proof proof{};
    if (!np_proof_build(config.proofBackend, message, messageSize, config.validatorKeys.data(), keyMask.data(), config.validators, Quorum(config), payload.signers, &proof)) return false;
    payload.proofVersion = proof.version;
    payload.proofKind = proof.backend_kind;
    std::memcpy(payload.aggregateTag, proof.proof, AggregateTagBytes);
    return true;
}

bool VerifyQuorumProof(const Config& config, const CertPayload& payload, uint16_t lane) {
    uint8_t message[96];
    uint32_t messageSize = 0;
    if (!BuildCertAggregateMessage(payload, lane, message, sizeof(message), messageSize)) return false;
    const auto keyMask = ValidatorKeyMask(config);
    np_quorum_proof proof{};
    proof.version = payload.proofVersion;
    proof.backend_kind = payload.proofKind;
    proof.quorum = Quorum(config);
    proof.validator_count = config.validators;
    proof.signer_bitmap = payload.signers;
    proof.message_hash = np_hash_bytes(message, messageSize);
    std::memcpy(proof.proof, payload.aggregateTag, AggregateTagBytes);
    return np_proof_verify(message, messageSize, config.validatorKeys.data(), keyMask.data(), config.validators, Quorum(config), payload.signers, &proof) != 0;
}


PeerAdvertPayload MakePeerAdvertPayload(const Config& config, uint64_t pulse) {
    PeerAdvertPayload payload{};
    payload.network = config.networkId;
    payload.epoch = config.epoch;
    payload.sessionNonce = config.sessionNonce;
    payload.sentNs = NowNs();
    payload.discoveryDigest = np_mix64(static_cast<uint64_t>(config.peers.size()) ^ config.sessionNonce ^ pulse);
    payload.advertisedIpBe = EndpointIpBe(config.advertisedAddress);
    payload.advertisedPort = config.advertisedAddress.port;
    payload.validatorId = config.id;
    payload.metricsPort = config.metricsHttp ? config.metricsBind.port : 0u;
    payload.capabilities = UINT64_C(0x1) | (config.peerExchange ? UINT64_C(0x2) : 0u) | (config.requireSignatures ? UINT64_C(0x4) : 0u);
    const np_public_key* key = config.hasValidatorKey[config.id] ? &config.validatorKeys[config.id] : nullptr;
    payload.identityDigest = np_wan_identity_digest(config.networkId, config.epoch, config.id, payload.advertisedIpBe, payload.advertisedPort, key, config.sessionNonce);
    payload.qualityHint = NP_WAN_QUALITY_GOOD;
    payload.scoreHint = 100;
    return payload;
}

bool ValidatePeerAdvertPayload(const Config& config, const PeerAdvertPayload& payload, uint16_t signer) {
    if (payload.network != config.networkId || payload.epoch != config.epoch) return false;
    if (payload.validatorId != signer) return false;
    if (!IsValidSigner(config, signer)) return false;
    const np_public_key* key = config.hasValidatorKey[signer] ? &config.validatorKeys[signer] : nullptr;
    const uint64_t expected = np_wan_identity_digest(payload.network, payload.epoch, signer, payload.advertisedIpBe, payload.advertisedPort, key, payload.sessionNonce);
    return expected == payload.identityDigest;
}

void CountPeerQuality(NodeCounters& counters, uint8_t quality) {
    if (quality == NP_WAN_QUALITY_EXCELLENT) counters.peerExcellent.fetch_add(1u);
    else if (quality == NP_WAN_QUALITY_GOOD) counters.peerGood.fetch_add(1u);
    else if (quality == NP_WAN_QUALITY_FAIR) counters.peerFair.fetch_add(1u);
    else counters.peerBadQuality.fetch_add(1u);
}

void MaybeExportDiscoveredPeer(const Config& config, NodeCounters& counters, const PeerAdvertPayload& payload) {
    if (!config.peerExchange || config.discoveredPeerFile.empty()) return;
    std::ofstream out(config.discoveredPeerFile, std::ios::app);
    if (!out) return;
    out << "# discovered validator=" << payload.validatorId << " identity=" << payload.identityDigest << " quality=" << payload.qualityHint << "\n";
    out << "peer=" << IpBeText(payload.advertisedIpBe) << ':' << payload.advertisedPort << "\n";
    counters.peerExchangeWrites.fetch_add(1u);
}

bool FrameMatchesDigest(const FramePacket& frame) {
    if (frame.header.kind == NP_FRAME_TX_BATCH || frame.header.kind == NP_FRAME_CELL_LOCK) {
        if (frame.payloadSize != sizeof(TxPayload)) return false;
        TxPayload payload{}; std::memcpy(&payload, frame.payload, sizeof(payload));
        const np_hash256 digest = DigestFor(payload, frame.header.lane);
        return digest.word[0] == frame.header.digest_low && digest.word[1] == frame.header.digest_high;
    }
    if (frame.header.kind == NP_FRAME_CERT || frame.header.kind == NP_FRAME_FINAL_RECEIPT) {
        if (frame.payloadSize != sizeof(CertPayload)) return false;
        CertPayload payload{}; std::memcpy(&payload, frame.payload, sizeof(payload));
        const np_hash256 digest = DigestForCert(payload, frame.header.lane);
        return digest.word[0] == frame.header.digest_low && digest.word[1] == frame.header.digest_high;
    }
    if (frame.header.kind == NP_FRAME_DATA_REQUEST || frame.header.kind == NP_FRAME_DATA_SHARD || frame.header.kind == NP_FRAME_RECOVERY || frame.header.kind == NP_FRAME_RECOVERY_VOTE || frame.header.kind == NP_FRAME_RECOVERY_CERT || frame.header.kind == NP_FRAME_EQUIVOCATION_PROOF || frame.header.kind == NP_FRAME_CONFLICT_PROOF) {
        return frame.payloadSize == sizeof(RecoveryPayload);
    }
    return true;
}


bool BuildSignedBytes(const np_frame_header& header, const uint8_t* payload, uint32_t payloadSize, uint8_t* out, uint32_t outCapacity, uint32_t& outSize) {
    if (outCapacity < NP_FRAME_HEADER_WIRE_SIZE + payloadSize) return false;
    np_frame_header h = header;
    h.payload_size = payloadSize;
    if (!np_frame_encode_header(&h, out, outCapacity)) return false;
    if (payloadSize != 0u && payload != nullptr) std::memcpy(out + NP_FRAME_HEADER_WIRE_SIZE, payload, payloadSize);
    outSize = NP_FRAME_HEADER_WIRE_SIZE + payloadSize;
    return true;
}

bool SignFrame(const Config& config, const np_frame_header& header, const uint8_t* payload, uint32_t payloadSize, np_signature& outSignature) {
    if (!config.requireSignatures || !IsValidatorFrame(header.kind)) return false;
    uint8_t signedBytes[NP_FRAME_HEADER_WIRE_SIZE + MaxInlinePayload];
    uint32_t signedSize = 0;
    if (!BuildSignedBytes(header, payload, payloadSize, signedBytes, sizeof(signedBytes), signedSize)) return false;
    return np_crypto_sign(&config.keypair.private_key, signedBytes, signedSize, &outSignature) != 0;
}

bool VerifyFrameSignature(const Config& config, const FramePacket& frame) {
    if (!config.requireSignatures || !IsValidatorFrame(frame.header.kind)) return true;
    const uint16_t signer = frame.header.flags;
    if (!IsValidSigner(config, signer) || !config.hasValidatorKey[signer]) return false;
    if (!frame.hasSignature) return false;
    uint8_t signedBytes[NP_FRAME_HEADER_WIRE_SIZE + MaxInlinePayload];
    uint32_t signedSize = 0;
    if (!BuildSignedBytes(frame.header, frame.payload, frame.payloadSize, signedBytes, sizeof(signedBytes), signedSize)) return false;
    np_signature sig{};
    std::memcpy(sig.bytes, frame.signature, SignatureBytes);
    return np_crypto_verify(&config.validatorKeys[signer], signedBytes, signedSize, &sig) != 0;
}

void PinTileIfEnabled(const Config& config, const char* tile, uint32_t core) {
    if (!config.pinTiles) return;
    const uint32_t cpuCount = std::max<uint32_t>(1u, np_detect_cpu_count());
    const uint32_t cpu = core % cpuCount;
    if (!np_pin_current_thread(cpu)) std::cerr << "warning: could not pin " << tile << " to cpu " << cpu << "\n";
}

void PushOrBackpressure(np_ring* ring, const void* item, np_tile_metrics* metrics) {
    if (!np_ring_push(ring, item)) np_tile_metrics_add_backpressure(metrics, 1u);
    else np_tile_metrics_add_emitted(metrics, 1u);
}

uint32_t TxFanoutShard(const Config& config, const NetOut& out) {
    return np_netfanout_pick_tx(out.header.kind, out.header.lane, out.header.digest_low ^ out.header.digest_high, config.netTxTiles);
}

template <std::size_t N>
void PushNetOutToTx(const Config& config, std::array<np_ring, N>& txRings, const NetOut& out, np_tile_metrics* metrics, NodeCounters& counters) {
    const uint32_t shard = std::min<uint32_t>(TxFanoutShard(config, out), static_cast<uint32_t>(N - 1u));
    counters.egressFanoutPicks.fetch_add(1u);
    PushOrBackpressure(&txRings[shard], &out, metrics);
}


bool BuildWirePacket(const Config& config, const NetOut& out, uint8_t* packet, uint32_t capacity, uint32_t& bytes, NodeCounters& counters, np_tile_metrics& metrics) {
    if (out.payloadSize > MaxInlinePayload) { counters.sendDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics, 1u); return false; }
    np_frame_header header = out.header; header.payload_size = out.payloadSize;
    if (!np_frame_encode_header(&header, packet, capacity)) { counters.sendDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics, 1u); return false; }
    if (out.payloadSize != 0u) std::memcpy(packet + NP_FRAME_HEADER_WIRE_SIZE, out.payload, out.payloadSize);
    bytes = NP_FRAME_HEADER_WIRE_SIZE + out.payloadSize;
    if (config.requireSignatures && IsValidatorFrame(header.kind) && !out.forceUnsigned) {
        np_signature sig{};
        if (!SignFrame(config, header, out.payload, out.payloadSize, sig)) { counters.sendDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics, 1u); return false; }
        std::memcpy(packet + bytes, sig.bytes, SignatureBytes);
        bytes += SignatureBytes;
    }
    return true;
}

void EncodeAndSend(SocketHandle sock, const Config& config, const Endpoint& endpoint, const NetOut& out, NodeCounters& counters, np_tile_metrics& metrics) {
    uint8_t packet[NP_FRAME_HEADER_WIRE_SIZE + MaxInlinePayload + SignatureBytes];
    uint32_t bytes = 0;
    if (!BuildWirePacket(config, out, packet, static_cast<uint32_t>(sizeof(packet)), bytes, counters, metrics)) return;
    const int sent = sendto(sock, reinterpret_cast<const char*>(packet), static_cast<int>(bytes), 0, reinterpret_cast<const sockaddr*>(&endpoint.addr), sizeof(endpoint.addr));
    if (sent != static_cast<int>(bytes)) { counters.sendDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics, 1u); return; }
    counters.txPackets.fetch_add(1u);
}

void SendToEndpointGroup(SocketHandle sock, const Config& config, const std::vector<Endpoint>& endpoints, const NetOut& out, NodeCounters& counters, np_tile_metrics& metrics) {
    if (endpoints.empty()) return;
    if (config.transportQos) {
        np_qos_policy qpolicy{};
        np_qos_policy_default(&qpolicy);
        qpolicy.enabled = 1u;
        qpolicy.max_tokens = config.qosMaxTokens;
        qpolicy.refill_per_tick = config.qosRefillPerTick;
        qpolicy.congestion_low = config.qosCongestionLow;
        qpolicy.congestion_high = config.qosCongestionHigh;
        qpolicy.low_priority_drop_score = config.qosLowPriorityDropScore;
        std::array<np_qos_class_state, NP_QOS_CLASS_COUNT> qstates{};
        for (uint32_t qi = 0; qi < NP_QOS_CLASS_COUNT; ++qi) np_qos_state_init(&qstates[qi], qi, &qpolicy);
        const uint32_t queuedProbe = static_cast<uint32_t>(std::min<std::size_t>(endpoints.size(), 4096u));
        np_qos_decision qd = np_qos_admit(qstates.data(), NP_QOS_CLASS_COUNT, &qpolicy, out.header.kind, 0, queuedProbe, out.payloadSize + NP_FRAME_HEADER_WIRE_SIZE, NowNs());
        if (qd.congestion_level != 0u) counters.qosCongested.fetch_add(1u);
        counters.qosDigest.store(qd.digest);
        if (!qd.allowed) {
            counters.qosDropped.fetch_add(1u);
            counters.sendDrops.fetch_add(1u);
            np_tile_metrics_add_dropped(&metrics, 1u);
            return;
        }
        counters.qosAllowed.fetch_add(1u);
    }
    if (config.peerEgressQueues) {
        uint8_t packetProbe[NP_FRAME_HEADER_WIRE_SIZE + MaxInlinePayload + SignatureBytes];
        uint32_t bytesProbe = 0;
        if (BuildWirePacket(config, out, packetProbe, static_cast<uint32_t>(sizeof(packetProbe)), bytesProbe, counters, metrics)) {
            np_egress_policy policy{};
            np_egress_policy_default(&policy);
            policy.enabled = 1u;
            policy.max_group_packets = config.egressGroupSize;
            policy.peer_packet_budget = config.egressPeerPacketBudget;
            policy.peer_byte_budget = config.egressPeerByteBudget;
            policy.throttle_score = config.egressThrottleScore;
            policy.fairness_quantum = config.egressFairnessQuantum;
            std::array<np_egress_peer_state, NP_EGRESS_MAX_PEERS> peers{};
            const uint32_t peerCount = std::min<uint32_t>(static_cast<uint32_t>(endpoints.size()), NP_EGRESS_MAX_PEERS);
            for (uint32_t i = 0; i < peerCount; ++i) {
                np_egress_peer_init(&peers[i], i, 0);
                if (np_egress_enqueue(&peers[i], &policy, bytesProbe, NowNs())) counters.egressPeerQueues.fetch_add(1u);
                else counters.egressPeerDrops.fetch_add(1u);
            }
            np_egress_group_plan plan{};
            if (np_egress_build_group(peers.data(), peerCount, &policy, bytesProbe, NowNs(), &plan) != 0u) {
                counters.egressGroupedPackets.fetch_add(plan.packet_count);
                counters.egressGroupFlushes.fetch_add(1u);
                counters.egressFairRounds.fetch_add(plan.peer_count);
                counters.egressPeerThrottles.fetch_add(plan.throttled_count);
                counters.egressPlanDigest.store(plan.digest);
            }
        }
    }
    if (config.linuxPerf && config.udpBatch && np_linux_udp_batch_supported()) {
        uint8_t packet[NP_FRAME_HEADER_WIRE_SIZE + MaxInlinePayload + SignatureBytes];
        uint32_t bytes = 0;
        if (!BuildWirePacket(config, out, packet, static_cast<uint32_t>(sizeof(packet)), bytes, counters, metrics)) return;
        std::array<np_udp_send_packet, NP_LINUX_MAX_BATCH> batch{};
        std::size_t offset = 0;
        while (offset < endpoints.size()) {
            const std::size_t count = std::min<std::size_t>(std::min<std::size_t>(config.udpBatchSize, NP_LINUX_MAX_BATCH), endpoints.size() - offset);
            for (std::size_t i = 0; i < count; ++i) {
                batch[i].data = packet;
                batch[i].size = bytes;
                batch[i].to_ip_be = endpoints[offset + i].addr.sin_addr.s_addr;
                batch[i].to_port = endpoints[offset + i].port;
            }
            np_linux_batch_stats stats{};
            const int sent = np_linux_send_udp_batch(static_cast<int>(sock), batch.data(), static_cast<uint32_t>(count), &stats);
            counters.udpBatchSendCalls.fetch_add(stats.calls);
            counters.udpBatchSendPackets.fetch_add(stats.packets);
            if (sent > 0) counters.txPackets.fetch_add(static_cast<uint64_t>(sent));
            if (sent < static_cast<int>(count)) {
                counters.sendDrops.fetch_add(static_cast<uint64_t>(count - std::max<int>(sent, 0)));
                np_tile_metrics_add_dropped(&metrics, static_cast<uint64_t>(count - std::max<int>(sent, 0)));
            }
            offset += count;
        }
        return;
    }
    for (const Endpoint& endpoint : endpoints) EncodeAndSend(sock, config, endpoint, out, counters, metrics);
}

void SendOut(SocketHandle sock, const Config& config, const NetOut& out, NodeCounters& counters, np_tile_metrics& metrics) {
    if ((out.targetMask & 1u) != 0u) SendToEndpointGroup(sock, config, config.peers, out, counters, metrics);
    if ((out.targetMask & 2u) != 0u) SendToEndpointGroup(sock, config, config.receiptTargets, out, counters, metrics);
}


void NetRxTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t tileIndex, uint32_t core) {
    PinTileIfEnabled(config, "net-rx", core);
    counters.netRxTilesStarted.fetch_add(1u);
    SocketHandle sock = InvalidSocket;
    uint64_t rxSeq = 0;
    try {
        const bool useReusePort = config.linuxPerf && config.reuseportFanout > 1u && tileIndex < config.reuseportFanout;
        sock = OpenSocket(config.bind, useReusePort, &counters);
        counters.netRxSockets.fetch_add(1u);
        if (config.linuxPerf && np_linux_tune_udp_socket(static_cast<int>(sock), config.busyPollUs, config.socketRecvBuf, config.socketSendBuf)) counters.linuxTuneOk.fetch_add(1u);
        std::unordered_set<uint32_t> knownPeers;
        for (const Endpoint& peer : config.peers) knownPeers.insert(EndpointKey(peer));
        std::unordered_map<uint32_t, np_ingress_peer_state> ingressPeers;
        np_ingress_policy ingressPolicy{};
        np_ingress_policy_default(&ingressPolicy);
        ingressPolicy.enabled = config.ingressProtection ? 1u : 0u;
        ingressPolicy.max_tokens = config.ingressMaxTokens;
        ingressPolicy.refill_per_tick = config.ingressRefillPerTick;
        ingressPolicy.queue_high = config.ingressQueueHigh;
        ingressPolicy.malformed_burst = config.ingressMalformedBurst;
        ingressPolicy.low_score_drop = config.ingressLowScoreDrop;
        ingressPolicy.quarantine_unknown_validators = (config.ingressQuarantineUnknown || config.requireKnownPeers) ? 1u : 0u;
        ingressPolicy.quarantine_ns = config.ingressQuarantineMs * 1000000ull;
        auto admitIngress = [&](NetPacket& packet, uint32_t rxRing) -> bool {
            if (!config.ingressProtection) return true;
            np_frame_header header{};
            const bool decoded = np_frame_decode_header(packet.bytes, packet.size, &header) != 0 && np_frame_validate_header(&header, packet.size) != 0 && header.payload_size <= MaxInlinePayload;
            const uint16_t kind = decoded ? header.kind : 0u;
            const bool validatorFrame = decoded && IsValidatorFrame(kind);
            const uint32_t peerKey = EndpointKey(packet.fromIp, packet.fromPort);
            auto it = ingressPeers.find(peerKey);
            if (it == ingressPeers.end()) {
                np_ingress_peer_state state{};
                np_ingress_peer_init(&state, peerKey, &ingressPolicy);
                it = ingressPeers.emplace(peerKey, state).first;
            }
            const uint32_t peerKnown = knownPeers.find(peerKey) != knownPeers.end() ? 1u : 0u;
            const uint32_t queuedPackets = static_cast<uint32_t>(std::min<uint64_t>(np_ring_size(&rings.netToParse[rxRing]), UINT32_MAX));
            np_ingress_decision decision = np_ingress_admit(&it->second, &ingressPolicy, kind, validatorFrame ? 1u : 0u, peerKnown, decoded ? 0u : 1u, it->second.score, queuedPackets, packet.size, NowNs());
            counters.ingressDigest.store(decision.digest);
            if (!decision.allowed) {
                counters.ingressDropped.fetch_add(1u);
                if (!decoded || decision.drop_reason == NP_INGRESS_DROP_MALFORMED_RATE) { counters.ingressMalformed.fetch_add(1u); counters.decodeDrops.fetch_add(1u); }
                if (decision.drop_reason == NP_INGRESS_DROP_UNKNOWN_VALIDATOR) { counters.ingressUnknownRejects.fetch_add(1u); counters.knownPeerRejects.fetch_add(1u); }
                if (decision.drop_reason == NP_INGRESS_DROP_QUARANTINED) counters.ingressQuarantined.fetch_add(1u);
                if (decision.drop_reason == NP_INGRESS_DROP_LOW_SCORE) counters.ingressLowScoreDrops.fetch_add(1u);
                if (decision.drop_reason == NP_INGRESS_DROP_QUEUE_PRESSURE) counters.ingressQueueDrops.fetch_add(1u);
                if (decision.drop_reason == NP_INGRESS_DROP_TOKEN_EMPTY) counters.ingressTokenDrops.fetch_add(1u);
                np_tile_metrics_add_dropped(&metrics.net, 1u);
                return false;
            }
            counters.ingressAllowed.fetch_add(1u);
            return true;
        };
        uint64_t lastIngressTickNs = NowNs();
        while (running.load(std::memory_order_relaxed)) {
            const uint64_t nowForIngress = NowNs();
            if (config.ingressProtection && nowForIngress - lastIngressTickNs > 10000000ull) {
                std::vector<np_ingress_peer_state> tickPeers;
                tickPeers.reserve(ingressPeers.size());
                for (auto& kv : ingressPeers) tickPeers.push_back(kv.second);
                if (!tickPeers.empty()) {
                    np_ingress_tick(tickPeers.data(), static_cast<uint32_t>(std::min<std::size_t>(tickPeers.size(), UINT32_MAX)), &ingressPolicy, nowForIngress);
                    std::size_t idx = 0;
                    for (auto& kv : ingressPeers) kv.second = tickPeers[idx++];
                }
                lastIngressTickNs = nowForIngress;
            }
            bool didWork = false;
            if (config.linuxPerf && config.udpBatch && np_linux_udp_batch_supported()) {
                std::array<NetPacket, NP_LINUX_MAX_BATCH> packets{};
                std::array<np_udp_recv_packet, NP_LINUX_MAX_BATCH> batch{};
                const uint32_t count = std::min<uint32_t>(std::max<uint32_t>(1u, config.udpBatchSize), NP_LINUX_MAX_BATCH);
                for (uint32_t i = 0; i < count; ++i) {
                    batch[i].data = packets[i].bytes;
                    batch[i].capacity = sizeof(packets[i].bytes);
                }
                np_linux_batch_stats stats{};
                const int receivedBatch = np_linux_recv_udp_batch(static_cast<int>(sock), batch.data(), count, &stats);
                counters.udpBatchRecvCalls.fetch_add(stats.calls);
                counters.udpBatchRecvPackets.fetch_add(stats.packets);
                for (int bi = 0; bi < receivedBatch; ++bi) {
                    ++rxSeq;
                    if (config.faultsMode.dropEvery != 0u && (rxSeq % config.faultsMode.dropEvery) == 0u) { counters.faultDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics.net, 1u); continue; }
                    if (config.faultsMode.delayNetUs != 0u) std::this_thread::sleep_for(std::chrono::microseconds(config.faultsMode.delayNetUs));
                    packets[bi].size = batch[bi].size;
                    packets[bi].fromIp = batch[bi].from_ip_be;
                    packets[bi].fromPort = batch[bi].from_port;
                    counters.rxPackets.fetch_add(1u);
                    np_tile_metrics_add_received(&metrics.net, 1u);
                    const uint32_t rxRing = np_netfanout_pick_rx(static_cast<uint64_t>(tileIndex), config.netRxTiles);
                    counters.ingressFanoutPicks.fetch_add(1u);
                    if (!admitIngress(packets[bi], rxRing)) continue;
                    PushOrBackpressure(&rings.netToParse[rxRing], &packets[bi], &metrics.net);
                    didWork = true;
                }
            } else {
                for (uint32_t i = 0; i < std::max<uint32_t>(1u, config.rxPacketBudget); ++i) {
                    NetPacket packet{};
                    sockaddr_in from{};
#ifdef _WIN32
                    int fromLen = sizeof(from);
#else
                    socklen_t fromLen = sizeof(from);
#endif
                    const int received = recvfrom(sock, reinterpret_cast<char*>(packet.bytes), sizeof(packet.bytes), 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
                    if (received <= 0) break;
                    ++rxSeq;
                    if (config.faultsMode.dropEvery != 0u && (rxSeq % config.faultsMode.dropEvery) == 0u) { counters.faultDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics.net, 1u); continue; }
                    if (config.faultsMode.delayNetUs != 0u) std::this_thread::sleep_for(std::chrono::microseconds(config.faultsMode.delayNetUs));
                    packet.size = static_cast<uint32_t>(received);
                    packet.fromIp = from.sin_addr.s_addr;
                    packet.fromPort = ntohs(from.sin_port);
                    counters.rxPackets.fetch_add(1u);
                    np_tile_metrics_add_received(&metrics.net, 1u);
                    const uint32_t rxRing = np_netfanout_pick_rx(static_cast<uint64_t>(tileIndex), config.netRxTiles);
                    counters.ingressFanoutPicks.fetch_add(1u);
                    if (!admitIngress(packet, rxRing)) continue;
                    PushOrBackpressure(&rings.netToParse[rxRing], &packet, &metrics.net);
                    didWork = true;
                }
            }
            if (!didWork) { np_tile_metrics_add_busy(&metrics.net, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
        }
    } catch (...) { running.store(false); }
    if (sock != InvalidSocket) CloseSocket(sock);
}

void NetTxTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t tileIndex, uint32_t core) {
    PinTileIfEnabled(config, "net-tx", core);
    counters.netTxTilesStarted.fetch_add(1u);
    SocketHandle sock = InvalidSocket;
    try {
        /* TX uses its own socket so RX can stay hot and avoid egress stalls. */
        sock = socket(AF_INET, SOCK_DGRAM, 0);
        if (sock == InvalidSocket) throw std::runtime_error("tx socket failed");
        SetNonBlocking(sock);
        counters.netTxSockets.fetch_add(1u);
        if (config.linuxPerf && np_linux_tune_udp_socket(static_cast<int>(sock), config.busyPollUs, config.socketRecvBuf, config.socketSendBuf)) counters.linuxTuneOk.fetch_add(1u);
        std::unordered_set<uint32_t> knownPeers;
        for (const Endpoint& peer : config.peers) knownPeers.insert(EndpointKey(peer));
        std::unordered_map<uint32_t, np_ingress_peer_state> ingressPeers;
        np_ingress_policy ingressPolicy{};
        np_ingress_policy_default(&ingressPolicy);
        ingressPolicy.enabled = config.ingressProtection ? 1u : 0u;
        ingressPolicy.max_tokens = config.ingressMaxTokens;
        ingressPolicy.refill_per_tick = config.ingressRefillPerTick;
        ingressPolicy.queue_high = config.ingressQueueHigh;
        ingressPolicy.malformed_burst = config.ingressMalformedBurst;
        ingressPolicy.low_score_drop = config.ingressLowScoreDrop;
        ingressPolicy.quarantine_unknown_validators = (config.ingressQuarantineUnknown || config.requireKnownPeers) ? 1u : 0u;
        ingressPolicy.quarantine_ns = config.ingressQuarantineMs * 1000000ull;
        auto admitIngress = [&](NetPacket& packet, uint32_t rxRing) -> bool {
            if (!config.ingressProtection) return true;
            np_frame_header header{};
            const bool decoded = np_frame_decode_header(packet.bytes, packet.size, &header) != 0 && np_frame_validate_header(&header, packet.size) != 0 && header.payload_size <= MaxInlinePayload;
            const uint16_t kind = decoded ? header.kind : 0u;
            const bool validatorFrame = decoded && IsValidatorFrame(kind);
            const uint32_t peerKey = EndpointKey(packet.fromIp, packet.fromPort);
            auto it = ingressPeers.find(peerKey);
            if (it == ingressPeers.end()) {
                np_ingress_peer_state state{};
                np_ingress_peer_init(&state, peerKey, &ingressPolicy);
                it = ingressPeers.emplace(peerKey, state).first;
            }
            const uint32_t peerKnown = knownPeers.find(peerKey) != knownPeers.end() ? 1u : 0u;
            const uint32_t queuedPackets = static_cast<uint32_t>(std::min<uint64_t>(np_ring_size(&rings.netToParse[rxRing]), UINT32_MAX));
            np_ingress_decision decision = np_ingress_admit(&it->second, &ingressPolicy, kind, validatorFrame ? 1u : 0u, peerKnown, decoded ? 0u : 1u, it->second.score, queuedPackets, packet.size, NowNs());
            counters.ingressDigest.store(decision.digest);
            if (!decision.allowed) {
                counters.ingressDropped.fetch_add(1u);
                if (!decoded || decision.drop_reason == NP_INGRESS_DROP_MALFORMED_RATE) { counters.ingressMalformed.fetch_add(1u); counters.decodeDrops.fetch_add(1u); }
                if (decision.drop_reason == NP_INGRESS_DROP_UNKNOWN_VALIDATOR) { counters.ingressUnknownRejects.fetch_add(1u); counters.knownPeerRejects.fetch_add(1u); }
                if (decision.drop_reason == NP_INGRESS_DROP_QUARANTINED) counters.ingressQuarantined.fetch_add(1u);
                if (decision.drop_reason == NP_INGRESS_DROP_LOW_SCORE) counters.ingressLowScoreDrops.fetch_add(1u);
                if (decision.drop_reason == NP_INGRESS_DROP_QUEUE_PRESSURE) counters.ingressQueueDrops.fetch_add(1u);
                if (decision.drop_reason == NP_INGRESS_DROP_TOKEN_EMPTY) counters.ingressTokenDrops.fetch_add(1u);
                np_tile_metrics_add_dropped(&metrics.net, 1u);
                return false;
            }
            counters.ingressAllowed.fetch_add(1u);
            return true;
        };
        uint64_t lastIngressTickNs = NowNs();
        while (running.load(std::memory_order_relaxed)) {
            const uint64_t nowForIngress = NowNs();
            if (config.ingressProtection && nowForIngress - lastIngressTickNs > 10000000ull) {
                std::vector<np_ingress_peer_state> tickPeers;
                tickPeers.reserve(ingressPeers.size());
                for (auto& kv : ingressPeers) tickPeers.push_back(kv.second);
                if (!tickPeers.empty()) {
                    np_ingress_tick(tickPeers.data(), static_cast<uint32_t>(std::min<std::size_t>(tickPeers.size(), UINT32_MAX)), &ingressPolicy, nowForIngress);
                    std::size_t idx = 0;
                    for (auto& kv : ingressPeers) kv.second = tickPeers[idx++];
                }
                lastIngressTickNs = nowForIngress;
            }
            bool didWork = false;
            NetOut out{};
            np_txbatch_policy batchPolicy{};
            np_txbatch_policy_default(&batchPolicy);
            batchPolicy.enabled = config.txSourceBatch ? 1u : 0u;
            batchPolicy.max_frames = config.txSourceBatchSize;
            batchPolicy.max_bytes = config.txSourceBatchBytes;
            batchPolicy.max_delay_ns = config.txSourceBatchDelayNs;
            auto drainOut = [&](np_ring& ring, uint32_t sourceId) {
                uint32_t budget = std::max<uint32_t>(1u, config.txPacketBudget);
                if (config.txSourceBatch) budget = std::min<uint32_t>(budget, config.txSourceBatchSize);
                np_txbatch_state batch{};
                np_txbatch_reset(&batch, sourceId, NowNs());
                bool sourceDidWork = false;
                while (budget-- != 0u) {
                    if (!np_ring_pop(&ring, &out)) break;
                    didWork = true;
                    sourceDidWork = true;
                    np_tile_metrics_add_received(&metrics.net, 1u);
                    SendOut(sock, config, out, counters, metrics.net);
                    np_tile_metrics_add_emitted(&metrics.net, 1u);
                    const uint32_t wireEstimate = NP_FRAME_HEADER_WIRE_SIZE + out.payloadSize + ((config.requireSignatures && IsValidatorFrame(out.header.kind) && !out.forceUnsigned) ? SignatureBytes : 0u);
                    counters.txSourceBatchFrames.fetch_add(1u);
                    if (config.txSourceBatch && np_txbatch_add(&batch, &batchPolicy, wireEstimate, NowNs())) break;
                }
                if (sourceDidWork && config.txSourceBatch) counters.txSourceBatchFlushes.fetch_add(1u);
            };
            const uint32_t txShard = std::min<uint32_t>(tileIndex, config.netTxTiles - 1u);
            uint32_t sourceId = txShard * 64u;
            drainOut(rings.pulseToNet[txShard], sourceId++);
            drainOut(rings.certToNet[txShard], sourceId++);
            drainOut(rings.finalityToNet[txShard], sourceId++);
            drainOut(rings.recoverToNet[txShard], sourceId++);
            drainOut(rings.checkpointToNet[txShard], sourceId++);
            for (uint32_t i = 0; i < config.lockTiles; ++i) drainOut(rings.lockToNet[i][txShard], sourceId++);
            counters.txDrainRounds.fetch_add(1u);
            if (!didWork) { np_tile_metrics_add_busy(&metrics.net, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
            (void)tileIndex;
        }
    } catch (...) { running.store(false); }
    if (sock != InvalidSocket) CloseSocket(sock);
}

void ParseTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t core) {
    PinTileIfEnabled(config, "parse", core);
    while (running.load(std::memory_order_relaxed)) {
        NetPacket packet{};
        bool havePacket = false;
        for (uint32_t rx = 0; rx < config.netRxTiles; ++rx) {
            if (np_ring_pop(&rings.netToParse[rx], &packet)) { havePacket = true; break; }
        }
        if (!havePacket) { np_tile_metrics_add_busy(&metrics.parse, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); continue; }
        np_tile_metrics_add_received(&metrics.parse, 1u);
        FramePacket frame{};
        if (!np_frame_decode_header(packet.bytes, packet.size, &frame.header) || !np_frame_validate_header(&frame.header, packet.size)) { counters.decodeDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics.parse, 1u); continue; }
        if (frame.header.payload_size > MaxInlinePayload || packet.size < NP_FRAME_HEADER_WIRE_SIZE + frame.header.payload_size) { counters.decodeDrops.fetch_add(1u); np_tile_metrics_add_dropped(&metrics.parse, 1u); continue; }
        frame.payloadSize = frame.header.payload_size;
        frame.signedSize = NP_FRAME_HEADER_WIRE_SIZE + frame.payloadSize;
        if (packet.size >= frame.signedSize + SignatureBytes) { frame.hasSignature = true; std::memcpy(frame.signature, packet.bytes + frame.signedSize, SignatureBytes); }
        frame.fromIp = packet.fromIp;
        frame.fromPort = packet.fromPort;
        if (frame.payloadSize != 0u) std::memcpy(frame.payload, packet.bytes + NP_FRAME_HEADER_WIRE_SIZE, frame.payloadSize);
        const uint32_t shard = frame.header.kind == NP_FRAME_TX_BATCH ? np_route_lane(frame.header.lane, config.verifyTiles) : np_route_shard_u64(frame.header.digest_low ^ frame.header.flags, config.verifyTiles);
        PushOrBackpressure(&rings.parseToVerify[shard], &frame, &metrics.parse);
    }
}

void VerifyTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t shard, uint32_t core) {
    PinTileIfEnabled(config, "verify", core);
    np_tile_metrics& mine = metrics.verify[shard];
    std::unordered_set<uint32_t> knownPeers;
    for (const Endpoint& peer : config.peers) knownPeers.insert(EndpointKey(peer));
    std::unordered_map<uint32_t, np_peer_score> peerScores;
    std::unordered_set<uint64_t> seenValidatorFrames;
    while (running.load(std::memory_order_relaxed)) {
        FramePacket frame{};
        if (!np_ring_pop(&rings.parseToVerify[shard], &frame)) { np_tile_metrics_add_busy(&mine, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); continue; }
        np_tile_metrics_add_received(&mine, 1u);
        const uint32_t peerKey = EndpointKey(frame.fromIp, frame.fromPort);
        np_peer_score& peerScore = peerScores[peerKey];
        if (config.requireKnownPeers && IsValidatorFrame(frame.header.kind) && knownPeers.find(peerKey) == knownPeers.end()) {
            counters.knownPeerRejects.fetch_add(1u); counters.peerBadFrames.fetch_add(1u); np_peer_score_bad(&peerScore);
            counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue;
        }
        if (np_peer_score_should_throttle(&peerScore, config.peerThrottleScore)) {
            counters.peerThrottled.fetch_add(1u); counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue;
        }
        if (IsValidatorFrame(frame.header.kind) && (frame.header.network != config.networkId || frame.header.epoch != config.epoch)) {
            counters.peerBadFrames.fetch_add(1u); np_peer_score_bad(&peerScore);
            counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue;
        }
        if (!FrameMatchesDigest(frame)) { counters.peerBadFrames.fetch_add(1u); np_peer_score_bad(&peerScore); counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue; }
        if (IsValidatorFrame(frame.header.kind)) {
            const uint64_t replayKey = np_peer_frame_replay_key(frame.header.network, frame.header.epoch, frame.header.pulse, frame.header.lane, frame.header.kind, frame.header.flags, frame.header.digest_low, frame.header.digest_high);
            if (!seenValidatorFrames.insert(replayKey).second) {
                counters.frameReplayRejects.fetch_add(1u); counters.peerBadFrames.fetch_add(1u); np_peer_score_duplicate(&peerScore);
                counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue;
            }
        }
        if (config.strictAuth && IsValidatorFrame(frame.header.kind) && !IsValidSigner(config, frame.header.flags)) {
            counters.invalidSigners.fetch_add(1u); counters.peerBadFrames.fetch_add(1u); np_peer_score_bad(&peerScore);
            counters.verifyDrops.fetch_add(1u);
            np_tile_metrics_add_dropped(&mine, 1u);
            continue;
        }
        if (config.requireSignatures && IsValidatorFrame(frame.header.kind)) {
            if (!frame.hasSignature) { counters.missingSignatures.fetch_add(1u); counters.peerBadFrames.fetch_add(1u); np_peer_score_bad(&peerScore); counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue; }
            if (!VerifyFrameSignature(config, frame)) { counters.invalidSignatures.fetch_add(1u); counters.peerBadFrames.fetch_add(1u); np_peer_score_bad(&peerScore); counters.verifyDrops.fetch_add(1u); np_tile_metrics_add_dropped(&mine, 1u); continue; }
        }
        if (IsValidatorFrame(frame.header.kind)) { counters.peerGoodFrames.fetch_add(1u); np_peer_score_good(&peerScore); }
        if (frame.header.kind == NP_FRAME_TX_BATCH) {
            TxEvent event{}; event.source = frame.header; event.fromIp = frame.fromIp; event.fromPort = frame.fromPort; std::memcpy(&event.payload, frame.payload, sizeof(event.payload));
            PushOrBackpressure(&rings.verifyToData[shard], &event, &mine);
        } else if (frame.header.kind == NP_FRAME_CELL_LOCK) {
            LockEvent event{}; event.lock = frame.header; std::memcpy(&event.payload, frame.payload, sizeof(event.payload));
            counters.rxLocks.fetch_add(1u); PushOrBackpressure(&rings.verifyToCert[shard], &event, &mine);
        } else if (frame.header.kind == NP_FRAME_CERT || frame.header.kind == NP_FRAME_FINAL_RECEIPT) {
            FinalityEvent event{}; std::memcpy(&event.cert, frame.payload, sizeof(event.cert)); event.lane = frame.header.lane;
            counters.rxCerts.fetch_add(1u); PushOrBackpressure(&rings.verifyToFinality[shard], &event, &mine);
        } else if (frame.header.kind == NP_FRAME_DATA_REQUEST || frame.header.kind == NP_FRAME_DATA_SHARD) {
            RecoveryEvent event{}; std::memcpy(&event.payload, frame.payload, sizeof(event.payload)); event.lane = frame.header.lane; event.kind = frame.header.kind; event.pulse = frame.header.pulse;
            if (frame.header.kind == NP_FRAME_DATA_REQUEST) counters.repairRequests.fetch_add(1u); else counters.repairResponses.fetch_add(1u);
            PushOrBackpressure(&rings.verifyToRecover[shard], &event, &mine);
        } else if (frame.header.kind == NP_FRAME_RECOVERY || frame.header.kind == NP_FRAME_RECOVERY_VOTE || frame.header.kind == NP_FRAME_RECOVERY_CERT || frame.header.kind == NP_FRAME_EQUIVOCATION_PROOF || frame.header.kind == NP_FRAME_CONFLICT_PROOF) {
            RecoveryEvent event{}; std::memcpy(&event.payload, frame.payload, sizeof(event.payload)); event.lane = frame.header.lane; event.kind = frame.header.kind; event.pulse = frame.header.pulse;
            PushOrBackpressure(&rings.verifyToRecover[shard], &event, &mine);
        } else if (frame.header.kind == NP_FRAME_CHECKPOINT_FRAME || frame.header.kind == NP_FRAME_CHECKPOINT_VOTE || frame.header.kind == NP_FRAME_CHECKPOINT_CERT || frame.header.kind == NP_FRAME_CHECKPOINT_PRUNE_HINT) {
            if (frame.payloadSize != sizeof(CheckpointPayload)) {
                counters.checkpointInvalid.fetch_add(1u);
                np_tile_metrics_add_dropped(&mine, 1u);
                continue;
            }
            CheckpointPayload payload{};
            std::memcpy(&payload, frame.payload, sizeof(payload));
            np_checkpoint_record record = FromCheckpointPayload(payload);
            if (record.epoch != config.epoch || np_checkpoint_root_low(&record) != record.checkpoint_root_low || np_checkpoint_root_high(&record) != record.checkpoint_root_high) {
                counters.checkpointInvalid.fetch_add(1u);
                counters.peerBadFrames.fetch_add(1u);
                np_peer_score_bad(&peerScore);
                np_tile_metrics_add_dropped(&mine, 1u);
                continue;
            }
            counters.checkpointFramesRx.fetch_add(1u);
            counters.checkpointGossip.fetch_add(1u);
            if (frame.header.kind == NP_FRAME_CHECKPOINT_VOTE) counters.checkpointVotes.fetch_add(1u);
            else if (frame.header.kind == NP_FRAME_CHECKPOINT_CERT) counters.checkpointCertificates.fetch_add(1u);
            else if (frame.header.kind == NP_FRAME_CHECKPOINT_PRUNE_HINT) counters.checkpointPruneHints.fetch_add(1u);
            np_tile_metrics_add_emitted(&mine, 1u);
        } else if (frame.header.kind == NP_FRAME_PULSE) {
            counters.rxPulses.fetch_add(1u);
            np_tile_metrics_add_emitted(&mine, 1u);
        } else if (frame.header.kind == NP_FRAME_PEER_HELLO || frame.header.kind == NP_FRAME_PEER_STATUS) {
            counters.peerHellos.fetch_add(1u);
            if (frame.header.kind == NP_FRAME_PEER_STATUS) counters.peerStatusFrames.fetch_add(1u);
            if (frame.payloadSize == sizeof(PeerAdvertPayload)) {
                PeerAdvertPayload advert{};
                std::memcpy(&advert, frame.payload, sizeof(advert));
                if (!ValidatePeerAdvertPayload(config, advert, frame.header.flags)) {
                    counters.peerIdentityRejects.fetch_add(1u);
                    counters.peerBadFrames.fetch_add(1u);
                    np_peer_score_bad(&peerScore);
                    np_tile_metrics_add_dropped(&mine, 1u);
                    continue;
                }
                const uint64_t nowNs = NowNs();
                uint64_t rttUs = 0u;
                if (advert.sentNs != 0u && nowNs > advert.sentNs) rttUs = (nowNs - advert.sentNs) / 1000u;
                np_wan_peer_state wanPeer{};
                np_wan_peer_init(&wanPeer, advert.validatorId, advert.advertisedIpBe, advert.advertisedPort, advert.sessionNonce);
                wanPeer.identity_digest = advert.identityDigest;
                np_wan_peer_observe(&wanPeer, nowNs, rttUs, advert.scoreHint);
                CountPeerQuality(counters, wanPeer.quality);
                if (np_wan_peer_should_quarantine(&wanPeer, nowNs, config.quarantineScore, config.latencyQuarantineUs)) {
                    np_wan_peer_quarantine(&wanPeer, nowNs, config.quarantineMs);
                    counters.peerQuarantined.fetch_add(1u);
                    np_peer_score_bad(&peerScore);
                } else {
                    np_peer_score_good(&peerScore);
                }
                counters.peerAdvertises.fetch_add(1u);
                MaybeExportDiscoveredPeer(config, counters, advert);
            }
            np_tile_metrics_add_emitted(&mine, 1u);
        } else np_tile_metrics_add_dropped(&mine, 1u);
    }
}

void DataTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t core) {
    PinTileIfEnabled(config, "data", core);
    while (running.load(std::memory_order_relaxed)) {
        bool didWork = false;
        for (uint32_t shard = 0; shard < config.verifyTiles; ++shard) {
            TxEvent event{};
            while (np_ring_pop(&rings.verifyToData[shard], &event)) {
                didWork = true; np_tile_metrics_add_received(&metrics.data, 1u);
                const uint64_t expected = PayloadRootFor(event.payload.batch, event.payload.txCount, event.payload.cell, event.payload.txClass);
                if (config.requireDataAvailability && expected != event.payload.payloadRoot) {
                    counters.dataMissing.fetch_add(event.payload.txCount);
                    RecoveryEvent rec{}; rec.lane = event.source.lane; rec.pulse = event.source.pulse;
                    rec.payload.batch = event.payload.batch; rec.payload.cell = event.payload.cell; rec.payload.reason = 3u; rec.payload.signer = config.id;
                    rec.payload.digestLow = event.source.digest_low; rec.payload.digestHigh = event.source.digest_high; rec.payload.observedLow = expected; rec.payload.observedHigh = event.payload.payloadRoot;
                    PushOrBackpressure(&rings.verifyToRecover[shard], &rec, &metrics.data);
                    np_tile_metrics_add_dropped(&metrics.data, 1u);
                    continue;
                }
                counters.dataOk.fetch_add(event.payload.txCount);
                PushOrBackpressure(&rings.dataToPulse, &event, &metrics.data);
            }
        }
        if (!didWork) { np_tile_metrics_add_busy(&metrics.data, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
    }
}

void PulseTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t core) {
    PinTileIfEnabled(config, "pulse", core);
    uint64_t pulse = 0; auto nextPulse = std::chrono::steady_clock::now(); auto nextBackfill = std::chrono::steady_clock::now() + std::chrono::milliseconds(config.certBackfillEveryMs);
    while (running.load(std::memory_order_relaxed)) {
        bool didWork = false; const auto now = std::chrono::steady_clock::now();
        if (now >= nextPulse) {
            NetOut out{}; np_frame_header_init(&out.header, NP_FRAME_PULSE);
            out.header.network = config.networkId; out.header.epoch = config.epoch; out.header.pulse = pulse; out.header.lane = static_cast<uint16_t>(pulse % std::max<uint16_t>(1u, config.lanes)); out.header.flags = config.id;
            const uint64_t words[3] = {config.id, pulse, UINT64_C(0x50554c5345)}; const np_hash256 digest = np_hash_words(words, 3u);
            out.header.digest_low = digest.word[0]; out.header.digest_high = digest.word[1]; out.targetMask = 1u;
            PushNetOutToTx(config, rings.pulseToNet, out, &metrics.pulse, counters); counters.txPulses.fetch_add(1u); counters.currentPulse.store(pulse);
            if (config.peerRefreshEveryMs == 0u || (pulse % std::max<uint64_t>(1u, config.peerRefreshEveryMs / std::max<uint64_t>(1u, config.pulseMs))) == 0u) {
                NetOut hello{}; np_frame_header_init(&hello.header, NP_FRAME_PEER_HELLO);
                hello.header.network = config.networkId; hello.header.epoch = config.epoch; hello.header.pulse = pulse; hello.header.lane = 0u; hello.header.flags = config.id;
                const PeerAdvertPayload advert = MakePeerAdvertPayload(config, pulse);
                hello.payloadSize = sizeof(PeerAdvertPayload);
                std::memcpy(hello.payload, &advert, sizeof(advert));
                const uint64_t helloWords[5] = {config.id, pulse, advert.identityDigest, advert.discoveryDigest, UINT64_C(0x48454c4c4f)};
                const np_hash256 helloDigest = np_hash_words(helloWords, 5u);
                hello.header.digest_low = helloDigest.word[0]; hello.header.digest_high = config.sessionNonce ^ helloDigest.word[1]; hello.targetMask = 1u;
                PushNetOutToTx(config, rings.pulseToNet, hello, &metrics.pulse, counters); counters.txPeerHellos.fetch_add(1u);
                if (config.peerExchange && (pulse % 4u) == 0u) {
                    NetOut status = hello;
                    np_frame_header_init(&status.header, NP_FRAME_PEER_STATUS);
                    status.header.network = config.networkId; status.header.epoch = config.epoch; status.header.pulse = pulse; status.header.lane = 0u; status.header.flags = config.id;
                    status.header.digest_low = helloDigest.word[2] ^ advert.identityDigest;
                    status.header.digest_high = helloDigest.word[3] ^ advert.discoveryDigest;
                    PushNetOutToTx(config, rings.pulseToNet, status, &metrics.pulse, counters); counters.peerStatusFrames.fetch_add(1u);
                }
            }
            if (config.certBackfillEveryMs != 0u && now >= nextBackfill) {
                RecoveryPayload backfill{};
                backfill.batch = pulse;
                backfill.cell = 0u;
                backfill.reason = 6u;
                backfill.signer = config.id;
                const uint64_t words[4] = {config.id, pulse, config.sessionNonce, UINT64_C(0x434552544241434b)};
                const np_hash256 d = np_hash_words(words, 4u);
                backfill.digestLow = d.word[0];
                backfill.digestHigh = d.word[1];
                NetOut req{}; np_frame_header_init(&req.header, NP_FRAME_DATA_REQUEST);
                req.header.network = config.networkId; req.header.epoch = config.epoch; req.header.pulse = pulse; req.header.lane = 0u; req.header.flags = config.id;
                req.header.digest_low = backfill.digestLow; req.header.digest_high = backfill.digestHigh;
                req.payloadSize = sizeof(RecoveryPayload); req.targetMask = 1u;
                std::memcpy(req.payload, &backfill, sizeof(backfill));
                PushNetOutToTx(config, rings.pulseToNet, req, &metrics.pulse, counters);
                counters.certRepairRequests.fetch_add(1u);
                nextBackfill = now + std::chrono::milliseconds(config.certBackfillEveryMs);
            }
            if (config.faultsMode.equivocatePulse) {
                NetOut evil = out; evil.header.digest_high ^= UINT64_C(0xBAD0BAD0BAD0BAD0); evil.header.flags = static_cast<uint16_t>(config.id | 0x8000u);
                PushNetOutToTx(config, rings.pulseToNet, evil, &metrics.pulse, counters); counters.equivocatedPulses.fetch_add(1u);
            }
            ++pulse; nextPulse = now + std::chrono::milliseconds(config.pulseMs); didWork = true;
        }
        TxEvent event{};
        while (np_ring_pop(&rings.dataToPulse, &event)) {
            didWork = true; np_tile_metrics_add_received(&metrics.pulse, 1u);
            LockRequest request{}; request.source = event.source; request.payload = event.payload;
            const uint32_t lockShard = np_route_lane(event.source.lane, config.lockTiles);
            PushOrBackpressure(&rings.pulseToLock[lockShard], &request, &metrics.pulse);
            counters.txAccepted.fetch_add(event.payload.txCount);
        }
        if (!didWork) { np_tile_metrics_add_busy(&metrics.pulse, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
    }
}

void EmitRecovery(Rings& rings, np_ring& ring, np_tile_metrics& metrics, const RecoveryEvent& rec) {
    PushOrBackpressure(&ring, &rec, &metrics);
}

void LockTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, WalWriter& wal, uint32_t shard, uint32_t core) {
    PinTileIfEnabled(config, "lock", core);
    np_tile_metrics& mine = metrics.lock[shard];
    std::unordered_map<CellKey, np_hash256, CellKeyHash> lockedCells;
    uint64_t lockSeq = 0;
    while (running.load(std::memory_order_relaxed)) {
        LockRequest request{};
        if (!np_ring_pop(&rings.pulseToLock[shard], &request)) { np_tile_metrics_add_busy(&mine, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); continue; }
        ++lockSeq; np_tile_metrics_add_received(&mine, 1u);
        const np_hash256 order = DigestFor(request.payload, request.source.lane);
        const CellKey cellKey{request.source.epoch, request.source.pulse, request.source.lane, request.payload.cell};
        auto existing = lockedCells.find(cellKey);
        if (existing != lockedCells.end() && !np_hash_equal(existing->second, order)) {
            counters.incompatibleLocks.fetch_add(1u); counters.hotCellConflicts.fetch_add(request.payload.txCount);
            RecoveryEvent rec{}; rec.lane = request.source.lane; rec.pulse = request.source.pulse;
            rec.payload.batch = request.payload.batch; rec.payload.cell = request.payload.cell; rec.payload.reason = 2u; rec.payload.signer = config.id;
            rec.payload.digestLow = order.word[0]; rec.payload.digestHigh = order.word[1]; rec.payload.observedLow = existing->second.word[0]; rec.payload.observedHigh = existing->second.word[1];
            EmitRecovery(rings, rings.lockToRecover[shard], mine, rec);
            continue;
        }
        if (existing != lockedCells.end() && np_hash_equal(existing->second, order)) {
            counters.duplicateLocks.fetch_add(1u);
            np_tile_metrics_add_dropped(&mine, 1u);
            continue;
        }
        if (request.payload.txClass == 1u) {
            counters.yellowFallback.fetch_add(request.payload.txCount);
            RecoveryEvent rec{}; rec.lane = request.source.lane; rec.pulse = request.source.pulse;
            rec.payload.batch = request.payload.batch; rec.payload.cell = request.payload.cell; rec.payload.reason = 1u; rec.payload.signer = config.id; rec.payload.digestLow = order.word[0]; rec.payload.digestHigh = order.word[1];
            EmitRecovery(rings, rings.lockToRecover[shard], mine, rec);
            continue;
        }
        if (request.payload.txClass >= 2u) {
            counters.redRejected.fetch_add(request.payload.txCount);
            RecoveryEvent rec{}; rec.lane = request.source.lane; rec.pulse = request.source.pulse;
            rec.payload.batch = request.payload.batch; rec.payload.cell = request.payload.cell; rec.payload.reason = 4u; rec.payload.signer = config.id; rec.payload.digestLow = order.word[0]; rec.payload.digestHigh = order.word[1];
            EmitRecovery(rings, rings.lockToRecover[shard], mine, rec);
            continue;
        }
        lockedCells[cellKey] = order;
        np_frame_header header{}; np_frame_header_init(&header, NP_FRAME_CELL_LOCK);
        header.network = request.source.network; header.epoch = request.source.epoch; header.pulse = request.source.pulse; header.lane = request.source.lane; header.flags = config.id; header.payload_size = sizeof(TxPayload);
        header.digest_low = order.word[0]; header.digest_high = order.word[1];
        if (config.faultsMode.corruptLockEvery != 0u && (lockSeq % config.faultsMode.corruptLockEvery) == 0u) { header.digest_high ^= UINT64_C(0xA5A5A5A5A5A5A5A5); counters.corruptLocks.fetch_add(1u); }
        LockEvent event{}; event.lock = header; event.payload = request.payload; wal.lockLine(event);
        PushOrBackpressure(&rings.lockToCert[shard], &event, &mine);
        NetOut out{}; out.header = header; out.payloadSize = sizeof(TxPayload); out.targetMask = 1u; std::memcpy(out.payload, &request.payload, sizeof(request.payload));
        PushNetOutToTx(config, rings.lockToNet[shard], out, &mine, counters); counters.txLocks.fetch_add(1u);
    }
}

void CertTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, WalWriter& wal, uint32_t core) {
    PinTileIfEnabled(config, "cert", core);
    std::unordered_map<CertKey, CertState, CertKeyHash> states;
    std::unordered_map<CellKey, np_hash256, CellKeyHash> cellOrders;
    uint64_t certSeq = 0;
    while (running.load(std::memory_order_relaxed)) {
        bool didWork = false;
        auto handle = [&](const LockEvent& event) {
            if (!IsValidSigner(config, event.lock.flags)) { counters.invalidSigners.fetch_add(1u); np_tile_metrics_add_dropped(&metrics.cert, 1u); return; }
            const np_hash256 order{{event.lock.digest_low, event.lock.digest_high, 0u, 0u}};
            const CellKey cellKey{event.lock.epoch, event.lock.pulse, event.lock.lane, event.payload.cell};
            auto seen = cellOrders.find(cellKey);
            if (seen != cellOrders.end() && !np_hash_equal(seen->second, order)) {
                counters.incompatibleLocks.fetch_add(1u);
                RecoveryEvent rec{}; rec.lane = event.lock.lane; rec.pulse = event.lock.pulse;
                rec.payload.batch = event.payload.batch; rec.payload.cell = event.payload.cell; rec.payload.reason = 2u; rec.payload.signer = event.lock.flags;
                rec.payload.digestLow = order.word[0]; rec.payload.digestHigh = order.word[1]; rec.payload.observedLow = seen->second.word[0]; rec.payload.observedHigh = seen->second.word[1];
                PushOrBackpressure(&rings.verifyToRecover[0], &rec, &metrics.cert);
                return;
            }
            cellOrders.emplace(cellKey, order);
            CertKey key{event.lock.digest_low, event.lock.digest_high, event.payload.batch, event.lock.lane};
            CertState& state = states[key];
            const uint64_t bit = (UINT64_C(1) << event.lock.flags);
            if ((state.signers & bit) != 0u) { counters.duplicateLocks.fetch_add(1u); return; }
            state.txCount = event.payload.txCount; state.clientSendNs = event.payload.clientSendNs; state.cell = event.payload.cell; state.signers |= bit;
            if (!state.certified && PopCount64(state.signers) >= Quorum(config)) {
                state.certified = true;
                CertPayload cert{}; cert.batch = event.payload.batch; cert.txCount = event.payload.txCount; cert.clientSendNs = event.payload.clientSendNs; cert.finalizedNs = NowNs(); cert.signers = state.signers; cert.digestLow = event.lock.digest_low; cert.digestHigh = event.lock.digest_high; cert.cell = event.payload.cell;
                ++certSeq;
                if (config.requireSignatures) {
                    if (BuildQuorumProof(config, cert, event.lock.lane)) { counters.aggregateTagsBuilt.fetch_add(1u); counters.quorumProofsBuilt.fetch_add(1u); }
                    else { counters.aggregateTagsInvalid.fetch_add(1u); counters.quorumProofsInvalid.fetch_add(1u); }
                    if (config.faultsMode.corruptProofEvery != 0u && (certSeq % config.faultsMode.corruptProofEvery) == 0u) {
                        cert.aggregateTag[0] ^= 0x5Au;
                        counters.corruptProofs.fetch_add(1u);
                    }
                }
                wal.certLine(cert, event.lock.lane);
                wal.certIndexLine(cert, event.lock.lane, ReplayKeyForCert(cert, event.lock.lane));
                FinalityEvent finality{}; finality.cert = cert; finality.lane = event.lock.lane;
                PushOrBackpressure(&rings.certToFinality, &finality, &metrics.cert);
                NetOut out{}; np_frame_header_init(&out.header, NP_FRAME_CERT); out.header.network = event.lock.network; out.header.epoch = event.lock.epoch; out.header.pulse = event.lock.pulse; out.header.lane = event.lock.lane; out.header.flags = config.id; out.payloadSize = sizeof(CertPayload); out.targetMask = 1u | 2u;
                const np_hash256 certDigest = DigestForCert(cert, event.lock.lane); out.header.digest_low = certDigest.word[0]; out.header.digest_high = certDigest.word[1]; std::memcpy(out.payload, &cert, sizeof(cert));
                PushNetOutToTx(config, rings.certToNet, out, &metrics.cert, counters); counters.txCerts.fetch_add(1u);
            }
        };
        for (uint32_t shard = 0; shard < config.verifyTiles; ++shard) { LockEvent event{}; while (np_ring_pop(&rings.verifyToCert[shard], &event)) { didWork = true; np_tile_metrics_add_received(&metrics.cert, 1u); handle(event); } }
        for (uint32_t shard = 0; shard < config.lockTiles; ++shard) { LockEvent event{}; while (np_ring_pop(&rings.lockToCert[shard], &event)) { didWork = true; np_tile_metrics_add_received(&metrics.cert, 1u); handle(event); } }
        if (!didWork) { np_tile_metrics_add_busy(&metrics.cert, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
    }
}

void FinalityTile(const Config& config, const ReplayState& replay, Rings& rings, NodeCounters& counters, TileMetrics& metrics, uint32_t core) {
    PinTileIfEnabled(config, "finality", core);
    std::unordered_set<uint64_t> finalizedKeys = replay.certKeys;
    counters.replayLoaded.store(replay.certKeys.size(), std::memory_order_relaxed);
    counters.replayTxFinalized.store(replay.txFinalized, std::memory_order_relaxed);
    counters.certIndexEntries.fetch_add(replay.certKeys.size());
    auto handle = [&](const FinalityEvent& finality) {
        if (config.strictAuth && !ValidateSignerBitmap(config, finality.cert.signers)) {
            counters.invalidCertificates.fetch_add(1u);
            np_tile_metrics_add_dropped(&metrics.finality, 1u);
            return;
        }
        if (config.requireSignatures && !np_proof_backend_available(finality.cert.proofKind)) {
            counters.invalidCertificates.fetch_add(1u);
            counters.unsupportedProofs.fetch_add(1u);
            counters.quorumProofsInvalid.fetch_add(1u);
            np_tile_metrics_add_dropped(&metrics.finality, 1u);
            return;
        }
        if (config.requireSignatures && !VerifyQuorumProof(config, finality.cert, finality.lane)) {
            counters.invalidCertificates.fetch_add(1u);
            counters.aggregateTagsInvalid.fetch_add(1u);
            counters.quorumProofsInvalid.fetch_add(1u);
            np_tile_metrics_add_dropped(&metrics.finality, 1u);
            return;
        }
        const uint64_t replayKey = ReplayKeyForCert(finality.cert, finality.lane);
        if (!finalizedKeys.insert(replayKey).second) {
            counters.replayRejects.fetch_add(1u);
            counters.duplicateCertificates.fetch_add(1u);
            counters.certGossipDuplicates.fetch_add(1u);
            return;
        }
        counters.certIndexEntries.fetch_add(1u);
        counters.certificates.fetch_add(1u);
        counters.txFinalized.fetch_add(finality.cert.txCount);
        counters.finalReceipts.fetch_add(1u);
        const uint32_t shard = np_route_lane(finality.lane, config.executeTiles);
        ExecuteEvent ex{}; ex.cert = finality.cert; ex.lane = finality.lane;
        PushOrBackpressure(&rings.finalityToExecute[shard], &ex, &metrics.finality);
        NetOut out{}; np_frame_header_init(&out.header, NP_FRAME_FINAL_RECEIPT); out.header.network = config.networkId; out.header.epoch = config.epoch; out.header.pulse = finality.cert.batch; out.header.lane = finality.lane; out.header.flags = config.id; out.payloadSize = sizeof(CertPayload); out.targetMask = 2u;
        const np_hash256 digest = DigestForCert(finality.cert, finality.lane); out.header.digest_low = digest.word[0]; out.header.digest_high = digest.word[1]; std::memcpy(out.payload, &finality.cert, sizeof(finality.cert));
        PushNetOutToTx(config, rings.finalityToNet, out, &metrics.finality, counters);
    };
    while (running.load(std::memory_order_relaxed)) {
        bool didWork = false; FinalityEvent finality{};
        while (np_ring_pop(&rings.certToFinality, &finality)) { didWork = true; np_tile_metrics_add_received(&metrics.finality, 1u); handle(finality); }
        for (uint32_t shard = 0; shard < config.verifyTiles; ++shard) { while (np_ring_pop(&rings.verifyToFinality[shard], &finality)) { didWork = true; np_tile_metrics_add_received(&metrics.finality, 1u); handle(finality); } }
        if (!didWork) { np_tile_metrics_add_busy(&metrics.finality, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
    }
}

void RecoverTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, WalWriter& wal, uint32_t core) {
    PinTileIfEnabled(config, "recover", core);
    std::unordered_map<RecoveryKey, RecoveryVoteState, RecoveryKeyHash> votes;

    auto emitRecoveryFrame = [&](const RecoveryEvent& rec) {
        NetOut out{};
        const uint16_t kind = rec.payload.reason == 2u ? NP_FRAME_CONFLICT_PROOF : NP_FRAME_RECOVERY;
        np_frame_header_init(&out.header, kind);
        out.header.network = config.networkId; out.header.epoch = config.epoch; out.header.pulse = rec.pulse; out.header.lane = rec.lane; out.header.flags = config.id;
        out.payloadSize = sizeof(RecoveryPayload); out.targetMask = 1u; out.header.digest_low = rec.payload.digestLow; out.header.digest_high = rec.payload.digestHigh;
        std::memcpy(out.payload, &rec.payload, sizeof(rec.payload));
        PushNetOutToTx(config, rings.recoverToNet, out, &metrics.recover, counters);
    };


    auto emitDataRepair = [&](const RecoveryEvent& rec, uint16_t kind) {
        NetOut out{}; np_frame_header_init(&out.header, kind);
        out.header.network = config.networkId; out.header.epoch = config.epoch; out.header.pulse = rec.pulse; out.header.lane = rec.lane; out.header.flags = config.id;
        out.payloadSize = sizeof(RecoveryPayload); out.targetMask = 1u; out.header.digest_low = rec.payload.digestLow; out.header.digest_high = rec.payload.digestHigh;
        std::memcpy(out.payload, &rec.payload, sizeof(rec.payload));
        PushNetOutToTx(config, rings.recoverToNet, out, &metrics.recover, counters);
        if (kind == NP_FRAME_DATA_REQUEST) counters.repairRequests.fetch_add(1u); else counters.repairResponses.fetch_add(1u);
    };

    auto emitRecoveryVote = [&](const RecoveryEvent& rec) {
        RecoveryPayload vote = rec.payload;
        vote.signer = config.id;
        NetOut out{}; np_frame_header_init(&out.header, NP_FRAME_RECOVERY_VOTE);
        out.header.network = config.networkId; out.header.epoch = config.epoch; out.header.pulse = rec.pulse; out.header.lane = rec.lane; out.header.flags = config.id;
        out.payloadSize = sizeof(RecoveryPayload); out.targetMask = 1u; out.header.digest_low = vote.digestLow; out.header.digest_high = vote.digestHigh;
        std::memcpy(out.payload, &vote, sizeof(vote));
        PushNetOutToTx(config, rings.recoverToNet, out, &metrics.recover, counters);
        counters.recoveryVotes.fetch_add(1u);
    };

    auto collectVote = [&](const RecoveryEvent& rec, uint16_t signer) {
        if (!IsValidSigner(config, signer)) { counters.invalidSigners.fetch_add(1u); return; }
        RecoveryKey key{rec.payload.batch, rec.payload.cell, rec.lane, rec.payload.reason};
        RecoveryVoteState& state = votes[key];
        const uint64_t bit = UINT64_C(1) << signer;
        if ((state.signers & bit) != 0u) return;
        state.signers |= bit;
        if (!state.certified && PopCount64(state.signers) >= Quorum(config)) {
            state.certified = true;
            counters.recoveryCertificates.fetch_add(1u);
            wal.recoveryCertLine(rec.payload, rec.lane, state.signers);
            wal.recoveryFinalLine(rec.payload, rec.lane, state.signers);
            NetOut out{}; np_frame_header_init(&out.header, NP_FRAME_RECOVERY_CERT);
            out.header.network = config.networkId; out.header.epoch = config.epoch; out.header.pulse = rec.pulse; out.header.lane = rec.lane; out.header.flags = config.id;
            out.payloadSize = sizeof(RecoveryPayload); out.targetMask = 1u; out.header.digest_low = rec.payload.digestLow; out.header.digest_high = rec.payload.digestHigh;
            RecoveryPayload payload = rec.payload;
            payload.observedLow = state.signers;
            std::memcpy(out.payload, &payload, sizeof(payload));
            PushNetOutToTx(config, rings.recoverToNet, out, &metrics.recover, counters);
        }
    };

    while (running.load(std::memory_order_relaxed)) {
        bool didWork = false;
        auto handle = [&](const RecoveryEvent& rec) {
            counters.recoveryFrames.fetch_add(1u);
            if (rec.payload.reason == 2u) counters.hotCellConflicts.fetch_add(1u);
            if (rec.payload.reason == 5u) counters.equivocationProofs.fetch_add(1u);
            wal.evidenceLine(rec.payload, rec.lane, rec.pulse);
            if (rec.kind == NP_FRAME_DATA_REQUEST) {
                emitDataRepair(rec, NP_FRAME_DATA_SHARD);
                return;
            }
            if (rec.kind == NP_FRAME_DATA_SHARD) {
                counters.repairResponses.fetch_add(1u);
                np_peer_score peer{}; np_peer_score_init(&peer); np_peer_score_repair(&peer);
                return;
            }
            if (rec.kind == NP_FRAME_RECOVERY_CERT) {
                counters.recoveryCertificates.fetch_add(1u);
                return;
            }
            if (rec.kind == NP_FRAME_RECOVERY_VOTE) {
                collectVote(rec, static_cast<uint16_t>(rec.payload.signer));
                return;
            }
            if (rec.payload.reason == 3u) emitDataRepair(rec, NP_FRAME_DATA_REQUEST);
            emitRecoveryFrame(rec);
            emitRecoveryVote(rec);
            collectVote(rec, config.id);
        };
        for (uint32_t shard = 0; shard < config.lockTiles; ++shard) { RecoveryEvent rec{}; while (np_ring_pop(&rings.lockToRecover[shard], &rec)) { didWork = true; np_tile_metrics_add_received(&metrics.recover, 1u); handle(rec); } }
        for (uint32_t shard = 0; shard < config.verifyTiles; ++shard) { RecoveryEvent rec{}; while (np_ring_pop(&rings.verifyToRecover[shard], &rec)) { didWork = true; np_tile_metrics_add_received(&metrics.recover, 1u); handle(rec); } }
        if (!didWork) { np_tile_metrics_add_busy(&metrics.recover, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
    }
}

void ExecuteTile(const Config& config, Rings& rings, NodeCounters& counters, TileMetrics& metrics, WalWriter& wal, uint32_t shard, uint32_t core) {
    PinTileIfEnabled(config, "execute", core);
    np_tile_metrics& mine = metrics.execute[shard];
    while (running.load(std::memory_order_relaxed)) {
        ExecuteEvent event{};
        if (!np_ring_pop(&rings.finalityToExecute[shard], &event)) { np_tile_metrics_add_busy(&mine, 1u); std::this_thread::sleep_for(std::chrono::microseconds(200)); continue; }
        np_tile_metrics_add_received(&mine, 1u);
        counters.txExecuted.fetch_add(event.cert.txCount);
        np_checkpoint_record checkpoint{};
        const bool builtCheckpoint = wal.stateDeltaLine(event.cert, event.lane, 1u, 0u, &checkpoint);
        if (builtCheckpoint) {
            CheckpointPayload payload = ToCheckpointPayload(checkpoint);
            counters.checkpointsBuilt.fetch_add(1u);
            counters.checkpointVotes.fetch_add(Quorum(config));
            counters.checkpointCertificates.fetch_add(1u);
            counters.checkpointFramesTx.fetch_add(3u);
            wal.checkpointVoteLine(payload, config.id);
            wal.checkpointCertLine(payload);
            wal.checkpointPruneLine(payload);
            auto emitCheckpoint = [&](uint16_t kind, uint64_t salt) {
                NetOut out{};
                np_frame_header_init(&out.header, kind);
                out.header.network = config.networkId;
                out.header.epoch = config.epoch;
                out.header.pulse = payload.toBatch;
                out.header.lane = event.lane;
                out.header.flags = config.id;
                out.payloadSize = sizeof(CheckpointPayload);
                out.targetMask = 1u;
                const uint64_t words[5] = {payload.sequence, payload.fromBatch, payload.toBatch, payload.checkpointRootLow, salt};
                const np_hash256 digest = np_hash_words(words, 5u);
                out.header.digest_low = digest.word[0];
                out.header.digest_high = digest.word[1] ^ payload.checkpointRootHigh;
                std::memcpy(out.payload, &payload, sizeof(payload));
                PushNetOutToTx(config, rings.checkpointToNet, out, &mine, counters);
            };
            emitCheckpoint(NP_FRAME_CHECKPOINT_FRAME, UINT64_C(0x43484b4652414d45));
            emitCheckpoint(NP_FRAME_CHECKPOINT_VOTE, UINT64_C(0x43484b564f5445));
            emitCheckpoint(NP_FRAME_CHECKPOINT_CERT, UINT64_C(0x43484b43455254));
            if ((payload.sequence % 2u) == 0u) {
                emitCheckpoint(NP_FRAME_CHECKPOINT_PRUNE_HINT, UINT64_C(0x5052554e4548494e));
                counters.checkpointFramesTx.fetch_add(1u);
                counters.checkpointPruneHints.fetch_add(1u);
            }
        }
        np_tile_metrics_add_emitted(&mine, 1u);
    }
}

uint64_t LoadCounter(const std::atomic_uint_fast64_t& value) { return value.load(std::memory_order_relaxed); }

void PrintTileLine(const char* name, const np_tile_metrics& tileMetrics) {
    const np_tile_metrics_snapshot snap = np_tile_metrics_snapshot_read(&tileMetrics);
    std::cout << "  " << name; const std::size_t len = std::strlen(name); for (std::size_t i = len; i < 14u; ++i) std::cout << ' ';
    std::cout << " rx=" << snap.received << " emit=" << snap.emitted << " drop=" << snap.dropped << " bp=" << snap.backpressure << "\n";
}

std::string MetricsJson(const Config& config, const NodeCounters& counters, std::chrono::steady_clock::time_point start) {
    const auto now = std::chrono::steady_clock::now();
    const auto uptime = std::chrono::duration_cast<std::chrono::seconds>(now - start).count();
    std::ostringstream out;
    out << "{\n";
    out << "  \"version\": \"4.0.0\",\n";
    out << "  \"node\": " << config.id << ",\n";
    out << "  \"network\": " << config.networkId << ",\n";
    out << "  \"epoch\": " << config.epoch << ",\n";
    out << "  \"session\": " << config.sessionNonce << ",\n";
    out << "  \"uptime_sec\": " << uptime << ",\n";
    out << "  \"validators\": " << config.validators << ",\n";
    out << "  \"faults\": " << config.faults << ",\n";
    out << "  \"quorum\": " << Quorum(config) << ",\n";
    out << "  \"peers\": " << config.peers.size() << ",\n";
    out << "  \"advertised_address\": \"" << EndpointText(config.advertisedAddress) << "\",\n";
    out << "  \"peer_exchange\": " << (config.peerExchange ? "true" : "false") << ",\n";
    out << "  \"snapshot_file\": \"" << config.snapshotFile << "\",\n";
    out << "  \"cert_backfill_ms\": " << config.certBackfillEveryMs << ",\n";
    out << "  \"tx_accepted\": " << LoadCounter(counters.txAccepted) << ",\n";
    out << "  \"tx_finalized\": " << LoadCounter(counters.txFinalized) << ",\n";
    out << "  \"tx_executed\": " << LoadCounter(counters.txExecuted) << ",\n";
    out << "  \"certificates\": " << LoadCounter(counters.certificates) << ",\n";
    out << "  \"recovery_frames\": " << LoadCounter(counters.recoveryFrames) << ",\n";
    out << "  \"recovery_certs\": " << LoadCounter(counters.recoveryCertificates) << ",\n";
    out << "  \"invalid_certs\": " << LoadCounter(counters.invalidCertificates) << ",\n";
    out << "  \"invalid_signatures\": " << LoadCounter(counters.invalidSignatures) << ",\n";
    out << "  \"peer_good_frames\": " << LoadCounter(counters.peerGoodFrames) << ",\n";
    out << "  \"peer_bad_frames\": " << LoadCounter(counters.peerBadFrames) << ",\n";
    out << "  \"peer_advertises\": " << LoadCounter(counters.peerAdvertises) << ",\n";
    out << "  \"peer_identity_rejects\": " << LoadCounter(counters.peerIdentityRejects) << ",\n";
    out << "  \"peer_quarantined\": " << LoadCounter(counters.peerQuarantined) << ",\n";
    out << "  \"peer_quality_excellent\": " << LoadCounter(counters.peerExcellent) << ",\n";
    out << "  \"peer_quality_good\": " << LoadCounter(counters.peerGood) << ",\n";
    out << "  \"peer_quality_fair\": " << LoadCounter(counters.peerFair) << ",\n";
    out << "  \"peer_quality_bad\": " << LoadCounter(counters.peerBadQuality) << ",\n";
    out << "  \"repair_requests\": " << LoadCounter(counters.repairRequests) << ",\n";
    out << "  \"repair_responses\": " << LoadCounter(counters.repairResponses) << ",\n";
    out << "  \"cert_repair_requests\": " << LoadCounter(counters.certRepairRequests) << ",\n";
    out << "  \"snapshot_keys_loaded\": " << LoadCounter(counters.snapshotKeysLoaded) << ",\n";
    out << "  \"checkpoints\": " << LoadCounter(counters.checkpointsBuilt) << ",\n";
    out << "  \"checkpoint_votes\": " << LoadCounter(counters.checkpointVotes) << ",\n";
    out << "  \"checkpoint_certs\": " << LoadCounter(counters.checkpointCertificates) << ",\n";
    out << "  \"checkpoint_tx_frames\": " << LoadCounter(counters.checkpointFramesTx) << ",\n";
    out << "  \"checkpoint_rx_frames\": " << LoadCounter(counters.checkpointFramesRx) << ",\n";
    out << "  \"checkpoint_invalid\": " << LoadCounter(counters.checkpointInvalid) << ",\n";
    out << "  \"checkpoint_prune_hints\": " << LoadCounter(counters.checkpointPruneHints) << ",\n";
    out << "  \"metrics_http_requests\": " << LoadCounter(counters.metricsHttpRequests) << ",\n";
    out << "  \"linux_perf\": " << (config.linuxPerf ? "true" : "false") << ",\n";
    out << "  \"udp_batch\": " << (config.udpBatch ? "true" : "false") << ",\n";
    out << "  \"udp_batch_size\": " << config.udpBatchSize << ",\n";
    out << "  \"udp_batch_recv_calls\": " << LoadCounter(counters.udpBatchRecvCalls) << ",\n";
    out << "  \"udp_batch_recv_packets\": " << LoadCounter(counters.udpBatchRecvPackets) << ",\n";
    out << "  \"udp_batch_send_calls\": " << LoadCounter(counters.udpBatchSendCalls) << ",\n";
    out << "  \"udp_batch_send_packets\": " << LoadCounter(counters.udpBatchSendPackets) << ",\n";
    out << "  \"net_rx_tiles\": " << config.netRxTiles << ",\n";
    out << "  \"net_tx_tiles\": " << config.netTxTiles << ",\n";
    out << "  \"reuseport_fanout\": " << config.reuseportFanout << ",\n";
    out << "  \"reuseport_ok\": " << LoadCounter(counters.reuseportOk) << ",\n";
    out << "  \"net_rx_tiles_started\": " << LoadCounter(counters.netRxTilesStarted) << ",\n";
    out << "  \"net_tx_tiles_started\": " << LoadCounter(counters.netTxTilesStarted) << ",\n";
    out << "  \"net_rx_sockets\": " << LoadCounter(counters.netRxSockets) << ",\n";
    out << "  \"net_tx_sockets\": " << LoadCounter(counters.netTxSockets) << ",\n";
    out << "  \"ingress_rings\": " << LoadCounter(counters.ingressRings) << ",\n";
    out << "  \"egress_rings\": " << LoadCounter(counters.egressRings) << ",\n";
    out << "  \"ingress_fanout_picks\": " << LoadCounter(counters.ingressFanoutPicks) << ",\n";
    out << "  \"egress_fanout_picks\": " << LoadCounter(counters.egressFanoutPicks) << ",\n";
    out << "  \"net_fanout_digest\": " << LoadCounter(counters.netFanoutDigest) << ",\n";
    out << "  \"tx_drain_rounds\": " << LoadCounter(counters.txDrainRounds) << ",\n";
    out << "  \"tx_source_batch\": " << (config.txSourceBatch ? "true" : "false") << ",\n";
    out << "  \"tx_source_batch_size\": " << config.txSourceBatchSize << ",\n";
    out << "  \"tx_source_batch_frames\": " << LoadCounter(counters.txSourceBatchFrames) << ",\n";
    out << "  \"tx_source_batch_flushes\": " << LoadCounter(counters.txSourceBatchFlushes) << ",\n";
    out << "  \"tx_source_batch_digest\": " << LoadCounter(counters.txSourceBatchDigest) << ",\n";
    out << "  \"peer_egress_queues\": " << (config.peerEgressQueues ? "true" : "false") << ",\n";
    out << "  \"egress_group_size\": " << config.egressGroupSize << ",\n";
    out << "  \"egress_peer_queues\": " << LoadCounter(counters.egressPeerQueues) << ",\n";
    out << "  \"egress_grouped_packets\": " << LoadCounter(counters.egressGroupedPackets) << ",\n";
    out << "  \"egress_group_flushes\": " << LoadCounter(counters.egressGroupFlushes) << ",\n";
    out << "  \"egress_peer_drops\": " << LoadCounter(counters.egressPeerDrops) << ",\n";
    out << "  \"egress_peer_throttles\": " << LoadCounter(counters.egressPeerThrottles) << ",\n";
    out << "  \"egress_fair_rounds\": " << LoadCounter(counters.egressFairRounds) << ",\n";
    out << "  \"egress_plan_digest\": " << LoadCounter(counters.egressPlanDigest) << ",\n";
    out << "  \"transport_qos\": " << (config.transportQos ? "true" : "false") << ",\n";
    out << "  \"qos_allowed\": " << LoadCounter(counters.qosAllowed) << ",\n";
    out << "  \"qos_dropped\": " << LoadCounter(counters.qosDropped) << ",\n";
    out << "  \"qos_congested\": " << LoadCounter(counters.qosCongested) << ",\n";
    out << "  \"qos_digest\": " << LoadCounter(counters.qosDigest) << ",\n";
    out << "  \"ingress_protection\": " << (config.ingressProtection ? "true" : "false") << ",\n";
    out << "  \"ingress_allowed\": " << LoadCounter(counters.ingressAllowed) << ",\n";
    out << "  \"ingress_dropped\": " << LoadCounter(counters.ingressDropped) << ",\n";
    out << "  \"ingress_malformed\": " << LoadCounter(counters.ingressMalformed) << ",\n";
    out << "  \"ingress_unknown_rejects\": " << LoadCounter(counters.ingressUnknownRejects) << ",\n";
    out << "  \"ingress_quarantined\": " << LoadCounter(counters.ingressQuarantined) << ",\n";
    out << "  \"ingress_low_score_drops\": " << LoadCounter(counters.ingressLowScoreDrops) << ",\n";
    out << "  \"ingress_queue_drops\": " << LoadCounter(counters.ingressQueueDrops) << ",\n";
    out << "  \"ingress_token_drops\": " << LoadCounter(counters.ingressTokenDrops) << ",\n";
    out << "  \"ingress_digest\": " << LoadCounter(counters.ingressDigest) << ",\n";
    out << "  \"edge_guard\": " << (config.edgeGuard ? "true" : "false") << ",\n";
    out << "  \"edge_events\": " << LoadCounter(counters.edgeEvents) << ",\n";
    out << "  \"edge_penalties\": " << LoadCounter(counters.edgePenalties) << ",\n";
    out << "  \"edge_quarantined\": " << LoadCounter(counters.edgeQuarantined) << ",\n";
    out << "  \"edge_score\": " << static_cast<int64_t>(LoadCounter(counters.edgeScore)) << ",\n";
    out << "  \"edge_persist_writes\": " << LoadCounter(counters.edgePersistWrites) << ",\n";
    out << "  \"edge_digest\": " << LoadCounter(counters.edgeDigest) << ",\n";
    out << "  \"edge_peer_states\": " << LoadCounter(counters.edgePeerStates) << ",\n";
    out << "  \"edge_reloads\": " << LoadCounter(counters.edgeReloads) << ",\n";
    out << "  \"edge_route_decisions\": " << LoadCounter(counters.edgeRouteDecisions) << ",\n";
    out << "  \"edge_worst_score\": " << static_cast<int64_t>(LoadCounter(counters.edgeWorstScore)) << ",\n";
    out << "  \"rx_packet_budget\": " << config.rxPacketBudget << ",\n";
    out << "  \"tx_packet_budget\": " << config.txPacketBudget << ",\n";
    out << "  \"runtime_plan_tiles\": " << LoadCounter(counters.runtimePlanTiles) << ",\n";
    out << "  \"runtime_plan_digest\": " << LoadCounter(counters.runtimePlanDigest) << ",\n";
    out << "  \"runtime_ring_bytes\": " << LoadCounter(counters.runtimeRingBytes) << ",\n";
    out << "  \"runtime_slab_bytes\": " << LoadCounter(counters.runtimeSlabBytes) << ",\n";
    out << "  \"numa_aware\": " << (config.numaAware ? "true" : "false") << ",\n";
    out << "  \"kernel_bypass_boundary\": " << (config.kernelBypassBoundary ? "true" : "false") << ",\n";
    out << "  \"iouring_selected\": " << LoadCounter(counters.ioUringSelected) << ",\n";
    out << "  \"iouring_experiment\": " << (config.iouringExperiment ? "true" : "false") << ",\n";
    out << "  \"iouring_queue_depth\": " << config.iouringQueueDepth << ",\n";
    out << "  \"iouring_plan_digest\": " << LoadCounter(counters.iouringPlanDigest) << ",\n";
    out << "  \"iouring_boundary_only\": " << LoadCounter(counters.iouringBoundaryOnly) << ",\n";
    out << "  \"afxdp_selected\": " << LoadCounter(counters.afxdpSelected) << ",\n";
    out << "  \"numa_nodes\": " << np_linux_detect_numa_nodes() << ",\n";
    out << "  \"hugepage_kb\": " << np_linux_detect_hugepage_kb() << ",\n";
    out << "  \"huge_workspace_ok\": " << LoadCounter(counters.hugeWorkspaceOk) << ",\n";
    out << "  \"io_uring_available\": " << np_linux_io_uring_available() << ",\n";
    out << "  \"xdp_available\": " << np_linux_xdp_available() << ",\n";
    out << "  \"status\": \"RUNNING\"\n";
    out << "}\n";
    return out.str();
}

void SendHttpResponse(SocketHandle client, const std::string& status, const std::string& contentType, const std::string& body) {
    std::ostringstream header;
    header << "HTTP/1.1 " << status << "\r\n"
           << "Content-Type: " << contentType << "\r\n"
           << "Content-Length: " << body.size() << "\r\n"
           << "Connection: close\r\n\r\n";
    const std::string h = header.str();
    send(client, h.data(), static_cast<int>(h.size()), 0);
    if (!body.empty()) send(client, body.data(), static_cast<int>(body.size()), 0);
}

void MetricsHttpTile(const Config& config, const NodeCounters& counters, std::chrono::steady_clock::time_point start, uint32_t core) {
    PinTileIfEnabled(config, "metrics-http", core);
    SocketHandle server = socket(AF_INET, SOCK_STREAM, 0);
    if (server == InvalidSocket) { const_cast<NodeCounters&>(counters).metricsHttpErrors.fetch_add(1u); return; }
    int yes = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
    if (bind(server, reinterpret_cast<const sockaddr*>(&config.metricsBind.addr), sizeof(config.metricsBind.addr)) != 0) {
        const_cast<NodeCounters&>(counters).metricsHttpErrors.fetch_add(1u); CloseSocket(server); return;
    }
    listen(server, 16);
    SetNonBlocking(server);
    while (running.load(std::memory_order_relaxed)) {
        sockaddr_in from{};
#ifdef _WIN32
        int fromLen = sizeof(from);
#else
        socklen_t fromLen = sizeof(from);
#endif
        SocketHandle client = accept(server, reinterpret_cast<sockaddr*>(&from), &fromLen);
        if (client == InvalidSocket) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); continue; }
        char request[512]{};
        recv(client, request, sizeof(request) - 1u, 0);
        const std::string req(request);
        const_cast<NodeCounters&>(counters).metricsHttpRequests.fetch_add(1u);
        if (req.rfind("GET /healthz", 0) == 0) SendHttpResponse(client, "200 OK", "text/plain", "ok\n");
        else if (req.rfind("GET /metrics", 0) == 0 || req.rfind("GET /", 0) == 0) SendHttpResponse(client, "200 OK", "application/json", MetricsJson(config, counters, start));
        else SendHttpResponse(client, "404 Not Found", "text/plain", "not found\n");
        CloseSocket(client);
    }
    CloseSocket(server);
}

void MetricsTile(const Config& config, const Rings& rings, const NodeCounters& counters, const TileMetrics& metrics, std::chrono::steady_clock::time_point start, uint32_t core) {
    PinTileIfEnabled(config, "metrics", core);
    uint64_t lastFinalized = 0;
    uint64_t lastGood = 0, lastIngressDrops = 0, lastEgressDrops = 0, lastQosDrops = 0, lastMalformed = 0, lastUnknown = 0, lastRecovery = 0;
    bool edgeWasQuarantined = false;
    np_edge_policy edgePolicy{};
    np_edge_policy_default(&edgePolicy);
    edgePolicy.enabled = config.edgeGuard ? 1u : 0u;
    edgePolicy.quarantine_score = config.edgeQuarantineScore;
    edgePolicy.penalty_quarantine_score = config.edgePenaltyQuarantineScore;
    edgePolicy.decay_per_tick = config.edgeDecayPerTick;
    edgePolicy.quarantine_ns = config.edgeQuarantineMs * 1000000ull;
    np_edge_table edgeTable{};
    np_edge_table_init(&edgeTable, &edgePolicy);
    const uint32_t localEdgeKey = static_cast<uint32_t>(config.id) + 1u;
    np_edge_table_get(&edgeTable, localEdgeKey, &edgePolicy);
    for (const Endpoint& peerEndpoint : config.peers) np_edge_table_get(&edgeTable, EndpointKey(peerEndpoint), &edgePolicy);
    std::string edgeWalPath = config.edgeWalFile.empty() ? (config.walDir + "/validator-" + std::to_string(config.id) + "-edge.wal") : config.edgeWalFile;
    if (config.edgeGuard && config.edgeReloadQuarantine) {
        std::ifstream priorEdge(edgeWalPath);
        std::string edgeLine;
        const uint64_t nowNs = NowNs();
        while (std::getline(priorEdge, edgeLine)) {
            if (edgeLine.empty()) continue;
            auto parts = SplitCsv(edgeLine);
            if (parts.size() < 6u) continue;
            try {
                const uint32_t peerKey = static_cast<uint32_t>(std::stoul(parts[1]));
                const int32_t score = std::stoi(parts[2]);
                const uint64_t until = std::stoull(parts[4]);
                const uint64_t penalties = parts.size() > 6u ? std::stoull(parts[6]) : std::stoull(parts[3]);
                const uint64_t quarantines = parts.size() > 7u ? std::stoull(parts[7]) : 1u;
                np_edge_table_load_quarantine(&edgeTable, &edgePolicy, peerKey, score, until, penalties, quarantines, nowNs);
            } catch (...) {}
        }
        const_cast<NodeCounters&>(counters).edgeReloads.store(edgeTable.reloads);
    }
    std::string edgeReportPath = config.edgeReportFile.empty() ? (config.walDir + "/validator-" + std::to_string(config.id) + "-edge-report.json") : config.edgeReportFile;
    auto last = std::chrono::steady_clock::now();
    while (running.load(std::memory_order_relaxed)) {
        const auto now = std::chrono::steady_clock::now();
        const auto uptime = std::chrono::duration_cast<std::chrono::seconds>(now - start).count();
        const uint64_t finalized = LoadCounter(counters.txFinalized);
        const double window = std::chrono::duration<double>(now - last).count();
        const uint64_t finalizedPerSec = window > 0.0 ? static_cast<uint64_t>(static_cast<double>(finalized - lastFinalized) / window) : 0u;
        if (config.edgeGuard) {
            const uint64_t good = LoadCounter(counters.peerGoodFrames) + LoadCounter(counters.ingressAllowed);
            const uint64_t ingressDrops = LoadCounter(counters.ingressDropped);
            const uint64_t egressDrops = LoadCounter(counters.egressPeerDrops) + LoadCounter(counters.egressPeerThrottles);
            const uint64_t qosDrops = LoadCounter(counters.qosDropped);
            const uint64_t malformed = LoadCounter(counters.ingressMalformed) + LoadCounter(counters.decodeDrops);
            const uint64_t unknown = LoadCounter(counters.ingressUnknownRejects) + LoadCounter(counters.knownPeerRejects);
            const uint64_t recovery = LoadCounter(counters.recoveryFrames) + LoadCounter(counters.certRepairRequests);
            np_edge_sample sample{};
            sample.good_frames = good >= lastGood ? good - lastGood : 0u;
            sample.ingress_drops = ingressDrops >= lastIngressDrops ? ingressDrops - lastIngressDrops : 0u;
            sample.egress_drops = egressDrops >= lastEgressDrops ? egressDrops - lastEgressDrops : 0u;
            sample.qos_drops = qosDrops >= lastQosDrops ? qosDrops - lastQosDrops : 0u;
            sample.malformed_frames = malformed >= lastMalformed ? malformed - lastMalformed : 0u;
            sample.unknown_peer_frames = unknown >= lastUnknown ? unknown - lastUnknown : 0u;
            sample.recovery_frames = recovery >= lastRecovery ? recovery - lastRecovery : 0u;
            const uint64_t nowNs = NowNs();
            np_edge_decision edgeDecision = np_edge_table_observe(&edgeTable, &edgePolicy, localEdgeKey, &sample, nowNs);
            np_edge_tick(edgeTable.peers, edgeTable.peer_count, &edgePolicy, nowNs);
            uint64_t routeDecisions = 0u;
            if (config.edgeAwareRouting) {
                for (uint32_t i = 0u; i < edgeTable.peer_count; ++i) {
                    if (np_edge_route_weight(&edgeTable.peers[i], nowNs, 8u) > 0u) ++routeDecisions;
                }
            }
            auto& edgeCounters = const_cast<NodeCounters&>(counters);
            uint64_t tableEvents = 0u, tablePenalties = 0u, tableQuarantines = 0u;
            for (uint32_t i = 0u; i < edgeTable.peer_count; ++i) {
                tableEvents += edgeTable.peers[i].events;
                tablePenalties += edgeTable.peers[i].penalties;
                tableQuarantines += edgeTable.peers[i].quarantines;
            }
            edgeCounters.edgeEvents.store(tableEvents);
            edgeCounters.edgePenalties.store(tablePenalties);
            edgeCounters.edgeQuarantined.store(np_edge_table_quarantined_count(&edgeTable, nowNs));
            edgeCounters.edgeScore.store(static_cast<uint64_t>(static_cast<int64_t>(np_edge_table_worst_score(&edgeTable))));
            edgeCounters.edgeDigest.store(np_edge_table_digest(&edgeTable));
            edgeCounters.edgePeerStates.store(edgeTable.peer_count);
            edgeCounters.edgeReloads.store(edgeTable.reloads);
            edgeCounters.edgeRouteDecisions.store(routeDecisions);
            edgeCounters.edgeWorstScore.store(static_cast<uint64_t>(static_cast<int64_t>(np_edge_table_worst_score(&edgeTable))));
            const bool edgeNowQuarantined = edgeDecision.action == NP_EDGE_ACTION_QUARANTINE;
            if (edgeNowQuarantined && !edgeWasQuarantined) {
                auto parent = std::filesystem::path(edgeWalPath).parent_path();
                if (!parent.empty()) std::filesystem::create_directories(parent);
                std::ofstream edgeWal(edgeWalPath, std::ios::app);
                if (edgeWal) {
                    edgeWal << nowNs << ',' << localEdgeKey << ',' << edgeDecision.score << ',' << edgeDecision.penalty << ',' << edgeDecision.quarantined_until_ns << ',' << edgeDecision.digest << ',' << tablePenalties << ',' << tableQuarantines << "\n";
                    edgeCounters.edgePersistWrites.fetch_add(1u);
                }
            }
            if (config.edgePeerState) {
                auto parent = std::filesystem::path(edgeReportPath).parent_path();
                if (!parent.empty()) std::filesystem::create_directories(parent);
                std::ofstream report(edgeReportPath);
                if (report) {
                    report << "{\n  \"version\": \"4.0.0\",\n  \"node\": " << config.id << ",\n  \"peer_states\": " << edgeTable.peer_count << ",\n  \"quarantined\": " << np_edge_table_quarantined_count(&edgeTable, nowNs) << ",\n  \"worst_score\": " << np_edge_table_worst_score(&edgeTable) << ",\n  \"reloads\": " << edgeTable.reloads << ",\n  \"route_decisions\": " << routeDecisions << ",\n  \"digest\": " << np_edge_table_digest(&edgeTable) << "\n}\n";
                }
            }
            edgeWasQuarantined = edgeNowQuarantined;
            lastGood = good; lastIngressDrops = ingressDrops; lastEgressDrops = egressDrops; lastQosDrops = qosDrops; lastMalformed = malformed; lastUnknown = unknown; lastRecovery = recovery;
        }
        lastFinalized = finalized; last = now;
        std::cout << "\033[2J\033[H";
        std::cout << "NovaPulse Node v4.6.0 / PulseDancer WAN identity devnet\n\n";
        std::cout << "node              validator-" << config.id << "\n";
        std::cout << "bind              " << EndpointText(config.bind) << "\n";
        std::cout << "peers             " << config.peers.size() << " receipts=" << config.receiptTargets.size() << " known_only=" << (config.requireKnownPeers ? "on" : "off") << " peer_exchange=" << (config.peerExchange ? "on" : "off") << "\n";
        std::cout << "advertise         " << EndpointText(config.advertisedAddress) << " discovered_file=" << (config.discoveredPeerFile.empty() ? std::string("off") : config.discoveredPeerFile) << "\n";
        std::cout << "metrics_http      " << (config.metricsHttp ? EndpointText(config.metricsBind) : std::string("off")) << " requests=" << LoadCounter(counters.metricsHttpRequests) << " errors=" << LoadCounter(counters.metricsHttpErrors) << "\n";
        std::cout << "network           " << config.networkId << " epoch=" << config.epoch << " session=" << config.sessionNonce << "\n";
        std::cout << "validators        " << config.validators << " faults=" << config.faults << " quorum=" << Quorum(config) << "\n";
        std::cout << "lanes             " << config.lanes << " pulse_ms=" << config.pulseMs << " current_pulse=" << LoadCounter(counters.currentPulse) << "\n";
        std::cout << "layout            " << config.layout << " pinning=" << (config.pinTiles ? "enabled" : "disabled") << " cpus=" << np_detect_cpu_count() << "\n";
        std::cout << "tiles             net=1 parse=1 verify=" << config.verifyTiles << " data=1 pulse=1 lock=" << config.lockTiles << " cert=1 finality=1 recover=1 execute=" << config.executeTiles << "\n";
        std::cout << "wal_dir           " << config.walDir << " checkpoint_every=" << config.checkpointEveryBatches << " replay=" << (config.replayWal ? "on" : "off") << " wal_sync=" << (config.walSync ? "on" : "off") << "\n";
        std::cout << "strict_auth       " << (config.strictAuth ? "on" : "off") << " signatures=" << (config.requireSignatures ? "on" : "off")
                  << " crypto=" << np_crypto_backend() << " proof_backend=" << np_proof_backend_name(config.proofBackend) << " proof_prod=" << (np_proof_backend_production_grade(config.proofBackend) ? "yes" : "no") << " linux_perf=" << (config.linuxPerf ? "on" : "off") << " udp_batch=" << (config.udpBatch ? "on" : "off")
                  << " mlock=" << (config.mlockWorkspace ? "on" : "off") << " busy_poll_us=" << config.busyPollUs << "\n";
        std::cout << "uptime_sec        " << uptime << "\n\n";
        std::cout << "network\n";
        std::cout << "  rx_packets       " << LoadCounter(counters.rxPackets) << " tx_packets=" << LoadCounter(counters.txPackets) << "\n";
        std::cout << "  rx_pulses        " << LoadCounter(counters.rxPulses) << " tx_pulses=" << LoadCounter(counters.txPulses) << "\n";
        std::cout << "  rx_locks         " << LoadCounter(counters.rxLocks) << " tx_locks=" << LoadCounter(counters.txLocks) << "\n";
        std::cout << "  rx_certs         " << LoadCounter(counters.rxCerts) << " tx_certs=" << LoadCounter(counters.txCerts) << "\n";
        std::cout << "  peer_hellos      " << LoadCounter(counters.peerHellos) << " tx_peer_hellos=" << LoadCounter(counters.txPeerHellos) << "\n";
        std::cout << "  peer_score       good=" << LoadCounter(counters.peerGoodFrames) << " bad=" << LoadCounter(counters.peerBadFrames) << " throttled=" << LoadCounter(counters.peerThrottled) << " known_rejects=" << LoadCounter(counters.knownPeerRejects) << " replay_rejects=" << LoadCounter(counters.frameReplayRejects) << "\n";
        std::cout << "  peer_wan         advert=" << LoadCounter(counters.peerAdvertises) << " status=" << LoadCounter(counters.peerStatusFrames) << " identity_rejects=" << LoadCounter(counters.peerIdentityRejects) << " quarantined=" << LoadCounter(counters.peerQuarantined) << " export_writes=" << LoadCounter(counters.peerExchangeWrites) << "\n";
        std::cout << "  peer_quality     excellent=" << LoadCounter(counters.peerExcellent) << " good=" << LoadCounter(counters.peerGood) << " fair=" << LoadCounter(counters.peerFair) << " bad=" << LoadCounter(counters.peerBadQuality) << "\n";
        std::cout << "  repair_gossip    data_req=" << LoadCounter(counters.repairRequests) << " data_shard=" << LoadCounter(counters.repairResponses) << " cert_req=" << LoadCounter(counters.certRepairRequests) << "\n";
        std::cout << "  decode_drops     " << LoadCounter(counters.decodeDrops) << " verify_drops=" << LoadCounter(counters.verifyDrops) << " send_drops=" << LoadCounter(counters.sendDrops) << "\n\n";
        std::cout << "consensus\n";
        std::cout << "  tx_accepted      " << LoadCounter(counters.txAccepted) << "\n";
        std::cout << "  tx_finalized     " << finalized << " finalized_tps=" << finalizedPerSec << "\n";
        std::cout << "  tx_executed      " << LoadCounter(counters.txExecuted) << " execution_lag=" << (finalized - LoadCounter(counters.txExecuted)) << "\n";
        std::cout << "  certificates     " << LoadCounter(counters.certificates) << " receipts=" << LoadCounter(counters.finalReceipts) << "\n";
        std::cout << "  data_ok          " << LoadCounter(counters.dataOk) << " data_missing=" << LoadCounter(counters.dataMissing) << "\n";
        std::cout << "  yellow_fallback  " << LoadCounter(counters.yellowFallback) << " red_rejected=" << LoadCounter(counters.redRejected) << "\n";
        std::cout << "  recovery_frames  " << LoadCounter(counters.recoveryFrames) << " recovery_votes=" << LoadCounter(counters.recoveryVotes) << " recovery_certs=" << LoadCounter(counters.recoveryCertificates) << "\n";
        std::cout << "  hot_conflicts    " << LoadCounter(counters.hotCellConflicts) << " invalid_signers=" << LoadCounter(counters.invalidSigners) << " invalid_certs=" << LoadCounter(counters.invalidCertificates) << "\n";
        std::cout << "  signatures       missing=" << LoadCounter(counters.missingSignatures) << " invalid=" << LoadCounter(counters.invalidSignatures) << "\n";
        std::cout << "  replay_rejects   " << LoadCounter(counters.replayRejects) << " duplicate_certs=" << LoadCounter(counters.duplicateCertificates) << " cert_index=" << LoadCounter(counters.certIndexEntries) << "\n";
        std::cout << "  replay_loaded    " << LoadCounter(counters.replayLoaded) << " replay_tx=" << LoadCounter(counters.replayTxFinalized) << " proof_built=" << LoadCounter(counters.quorumProofsBuilt) << " bad_proof=" << LoadCounter(counters.quorumProofsInvalid) << " gossip_dup=" << LoadCounter(counters.certGossipDuplicates) << "\n";
        std::cout << "  incompatible     " << LoadCounter(counters.incompatibleLocks) << " duplicate_locks=" << LoadCounter(counters.duplicateLocks) << " equiv_proofs=" << LoadCounter(counters.equivocationProofs) << "\n";
        std::cout << "  checkpoints      " << LoadCounter(counters.checkpointsBuilt) << " votes=" << LoadCounter(counters.checkpointVotes) << " certs=" << LoadCounter(counters.checkpointCertificates) << " tx_frames=" << LoadCounter(counters.checkpointFramesTx) << " rx_frames=" << LoadCounter(counters.checkpointFramesRx) << " invalid=" << LoadCounter(counters.checkpointInvalid) << " prune=" << LoadCounter(counters.checkpointPruneHints) << "\n\n";
        std::cout << "adversarial\n";
        std::cout << "  drop_every       " << config.faultsMode.dropEvery << " fault_drops=" << LoadCounter(counters.faultDrops) << " delay_us=" << config.faultsMode.delayNetUs << "\n";
        std::cout << "  corrupt_lock     " << config.faultsMode.corruptLockEvery << " corrupt_locks=" << LoadCounter(counters.corruptLocks) << " corrupt_proof=" << config.faultsMode.corruptProofEvery << " corrupt_proofs=" << LoadCounter(counters.corruptProofs) << " equiv_pulse=" << (config.faultsMode.equivocatePulse ? "on" : "off") << " count=" << LoadCounter(counters.equivocatedPulses) << "\n\n";
        std::cout << "rings\n";
        uint64_t netParseSize = 0, netParseDrops = 0;
        for (uint32_t i = 0; i < config.netRxTiles; ++i) { netParseSize += np_ring_size(&rings.netToParse[i]); netParseDrops += np_ring_drops(&rings.netToParse[i]); }
        std::cout << "  net_parse        " << netParseSize << " drops=" << netParseDrops << "\n";
        std::cout << "  data_pulse       " << np_ring_size(&rings.dataToPulse) << " drops=" << np_ring_drops(&rings.dataToPulse) << "\n";
        for (uint32_t i = 0; i < config.lockTiles; ++i) std::cout << "  pulse_lock" << i << "     " << np_ring_size(&rings.pulseToLock[i]) << " drops=" << np_ring_drops(&rings.pulseToLock[i]) << "\n";
        std::cout << "  cert_finality    " << np_ring_size(&rings.certToFinality) << " drops=" << np_ring_drops(&rings.certToFinality) << "\n";
        uint64_t checkpointNetSize = 0, checkpointNetDrops = 0;
        for (uint32_t i = 0; i < config.netTxTiles; ++i) { checkpointNetSize += np_ring_size(&rings.checkpointToNet[i]); checkpointNetDrops += np_ring_drops(&rings.checkpointToNet[i]); }
        std::cout << "  checkpoint_net   " << checkpointNetSize << " drops=" << checkpointNetDrops << "\n\n";
        std::cout << "tiles\n"; PrintTileLine("net", metrics.net); PrintTileLine("parse", metrics.parse);
        for (uint32_t i = 0; i < config.verifyTiles; ++i) { const std::string name = "verify" + std::to_string(i); PrintTileLine(name.c_str(), metrics.verify[i]); }
        PrintTileLine("data", metrics.data); PrintTileLine("pulse", metrics.pulse);
        for (uint32_t i = 0; i < config.lockTiles; ++i) { const std::string name = "lock" + std::to_string(i); PrintTileLine(name.c_str(), metrics.lock[i]); }
        PrintTileLine("cert", metrics.cert); PrintTileLine("finality", metrics.finality); PrintTileLine("recover", metrics.recover);
        for (uint32_t i = 0; i < config.executeTiles; ++i) { const std::string name = "execute" + std::to_string(i); PrintTileLine(name.c_str(), metrics.execute[i]); }
        std::cout << "\npipeline          rx/tx -> parse -> verify[N] -> data -> pulse -> lock[N] -> cert -> finality -> execute[N]\n";
        std::cout << "runtime_plan      tiles=" << LoadCounter(counters.runtimePlanTiles) << " digest=" << LoadCounter(counters.runtimePlanDigest) << " ring_bytes=" << LoadCounter(counters.runtimeRingBytes) << " slab_bytes=" << LoadCounter(counters.runtimeSlabBytes) << "\n";
        std::cout << "linux_perf         tune_ok=" << LoadCounter(counters.linuxTuneOk) << " hugepage_kb=" << np_linux_detect_hugepage_kb() << " numa_nodes=" << np_linux_detect_numa_nodes() << " numa_aware=" << (config.numaAware ? "yes" : "no") << " node=" << config.preferredNumaNode << " io_uring=" << np_linux_io_uring_available() << " xdp=" << np_linux_xdp_available() << " huge_ok=" << LoadCounter(counters.hugeWorkspaceOk) << "\n";
        std::cout << "net_layout         rx_tiles=" << config.netRxTiles << " tx_tiles=" << config.netTxTiles << " rx_started=" << LoadCounter(counters.netRxTilesStarted) << " tx_started=" << LoadCounter(counters.netTxTilesStarted) << " reuseport=" << config.reuseportFanout << " reuse_ok=" << LoadCounter(counters.reuseportOk) << " rx_budget=" << config.rxPacketBudget << " tx_budget=" << config.txPacketBudget << "\n";
        std::cout << "net_fanout        ingress_rings=" << LoadCounter(counters.ingressRings) << " egress_rings=" << LoadCounter(counters.egressRings) << " ingress_picks=" << LoadCounter(counters.ingressFanoutPicks) << " egress_picks=" << LoadCounter(counters.egressFanoutPicks) << " digest=" << LoadCounter(counters.netFanoutDigest) << "\n";
        std::cout << "udp_batch          enabled=" << (config.udpBatch ? "yes" : "no") << " size=" << config.udpBatchSize << " recv_calls=" << LoadCounter(counters.udpBatchRecvCalls) << " recv_packets=" << LoadCounter(counters.udpBatchRecvPackets) << " send_calls=" << LoadCounter(counters.udpBatchSendCalls) << " send_packets=" << LoadCounter(counters.udpBatchSendPackets) << "\n";
        std::cout << "tx_source_batch    enabled=" << (config.txSourceBatch ? "yes" : "no") << " size=" << config.txSourceBatchSize << " frames=" << LoadCounter(counters.txSourceBatchFrames) << " flushes=" << LoadCounter(counters.txSourceBatchFlushes) << " digest=" << LoadCounter(counters.txSourceBatchDigest) << "\n";
        std::cout << "egress_peerq       enabled=" << (config.peerEgressQueues ? "yes" : "no") << " group=" << config.egressGroupSize << " queues=" << LoadCounter(counters.egressPeerQueues) << " grouped=" << LoadCounter(counters.egressGroupedPackets) << " flushes=" << LoadCounter(counters.egressGroupFlushes) << " drops=" << LoadCounter(counters.egressPeerDrops) << " throttles=" << LoadCounter(counters.egressPeerThrottles) << " digest=" << LoadCounter(counters.egressPlanDigest) << "\n";
        std::cout << "transport_qos      enabled=" << (config.transportQos ? "yes" : "no") << " allowed=" << LoadCounter(counters.qosAllowed) << " dropped=" << LoadCounter(counters.qosDropped) << " congested=" << LoadCounter(counters.qosCongested) << " digest=" << LoadCounter(counters.qosDigest) << "\n";
        std::cout << "ingress_protect    enabled=" << (config.ingressProtection ? "yes" : "no") << " allowed=" << LoadCounter(counters.ingressAllowed) << " dropped=" << LoadCounter(counters.ingressDropped) << " malformed=" << LoadCounter(counters.ingressMalformed) << " unknown=" << LoadCounter(counters.ingressUnknownRejects) << " quarantined=" << LoadCounter(counters.ingressQuarantined) << " digest=" << LoadCounter(counters.ingressDigest) << "\n";
        std::cout << "edge_guard         enabled=" << (config.edgeGuard ? "yes" : "no") << " peer_state=" << (config.edgePeerState ? "yes" : "no") << " events=" << LoadCounter(counters.edgeEvents) << " penalties=" << LoadCounter(counters.edgePenalties) << " quarantines=" << LoadCounter(counters.edgeQuarantined) << " peers=" << LoadCounter(counters.edgePeerStates) << " reloads=" << LoadCounter(counters.edgeReloads) << " routes=" << LoadCounter(counters.edgeRouteDecisions) << " worst=" << static_cast<int64_t>(LoadCounter(counters.edgeWorstScore)) << " wal=" << LoadCounter(counters.edgePersistWrites) << " digest=" << LoadCounter(counters.edgeDigest) << "\n";
        std::cout << "iouring_exp        selected=" << (config.iouringExperiment ? "yes" : "no") << " qd=" << config.iouringQueueDepth << " boundary_only=" << LoadCounter(counters.iouringBoundaryOnly) << " digest=" << LoadCounter(counters.iouringPlanDigest) << "\n";
        std::cout << "kernel_bypass      boundary=" << (config.kernelBypassBoundary ? "on" : "off") << " io_uring_selected=" << LoadCounter(counters.ioUringSelected) << " afxdp_selected=" << LoadCounter(counters.afxdpSelected) << " active=udp\n";
        std::cout << "c_hot_path         ring/frame/hash/router/affinity/metrics/linux_batch/runtime/net_split/net_fanout/txbatch/egress/qos/iouring/crypto/multisig/aggregate/proof/proof_backend/peer/discovery/checkpoint/wan/stability\n";
        std::cout << "status            RUNNING\n" << std::flush;
        for (int i = 0; i < 30 && running.load(std::memory_order_relaxed); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void InitRings(const Config& config, Rings& rings, RingStorage& storage, NodeCounters& counters) {
    auto init = [](np_ring& ring, auto& vec, const char* name) {
        if (!np_ring_init(&ring, vec.data(), vec.size(), sizeof(typename std::decay_t<decltype(vec)>::value_type))) throw std::runtime_error(std::string("ring init failed: ") + name);
    };
    for (uint32_t i = 0; i < config.netRxTiles; ++i) init(rings.netToParse[i], storage.netToParse[i], "netToParse");
    init(rings.dataToPulse, storage.dataToPulse, "dataToPulse");
    init(rings.certToFinality, storage.certToFinality, "certToFinality");
    for (uint32_t i = 0; i < config.netTxTiles; ++i) {
        init(rings.certToNet[i], storage.certToNet[i], "certToNet");
        init(rings.finalityToNet[i], storage.finalityToNet[i], "finalityToNet");
        init(rings.recoverToNet[i], storage.recoverToNet[i], "recoverToNet");
        init(rings.checkpointToNet[i], storage.checkpointToNet[i], "checkpointToNet");
        init(rings.pulseToNet[i], storage.pulseToNet[i], "pulseToNet");
    }
    for (uint32_t i = 0; i < config.verifyTiles; ++i) { init(rings.parseToVerify[i], storage.parseToVerify[i], "parseToVerify"); init(rings.verifyToData[i], storage.verifyToData[i], "verifyToData"); init(rings.verifyToCert[i], storage.verifyToCert[i], "verifyToCert"); init(rings.verifyToFinality[i], storage.verifyToFinality[i], "verifyToFinality"); init(rings.verifyToRecover[i], storage.verifyToRecover[i], "verifyToRecover"); }
    for (uint32_t i = 0; i < config.lockTiles; ++i) {
        init(rings.pulseToLock[i], storage.pulseToLock[i], "pulseToLock"); init(rings.lockToCert[i], storage.lockToCert[i], "lockToCert"); init(rings.lockToRecover[i], storage.lockToRecover[i], "lockToRecover");
        for (uint32_t tx = 0; tx < config.netTxTiles; ++tx) init(rings.lockToNet[i][tx], storage.lockToNet[i][tx], "lockToNet");
    }
    for (uint32_t i = 0; i < config.executeTiles; ++i) init(rings.finalityToExecute[i], storage.finalityToExecute[i], "finalityToExecute");
    np_netfanout_plan fanout{};
    if (np_netfanout_plan_build(config.netRxTiles, config.netTxTiles, config.lockTiles, config.rxPacketBudget, config.txPacketBudget, &fanout)) {
        counters.ingressRings.store(fanout.ingress_rings);
        counters.egressRings.store(fanout.egress_rings);
        counters.netFanoutDigest.store(fanout.digest);
    }
    np_txbatch_policy txPolicy{};
    np_txbatch_policy_default(&txPolicy);
    txPolicy.enabled = config.txSourceBatch ? 1u : 0u;
    txPolicy.max_frames = config.txSourceBatchSize;
    txPolicy.max_bytes = config.txSourceBatchBytes;
    txPolicy.max_delay_ns = config.txSourceBatchDelayNs;
    counters.txSourceBatchDigest.store(np_txbatch_plan_digest(config.netTxTiles, static_cast<uint32_t>(fanout.egress_rings), &txPolicy));
    np_iouring_udp_plan ioPlan{};
    if (np_iouring_udp_plan_build(config.iouringExperiment || config.ioUringUdp, config.iouringQueueDepth, config.iouringSqpoll ? 1u : 0u, &ioPlan)) {
        counters.iouringPlanDigest.store(ioPlan.digest);
        if (ioPlan.selected && !ioPlan.active) counters.iouringBoundaryOnly.store(1u);
    }
}

void InitMetrics(const Config& config, TileMetrics& metrics) {
    np_tile_metrics_reset(&metrics.net); np_tile_metrics_reset(&metrics.parse); np_tile_metrics_reset(&metrics.data); np_tile_metrics_reset(&metrics.pulse); np_tile_metrics_reset(&metrics.cert); np_tile_metrics_reset(&metrics.finality); np_tile_metrics_reset(&metrics.recover);
    for (uint32_t i = 0; i < config.verifyTiles; ++i) np_tile_metrics_reset(&metrics.verify[i]);
    for (uint32_t i = 0; i < config.lockTiles; ++i) np_tile_metrics_reset(&metrics.lock[i]);
    for (uint32_t i = 0; i < config.executeTiles; ++i) np_tile_metrics_reset(&metrics.execute[i]);
}

} // namespace

int main(int argc, char** argv) {
    try {
        std::signal(SIGINT, OnSignal); std::signal(SIGTERM, OnSignal);
        const Config config = ParseArgs(argc, argv);
        StartupSockets();
        Rings rings{}; RingStorage storage{};
        NodeCounters counters{};
        InitRings(config, rings, storage, counters);
        TileMetrics metrics{}; InitMetrics(config, metrics);
        np_runtime_config runtimeConfig{};
        np_runtime_config_default(&runtimeConfig);
        runtimeConfig.cpu_count = std::max(1u, std::thread::hardware_concurrency());
        runtimeConfig.numa_nodes = static_cast<uint32_t>(std::max(1, np_linux_detect_numa_nodes()));
        runtimeConfig.pin_base = config.pinBase;
        runtimeConfig.rx_tiles = config.netRxTiles;
        runtimeConfig.tx_tiles = config.netTxTiles;
        runtimeConfig.verify_tiles = config.verifyTiles;
        runtimeConfig.lock_tiles = config.lockTiles;
        runtimeConfig.execute_tiles = config.executeTiles;
        runtimeConfig.rx_packet_budget = config.rxPacketBudget;
        runtimeConfig.tx_packet_budget = config.txPacketBudget;
        runtimeConfig.batch_size = config.udpBatchSize;
        runtimeConfig.reuseport_fanout = config.reuseportFanout;
        runtimeConfig.numa_aware = config.numaAware ? 1u : 0u;
        runtimeConfig.preferred_numa_node = config.preferredNumaNode;
        runtimeConfig.kernel_bypass_mode = config.afxdp ? NP_RUNTIME_BYPASS_AF_XDP : (config.ioUringUdp ? NP_RUNTIME_BYPASS_IO_URING : NP_RUNTIME_BYPASS_UDP);
        np_runtime_tile_plan runtimePlan{};
        if (np_runtime_plan_build(&runtimeConfig, &runtimePlan)) {
            counters.runtimePlanTiles.store(runtimePlan.tile_count);
            counters.runtimePlanDigest.store(np_runtime_plan_digest(&runtimePlan));
            counters.runtimeRingBytes.store(runtimePlan.estimated_ring_bytes);
            counters.runtimeSlabBytes.store(runtimePlan.estimated_slab_bytes);
        }
        np_egress_policy egressPolicy{};
        np_egress_policy_default(&egressPolicy);
        egressPolicy.enabled = config.peerEgressQueues ? 1u : 0u;
        egressPolicy.max_group_packets = config.egressGroupSize;
        egressPolicy.peer_packet_budget = config.egressPeerPacketBudget;
        egressPolicy.peer_byte_budget = config.egressPeerByteBudget;
        egressPolicy.throttle_score = config.egressThrottleScore;
        egressPolicy.fairness_quantum = config.egressFairnessQuantum;
        counters.egressPlanDigest.store(np_egress_policy_digest(config.netTxTiles, static_cast<uint32_t>(config.peers.size() + config.receiptTargets.size()), &egressPolicy));
        np_qos_policy qosPolicy{};
        np_qos_policy_default(&qosPolicy);
        qosPolicy.enabled = config.transportQos ? 1u : 0u;
        qosPolicy.max_tokens = config.qosMaxTokens;
        qosPolicy.refill_per_tick = config.qosRefillPerTick;
        qosPolicy.congestion_low = config.qosCongestionLow;
        qosPolicy.congestion_high = config.qosCongestionHigh;
        qosPolicy.low_priority_drop_score = config.qosLowPriorityDropScore;
        counters.qosDigest.store(np_qos_policy_digest(&qosPolicy));
        if (config.ioUringUdp) counters.iouringPrototypeAttempts.fetch_add(1u);
        if ((config.ioUringUdp || config.iouringExperiment) && np_linux_io_uring_available()) counters.ioUringSelected.fetch_add(1u);
        if (config.afxdp && np_linux_xdp_available()) counters.afxdpSelected.fetch_add(1u);
        WalWriter wal; wal.open(config);
        const ReplayState replay = LoadReplayState(config);
        if (config.mlockWorkspace && np_linux_mlock_current()) counters.linuxTuneOk.fetch_add(1u);
        void* hugeWorkspacePtr = nullptr;
        if (config.hugeWorkspace) {
            hugeWorkspacePtr = np_linux_try_alloc_huge_workspace(config.hugeWorkspaceBytes);
            if (hugeWorkspacePtr != nullptr) counters.hugeWorkspaceOk.fetch_add(1u);
        }
        const uint32_t base = config.pinBase;
        const uint32_t netCore = base + 0u;
        const uint32_t parseCore = netCore + config.netRxTiles + config.netTxTiles;
        const uint32_t verifyBase = parseCore + 1u;
        const uint32_t dataCore = verifyBase + config.verifyTiles;
        const uint32_t pulseCore = dataCore + 1u, lockBase = pulseCore + 1u;
        const uint32_t certCore = lockBase + config.lockTiles, finalityCore = certCore + 1u, recoverCore = finalityCore + 1u;
        const uint32_t executeBase = recoverCore + 1u, metricsCore = executeBase + config.executeTiles;
        const auto start = std::chrono::steady_clock::now();
        std::vector<std::thread> threads;
        for (uint32_t i = 0; i < config.netRxTiles; ++i) threads.emplace_back(NetRxTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), i, netCore + i);
        for (uint32_t i = 0; i < config.netTxTiles; ++i) threads.emplace_back(NetTxTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), i, netCore + config.netRxTiles + i);
        threads.emplace_back(ParseTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), parseCore);
        for (uint32_t i = 0; i < config.verifyTiles; ++i) threads.emplace_back(VerifyTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), i, verifyBase + i);
        threads.emplace_back(DataTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), dataCore);
        threads.emplace_back(PulseTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), pulseCore);
        for (uint32_t i = 0; i < config.lockTiles; ++i) threads.emplace_back(LockTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), std::ref(wal), i, lockBase + i);
        threads.emplace_back(CertTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), std::ref(wal), certCore);
        threads.emplace_back(FinalityTile, std::cref(config), std::cref(replay), std::ref(rings), std::ref(counters), std::ref(metrics), finalityCore);
        threads.emplace_back(RecoverTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), std::ref(wal), recoverCore);
        for (uint32_t i = 0; i < config.executeTiles; ++i) threads.emplace_back(ExecuteTile, std::cref(config), std::ref(rings), std::ref(counters), std::ref(metrics), std::ref(wal), i, executeBase + i);
        threads.emplace_back(MetricsTile, std::cref(config), std::cref(rings), std::cref(counters), std::cref(metrics), start, metricsCore);
        if (config.metricsHttp) threads.emplace_back(MetricsHttpTile, std::cref(config), std::cref(counters), start, metricsCore + 1u);
        for (std::thread& thread : threads) if (thread.joinable()) thread.join();
        if (hugeWorkspacePtr != nullptr) np_linux_free_huge_workspace(hugeWorkspacePtr, config.hugeWorkspaceBytes);
        CleanupSockets();
        std::cout << "\nNovaPulse node stopped cleanly.\n";
        return 0;
    } catch (const std::exception& error) {
        running.store(false); std::cerr << "novanode error: " << error.what() << "\n"; CleanupSockets(); return 1;
    }
}
