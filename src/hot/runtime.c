#include "novapulse/c/runtime.h"
#include "novapulse/c/hash.h"
#include <string.h>

static uint32_t np_rt_clamp_u32(uint32_t v, uint32_t lo, uint32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void np_runtime_config_default(np_runtime_config* config) {
    if (config == 0) return;
    memset(config, 0, sizeof(*config));
    config->cpu_count = 1;
    config->numa_nodes = 1;
    config->rx_tiles = 1;
    config->tx_tiles = 1;
    config->parse_tiles = 1;
    config->verify_tiles = 1;
    config->lock_tiles = 1;
    config->execute_tiles = 1;
    config->rx_packet_budget = 128;
    config->tx_packet_budget = 128;
    config->batch_size = 32;
    config->reuseport_fanout = 1;
    config->kernel_bypass_mode = NP_RUNTIME_BYPASS_UDP;
}

static int np_rt_add_tile(np_runtime_tile_plan* plan, const np_runtime_config* cfg, uint32_t kind, uint32_t index, uint32_t budget) {
    if (plan->tile_count >= NP_RUNTIME_MAX_TILES) return 0;
    const uint32_t slot = plan->tile_count++;
    const uint32_t cpus = cfg->cpu_count == 0 ? 1u : cfg->cpu_count;
    const uint32_t numa_nodes = cfg->numa_nodes == 0 ? 1u : cfg->numa_nodes;
    plan->kind[slot] = kind;
    plan->budget[slot] = budget;
    plan->cpu[slot] = (cfg->pin_base + slot) % cpus;
    if (cfg->numa_aware) plan->numa_node[slot] = (cfg->preferred_numa_node + index) % numa_nodes;
    else plan->numa_node[slot] = 0;
    return 1;
}

int np_runtime_plan_build(const np_runtime_config* config, np_runtime_tile_plan* plan) {
    if (config == 0 || plan == 0) return 0;
    memset(plan, 0, sizeof(*plan));
    np_runtime_config cfg = *config;
    if (cfg.cpu_count == 0) cfg.cpu_count = 1;
    if (cfg.numa_nodes == 0) cfg.numa_nodes = 1;
    cfg.rx_tiles = np_rt_clamp_u32(cfg.rx_tiles, 1, 8);
    cfg.tx_tiles = np_rt_clamp_u32(cfg.tx_tiles, 1, 8);
    cfg.parse_tiles = np_rt_clamp_u32(cfg.parse_tiles, 1, 4);
    cfg.verify_tiles = np_rt_clamp_u32(cfg.verify_tiles, 1, 16);
    cfg.lock_tiles = np_rt_clamp_u32(cfg.lock_tiles, 1, 16);
    cfg.execute_tiles = np_rt_clamp_u32(cfg.execute_tiles, 1, 16);
    cfg.batch_size = np_rt_clamp_u32(cfg.batch_size, 1, 64);
    cfg.rx_packet_budget = np_rt_clamp_u32(cfg.rx_packet_budget, cfg.batch_size, 4096);
    cfg.tx_packet_budget = np_rt_clamp_u32(cfg.tx_packet_budget, cfg.batch_size, 4096);
    cfg.reuseport_fanout = np_rt_clamp_u32(cfg.reuseport_fanout, 1, cfg.rx_tiles);

    for (uint32_t i = 0; i < cfg.rx_tiles; ++i) if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_RX, i, cfg.rx_packet_budget)) return 0;
    for (uint32_t i = 0; i < cfg.tx_tiles; ++i) if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_TX, i, cfg.tx_packet_budget)) return 0;
    for (uint32_t i = 0; i < cfg.parse_tiles; ++i) if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_PARSE, i, cfg.rx_packet_budget)) return 0;
    for (uint32_t i = 0; i < cfg.verify_tiles; ++i) if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_VERIFY, i, cfg.rx_packet_budget)) return 0;
    if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_DATA, 0, cfg.rx_packet_budget)) return 0;
    if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_PULSE, 0, cfg.rx_packet_budget)) return 0;
    for (uint32_t i = 0; i < cfg.lock_tiles; ++i) if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_LOCK, i, cfg.rx_packet_budget)) return 0;
    if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_CERT, 0, cfg.tx_packet_budget)) return 0;
    if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_FINALITY, 0, cfg.tx_packet_budget)) return 0;
    if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_RECOVER, 0, cfg.tx_packet_budget)) return 0;
    for (uint32_t i = 0; i < cfg.execute_tiles; ++i) if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_EXECUTE, i, cfg.tx_packet_budget)) return 0;
    if (!np_rt_add_tile(plan, &cfg, NP_RUNTIME_TILE_METRICS, 0, 1)) return 0;

    plan->reuseport_sockets = cfg.reuseport_fanout;
    plan->kernel_bypass_ready = cfg.kernel_bypass_mode == NP_RUNTIME_BYPASS_UDP ? 1u : 0u;
    plan->estimated_ring_bytes = (uint64_t)plan->tile_count * (uint64_t)(cfg.rx_packet_budget + cfg.tx_packet_budget) * 64ull;
    plan->estimated_slab_bytes = (uint64_t)cfg.batch_size * (uint64_t)plan->tile_count * 2048ull;
    return 1;
}

