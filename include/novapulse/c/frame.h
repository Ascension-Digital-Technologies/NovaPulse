#ifndef NOVAPULSE_C_FRAME_H
#define NOVAPULSE_C_FRAME_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

enum np_frame_kind {
    NP_FRAME_TX_BATCH = 1,
    NP_FRAME_PULSE = 2,
    NP_FRAME_CELL_LOCK = 3,
    NP_FRAME_CERT = 4,
    NP_FRAME_RECOVERY = 5,
    NP_FRAME_RECOVERY_VOTE = 6,
    NP_FRAME_RECOVERY_CERT = 7,
    NP_FRAME_DATA_REQUEST = 8,
    NP_FRAME_DATA_SHARD = 9,
    NP_FRAME_PEER_HELLO = 10,
    NP_FRAME_PEER_STATUS = 11,
    NP_FRAME_EQUIVOCATION_PROOF = 12,
    NP_FRAME_CONFLICT_PROOF = 13,
    NP_FRAME_FINAL_RECEIPT = 14,
    NP_FRAME_CERT_RANGE_REQUEST = 15,
    NP_FRAME_CERT_RANGE_RESPONSE = 16,
    NP_FRAME_MISSING_CERT_REQUEST = 17,
    NP_FRAME_MISSING_CERT_RESPONSE = 18,
    NP_FRAME_STATE_DELTA = 19,
    NP_FRAME_STATE_DELTA_REQUEST = 20,
    NP_FRAME_STATE_DELTA_RESPONSE = 21,
    NP_FRAME_STATE_SNAPSHOT = 22,
    NP_FRAME_SNAPSHOT_MANIFEST = 23,
    NP_FRAME_RECOVERY_ORDER = 24,
    NP_FRAME_RECOVERY_WINNER = 25,
    NP_FRAME_RECOVERY_FINAL_RECEIPT = 26,
    NP_FRAME_CHECKPOINT_FRAME = 27,
    NP_FRAME_CHECKPOINT_VOTE = 28,
    NP_FRAME_CHECKPOINT_CERT = 29,
    NP_FRAME_CHECKPOINT_PRUNE_HINT = 30
};

/* Wire header is encoded little-endian by np_frame_encode_header. */
typedef struct np_frame_header {
    uint32_t magic;
    uint16_t version;
    uint16_t kind;
    uint64_t network;
    uint64_t epoch;
    uint64_t pulse;
    uint16_t lane;
    uint16_t flags;
    uint32_t payload_size;
    uint64_t digest_low;
    uint64_t digest_high;
} np_frame_header;

#define NP_FRAME_HEADER_WIRE_SIZE 64u

void np_frame_header_init(np_frame_header* header, uint16_t kind);
int np_frame_encode_header(const np_frame_header* header, void* out, uint32_t out_capacity);
int np_frame_decode_header(const void* data, uint32_t size, np_frame_header* out_header);
int np_frame_validate_header(const np_frame_header* header, uint32_t packet_size);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_FRAME_H */
