#include "novapulse/c/netfanout.h"
#include "novapulse/c/hash.h"

uint32_t np_netfanout_clamp_tiles(uint32_t requested) {
    if (requested == 0u) return 1u;
    if (requested > NP_NETFANOUT_MAX_TILES) return NP_NETFANOUT_MAX_TILES;
    return requested;
}

uint32_t np_netfanout_pick_rx(uint64_t flow_hash, uint32_t rx_tiles) {
    rx_tiles = np_netfanout_clamp_tiles(rx_tiles);
    if (rx_tiles == 1u) return 0u;
    return (uint32_t)(np_mix64(flow_hash) % rx_tiles);
}

uint32_t np_netfanout_pick_tx(uint16_t frame_kind, uint16_t lane, uint64_t digest, uint32_t tx_tiles) {
    tx_tiles = np_netfanout_clamp_tiles(tx_tiles);
    if (tx_tiles == 1u) return 0u;
    const uint64_t key = digest ^ ((uint64_t)frame_kind << 48u) ^ ((uint64_t)lane << 32u) ^ UINT64_C(0x9E3779B97F4A7C15);
    return (uint32_t)(np_mix64(key) % tx_tiles);
}

int np_netfanout_plan_build(uint32_t rx_tiles, uint32_t tx_tiles, uint32_t lock_tiles, uint32_t rx_budget, uint32_t tx_budget, np_netfanout_plan* out) {
    if (!out) return 0;
    rx_tiles = np_netfanout_clamp_tiles(rx_tiles);
    tx_tiles = np_netfanout_clamp_tiles(tx_tiles);
    if (lock_tiles == 0u) lock_tiles = 1u;
    if (rx_budget == 0u) rx_budget = 1u;
    if (tx_budget == 0u) tx_budget = 1u;
    out->rx_tiles = rx_tiles;
    out->tx_tiles = tx_tiles;
    out->rx_packet_budget = rx_budget;
    out->tx_packet_budget = tx_budget;
    out->ingress_rings = rx_tiles;
    /* pulse/cert/finality/recover/checkpoint each have one producer per TX tile, locks have lock_tiles producers per TX tile. */
    out->egress_rings = (uint64_t)tx_tiles * (5u + lock_tiles);
    out->ring_bytes_estimate = (out->ingress_rings + out->egress_rings) * 8192ull * 128ull;
    const uint64_t words[6] = {rx_tiles, tx_tiles, lock_tiles, rx_budget, tx_budget, out->egress_rings};
    np_hash256 h = np_hash_words(words, 6u);
    out->digest = h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
    return 1;
}