uint64_t np_runtime_plan_digest(const np_runtime_tile_plan* plan) {
    if (plan == 0) return 0;
    uint64_t h = 0xBADC0FFEE0DDF00Dull;
    h = np_mix64(h ^ plan->tile_count ^ (plan->estimated_ring_bytes << 1u) ^ (plan->estimated_slab_bytes << 7u));
    for (uint32_t i = 0; i < plan->tile_count && i < NP_RUNTIME_MAX_TILES; ++i) {
        h = np_mix64(h ^ ((uint64_t)plan->kind[i] << 48u) ^ ((uint64_t)plan->cpu[i] << 24u) ^ ((uint64_t)plan->numa_node[i] << 16u) ^ plan->budget[i]);
    }
    return h;
}

const char* np_runtime_tile_kind_name(uint32_t kind) {
    switch (kind) {
        case NP_RUNTIME_TILE_RX: return "rx";
        case NP_RUNTIME_TILE_TX: return "tx";
        case NP_RUNTIME_TILE_PARSE: return "parse";
        case NP_RUNTIME_TILE_VERIFY: return "verify";
        case NP_RUNTIME_TILE_DATA: return "data";
        case NP_RUNTIME_TILE_PULSE: return "pulse";
        case NP_RUNTIME_TILE_LOCK: return "lock";
        case NP_RUNTIME_TILE_CERT: return "cert";
        case NP_RUNTIME_TILE_FINALITY: return "finality";
        case NP_RUNTIME_TILE_RECOVER: return "recover";
        case NP_RUNTIME_TILE_EXECUTE: return "execute";
        case NP_RUNTIME_TILE_METRICS: return "metrics";
        default: return "unknown";
    }
}

uint32_t np_runtime_recommended_batch(uint32_t mtu_payload_bytes, uint32_t cpu_count) {
    uint32_t batch = 16;
    if (mtu_payload_bytes <= 256) batch = 64;
    else if (mtu_payload_bytes <= 512) batch = 48;
    else if (mtu_payload_bytes <= 1024) batch = 32;
    else batch = 16;
    if (cpu_count <= 4 && batch > 32) batch = 32;
    return batch;
}

uint32_t np_runtime_recommended_packet_budget(uint32_t batch_size, uint32_t latency_target_us) {
    batch_size = np_rt_clamp_u32(batch_size, 1, 64);
    uint32_t rounds = latency_target_us <= 500 ? 2u : (latency_target_us <= 2000 ? 4u : 8u);
    return np_rt_clamp_u32(batch_size * rounds, batch_size, 4096);
}

int np_runtime_validate_packet_budget(uint32_t budget) {
    return budget >= 1u && budget <= 4096u;
}
