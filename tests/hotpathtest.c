#include "novapulse/c/frame.h"
#include "novapulse/c/hash.h"
#include "novapulse/c/metrics.h"
#include "novapulse/c/ring.h"
#include "novapulse/c/slab.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct item {
    uint64_t a;
    uint64_t b;
} item;

int main(void) {
    const uint64_t words[3] = {1u, 2u, 3u};
    const np_hash256 h1 = np_hash_words(words, 3u);
    const np_hash256 h2 = np_hash_words(words, 3u);
    if (!np_hash_equal(h1, h2)) {
        fprintf(stderr, "hotpathtest failed: hash mismatch\n");
        return 1;
    }

    item slots[4];
    np_ring ring;
    if (!np_ring_init(&ring, slots, 4u, (uint32_t)sizeof(item))) {
        fprintf(stderr, "hotpathtest failed: ring init\n");
        return 1;
    }

    item in = {7u, 9u};
    item out = {0u, 0u};
    if (!np_ring_push(&ring, &in) || !np_ring_pop(&ring, &out) || out.a != 7u || out.b != 9u) {
        fprintf(stderr, "hotpathtest failed: ring push/pop\n");
        return 1;
    }

    uint8_t slabmem[128];
    np_slab slab;
    np_slab_ref ref;
    const char payload[] = "pulse-payload";
    if (!np_slab_init(&slab, slabmem, (uint32_t)sizeof(slabmem)) || !np_slab_write(&slab, payload, (uint32_t)sizeof(payload), &ref)) {
        fprintf(stderr, "hotpathtest failed: slab write\n");
        return 1;
    }
    char copied[32];
    memset(copied, 0, sizeof(copied));
    if (!np_slab_read(&slab, ref, copied, (uint32_t)sizeof(copied)) || strcmp(copied, payload) != 0) {
        fprintf(stderr, "hotpathtest failed: slab read\n");
        return 1;
    }

    np_frame_header header;
    np_frame_header_init(&header, NP_FRAME_PULSE);
    header.network = 42u;
    header.epoch = 1u;
    header.pulse = 11u;
    header.lane = 2u;
    header.payload_size = 8u;
    header.digest_low = h1.word[0];
    header.digest_high = h1.word[1];

    uint8_t wire[NP_FRAME_HEADER_WIRE_SIZE + 8u];
    memset(wire, 0, sizeof(wire));
    if (!np_frame_encode_header(&header, wire, (uint32_t)sizeof(wire))) {
        fprintf(stderr, "hotpathtest failed: frame encode\n");
        return 1;
    }
    np_frame_header decoded;
    if (!np_frame_decode_header(wire, (uint32_t)sizeof(wire), &decoded) || !np_frame_validate_header(&decoded, (uint32_t)sizeof(wire))) {
        fprintf(stderr, "hotpathtest failed: frame decode/validate\n");
        return 1;
    }
    if (decoded.kind != NP_FRAME_PULSE || decoded.network != 42u || decoded.payload_size != 8u) {
        fprintf(stderr, "hotpathtest failed: frame fields\n");
        return 1;
    }

    np_tile_metrics metrics;
    np_tile_metrics_reset(&metrics);
    np_tile_metrics_add_received(&metrics, 3u);
    np_tile_metrics_add_emitted(&metrics, 2u);
    np_tile_metrics_snapshot snap = np_tile_metrics_snapshot_read(&metrics);
    if (snap.received != 3u || snap.emitted != 2u) {
        fprintf(stderr, "hotpathtest failed: metrics\n");
        return 1;
    }

    printf("hotpathtest PASS\n");
    return 0;
}
