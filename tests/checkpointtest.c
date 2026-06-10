#include "novapulse/c/checkpoint.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    np_state_lane lanes[2];
    np_state_lane_init(&lanes[0]);
    np_state_lane_init(&lanes[1]);
    np_state_delta d = {0};
    d.lane = 0; d.batch = 10; d.cell = 123; d.tx_count = 50; d.digest_low = 7; d.digest_high = 9; d.op = 1;
    np_state_apply_delta(&lanes[0], &d);
    d.lane = 1; d.batch = 11; d.cell = 456; d.tx_count = 20; d.digest_low = 8; d.digest_high = 10;
    np_state_apply_delta(&lanes[1], &d);

    np_state_checkpoint state;
    np_state_checkpoint_build(lanes, 2, 1, &state);
    np_checkpoint_record record;
    np_checkpoint_record_build(1, 1, 1, 11, &state, 111, 222, 0x0f, &record);
    if (record.checkpoint_root_low == 0 || record.checkpoint_root_high == 0) return 1;
    if (record.total_tx != 70) return 2;

    np_checkpoint_vote votes[3];
    memset(votes, 0, sizeof(votes));
    for (uint16_t i = 0; i < 3; ++i) {
        votes[i].epoch = record.epoch;
        votes[i].sequence = record.sequence;
        votes[i].from_batch = record.from_batch;
        votes[i].to_batch = record.to_batch;
        votes[i].state_root_low = record.state_root_low;
        votes[i].state_root_high = record.state_root_high;
        votes[i].cert_root_low = record.cert_root_low;
        votes[i].cert_root_high = record.cert_root_high;
        votes[i].signer = i;
        if (!np_checkpoint_vote_matches_record(&votes[i], &record)) return 3;
    }
    np_checkpoint_cert cert;
    if (!np_checkpoint_cert_build(votes, 3, 4, 3, &cert)) return 4;
    if (!np_checkpoint_cert_verify(&cert)) return 5;
    cert.record.checkpoint_root_low ^= 1u;
    if (np_checkpoint_cert_verify(&cert)) return 6;
    printf("checkpointtest PASS\n");
    return 0;
}
