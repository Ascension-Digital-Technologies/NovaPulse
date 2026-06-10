#include "novapulse/c/discovery.h"
#include "novapulse/c/hash.h"

static int same_peer(const np_discovery_peer* peer, uint32_t ip_be, uint16_t port) {
    return peer != 0 && peer->ip_be == ip_be && peer->port == port;
}

int np_discovery_init(np_discovery_table* table, np_discovery_peer* storage, uint32_t capacity) {
    if (table == 0 || storage == 0 || capacity == 0u) return 0;
    table->peers = storage;
    table->capacity = capacity;
    table->count = 0u;
    for (uint32_t i = 0; i < capacity; ++i) {
        storage[i].ip_be = 0u;
        storage[i].port = 0u;
        storage[i].validator_id = 0u;
        storage[i].last_seen_ns = 0u;
        storage[i].score = 0;
        storage[i].bootstrap = 0u;
        storage[i].active = 0u;
    }
    return 1;
}

int np_discovery_add_or_update(np_discovery_table* table, uint32_t ip_be, uint16_t port, uint16_t validator_id, uint64_t now_ns, int32_t score, int bootstrap) {
    if (table == 0 || table->peers == 0 || port == 0u) return 0;
    for (uint32_t i = 0; i < table->count; ++i) {
        np_discovery_peer* peer = &table->peers[i];
        if (same_peer(peer, ip_be, port)) {
            peer->validator_id = validator_id;
            peer->last_seen_ns = now_ns;
            peer->score = score;
            peer->bootstrap = bootstrap ? 1u : peer->bootstrap;
            peer->active = 1u;
            return 1;
        }
    }
    if (table->count >= table->capacity) return 0;
    np_discovery_peer* peer = &table->peers[table->count++];
    peer->ip_be = ip_be;
    peer->port = port;
    peer->validator_id = validator_id;
    peer->last_seen_ns = now_ns;
    peer->score = score;
    peer->bootstrap = bootstrap ? 1u : 0u;
    peer->active = 1u;
    return 1;
}

int np_discovery_mark_inactive(np_discovery_table* table, uint32_t ip_be, uint16_t port) {
    if (table == 0 || table->peers == 0) return 0;
    for (uint32_t i = 0; i < table->count; ++i) {
        if (same_peer(&table->peers[i], ip_be, port)) {
            table->peers[i].active = 0u;
            return 1;
        }
    }
    return 0;
}

uint32_t np_discovery_active_count(const np_discovery_table* table) {
    if (table == 0 || table->peers == 0) return 0u;
    uint32_t n = 0u;
    for (uint32_t i = 0; i < table->count; ++i) if (table->peers[i].active) ++n;
    return n;
}

static int better_peer(const np_discovery_peer* a, const np_discovery_peer* b) {
    if (a->active != b->active) return a->active > b->active;
    if (a->bootstrap != b->bootstrap) return a->bootstrap > b->bootstrap;
    if (a->score != b->score) return a->score > b->score;
    return a->last_seen_ns > b->last_seen_ns;
}

static uint32_t select_matching(const np_discovery_table* table, np_discovery_peer* out, uint32_t out_capacity, int bootstrap_only) {
    if (table == 0 || table->peers == 0 || out == 0 || out_capacity == 0u) return 0u;
    uint32_t written = 0u;
    for (uint32_t i = 0; i < table->count; ++i) {
        const np_discovery_peer* peer = &table->peers[i];
        if (!peer->active) continue;
        if (bootstrap_only && !peer->bootstrap) continue;
        uint32_t pos = written;
        if (pos < out_capacity) {
            out[pos] = *peer;
            ++written;
        } else {
            uint32_t worst = 0u;
            for (uint32_t j = 1; j < out_capacity; ++j) if (better_peer(&out[worst], &out[j])) worst = j;
            if (better_peer(peer, &out[worst])) out[worst] = *peer;
        }
    }
    const uint32_t n = written < out_capacity ? written : out_capacity;
    for (uint32_t i = 0; i < n; ++i) {
        for (uint32_t j = i + 1u; j < n; ++j) {
            if (better_peer(&out[j], &out[i])) {
                np_discovery_peer tmp = out[i];
                out[i] = out[j];
                out[j] = tmp;
            }
        }
    }
    return n;
}

uint32_t np_discovery_select_bootstrap(const np_discovery_table* table, np_discovery_peer* out, uint32_t out_capacity) {
    return select_matching(table, out, out_capacity, 1);
}

uint32_t np_discovery_select_best(const np_discovery_table* table, np_discovery_peer* out, uint32_t out_capacity) {
    return select_matching(table, out, out_capacity, 0);
}

uint64_t np_discovery_table_digest(const np_discovery_table* table) {
    if (table == 0 || table->peers == 0) return 0u;
    uint64_t acc = 0x4E50444953434F56ULL; /* NPDISCOV */
    for (uint32_t i = 0; i < table->count; ++i) {
        const np_discovery_peer* p = &table->peers[i];
        uint64_t words[4];
        words[0] = ((uint64_t)p->ip_be << 32u) ^ p->port ^ ((uint64_t)p->validator_id << 48u);
        words[1] = p->last_seen_ns;
        words[2] = ((uint64_t)(uint32_t)p->score << 16u) ^ ((uint64_t)p->bootstrap << 8u) ^ p->active;
        words[3] = acc;
        acc = np_hash_words(words, 4u).word[0];
    }
    return acc;
}
