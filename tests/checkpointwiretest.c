#include "novapulse/c/frame.h"
#include "novapulse/c/checkpoint.h"
#include "novapulse/c/state.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int roundtrip_kind(uint16_t kind) {
    np_frame_header h;
    np_frame_header_init(&h, kind);
    h.network = 7;
    h.epoch = 11;
    h.pulse = 19;
    h.lane = 3;
    h.flags = 2;
    h.payload_size = sizeof(np_checkpoint_record);
    h.digest_low = 1234;
    h.digest_high = 5678;
    unsigned char bytes[NP_FRAME_HEADER_WIRE_SIZE + sizeof(np_checkpoint_record)];
    memset(bytes, 0, sizeof(bytes));
    if (!np_frame_encode_header(&h, bytes, sizeof(bytes))) return 0;
    np_frame_header decoded;
    if (!np_frame_decode_header(bytes, sizeof(bytes), &decoded)) return 0;
    if (!np_frame_validate_header(&decoded, sizeof(bytes))) return 0;
    return decoded.kind == kind && decoded.network == h.network && decoded.epoch == h.epoch && decoded.payload_size == h.payload_size;
}

int main(void) {
    np_state_lane lanes[2];
    np_state_lane_init(&lanes[0]);
    np_state_lane_init(&lanes[1]);
    np_state_delta d;
    memset(&d, 0, sizeof(d));
    d.lane = 0;
    d.batch = 5;
    d.tx_count = 100;
    d.cell = 99;
    d.digest_low = 42;
    d.digest_high = 43;
    d.op = 1;
    np_state_apply_delta(&lanes[0], &d);
    np_state_checkpoint state;
    np_state_checkpoint_build(lanes, 2, 1, &state);
    np_checkpoint_record rec;
    np_checkpoint_record_build(1, 1, 1, 5, &state, 77, 88, 0x0f, &rec);
    if (np_checkpoint_root_low(&rec) != rec.checkpoint_root_low) return 1;
    if (np_checkpoint_root_high(&rec) != rec.checkpoint_root_high) return 1;
    if (!roundtrip_kind(NP_FRAME_CHECKPOINT_FRAME)) return 2;
    if (!roundtrip_kind(NP_FRAME_CHECKPOINT_VOTE)) return 3;
    if (!roundtrip_kind(NP_FRAME_CHECKPOINT_CERT)) return 4;
    if (!roundtrip_kind(NP_FRAME_CHECKPOINT_PRUNE_HINT)) return 5;
    printf("checkpointwiretest PASS\n");
    return 0;
}
