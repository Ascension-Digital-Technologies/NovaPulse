#include "novapulse/c/edge.h"
#include "novapulse/c/hash.h"

static uint64_t np_edge_mix_score(int32_t score) {
    return ((uint64_t)(uint32_t)score << 32u) ^ (uint64_t)(uint32_t)(-score);
}

void np_edge_policy_default(np_edge_policy* out) {
    if (!out) return;
    out->enabled = 0u;
    out->quarantine_score = -1000;
    out->penalty_quarantine_score = -250;
    out->ingress_drop_weight = 4u;
    out->egress_drop_weight = 3u;
    out->qos_drop_weight = 2u;
    out->malformed_weight = 32u;
    out->unknown_weight = 48u;
    out->recovery_weight = 1u;
    out->good_frame_credit = 1u;
    out->decay_per_tick = 2u;
    out->quarantine_ns = UINT64_C(30000000000); /* 30 seconds */
}

void np_edge_peer_init(np_edge_peer_state* peer, uint32_t peer_key, const np_edge_policy* policy) {
    if (!peer) return;
    np_edge_policy local;
    if (!policy) { np_edge_policy_default(&local); policy = &local; }
    peer->peer_key = peer_key;
    peer->score = 0;
    peer->events = 0u;
    peer->penalties = 0u;
    peer->quarantines = 0u;
    peer->quarantined_until_ns = 0u;
    peer->last_update_ns = 0u;
    peer->digest = np_mix64(UINT64_C(0xED6EED6EED6EED6E) ^ peer_key ^ np_edge_policy_digest(policy));
}

static uint64_t np_edge_sample_penalty(const np_edge_policy* p, const np_edge_sample* s) {
    if (!s) return 0u;
    uint64_t penalty = 0u;
    penalty += s->ingress_drops * p->ingress_drop_weight;
    penalty += s->egress_drops * p->egress_drop_weight;
    penalty += s->qos_drops * p->qos_drop_weight;
    penalty += s->malformed_frames * p->malformed_weight;
    penalty += s->unknown_peer_frames * p->unknown_weight;
    penalty += s->recovery_frames * p->recovery_weight;
    return penalty;
}

np_edge_decision np_edge_observe(np_edge_peer_state* peer, const np_edge_policy* policy, const np_edge_sample* sample, uint64_t now_ns) {
    np_edge_decision d;
    d.action = NP_EDGE_ACTION_ALLOW;
    d.score = 0;
    d.penalty = 0u;
    d.quarantined_until_ns = 0u;
    d.digest = np_mix64(UINT64_C(0xED9EDEC1A55C0FFE) ^ now_ns);

    np_edge_policy local;
    if (!policy) { np_edge_policy_default(&local); policy = &local; }
    if (!peer || !policy->enabled) return d;

    if (peer->quarantined_until_ns != 0u && peer->quarantined_until_ns > now_ns) {
        d.action = NP_EDGE_ACTION_QUARANTINE;
        d.score = peer->score;
        d.quarantined_until_ns = peer->quarantined_until_ns;
        d.digest = np_mix64(peer->digest ^ d.quarantined_until_ns ^ UINT64_C(0x5151515151515151));
        return d;
    }

    if (peer->quarantined_until_ns != 0u && peer->quarantined_until_ns <= now_ns) {
        peer->quarantined_until_ns = 0u;
        if (peer->score < policy->penalty_quarantine_score) peer->score = policy->penalty_quarantine_score;
    }

    const uint64_t penalty = np_edge_sample_penalty(policy, sample);
    const uint64_t credit = sample ? sample->good_frames * policy->good_frame_credit : 0u;
    peer->events += sample ? (sample->good_frames + sample->ingress_drops + sample->egress_drops + sample->qos_drops + sample->malformed_frames + sample->unknown_peer_frames + sample->recovery_frames) : 0u;
    peer->penalties += penalty;
    if (credit > 0u && peer->score < 1000) {
        int64_t next = (int64_t)peer->score + (int64_t)credit;
        if (next > 1000) next = 1000;
        peer->score = (int32_t)next;
    }
    if (penalty > 0u) {
        int64_t next = (int64_t)peer->score - (int64_t)penalty;
        if (next < -1000000) next = -1000000;
        peer->score = (int32_t)next;
        d.action = NP_EDGE_ACTION_PENALIZE;
    }
    if (peer->score <= policy->quarantine_score || (int64_t)penalty >= (int64_t)(0 - policy->penalty_quarantine_score)) {
        peer->quarantined_until_ns = now_ns + policy->quarantine_ns;
        peer->quarantines += 1u;
        d.action = NP_EDGE_ACTION_QUARANTINE;
    }
    peer->last_update_ns = now_ns;
    peer->digest = np_mix64(peer->digest ^ peer->events ^ (peer->penalties << 1u) ^ (peer->quarantines << 2u) ^ np_edge_mix_score(peer->score) ^ now_ns);
    d.score = peer->score;
    d.penalty = penalty;
    d.quarantined_until_ns = peer->quarantined_until_ns;
    d.digest = np_mix64(peer->digest ^ d.penalty ^ d.action ^ np_edge_policy_digest(policy));
    return d;
}

void np_edge_tick(np_edge_peer_state* peers, uint32_t peer_count, const np_edge_policy* policy, uint64_t now_ns) {
    if (!peers || peer_count == 0u) return;
    np_edge_policy local;
    if (!policy) { np_edge_policy_default(&local); policy = &local; }
    for (uint32_t i = 0u; i < peer_count; ++i) {
        if (peers[i].quarantined_until_ns != 0u && peers[i].quarantined_until_ns <= now_ns) peers[i].quarantined_until_ns = 0u;
        if (peers[i].score < 0) {
            int64_t next = (int64_t)peers[i].score + (int64_t)policy->decay_per_tick;
            if (next > 0) next = 0;
            peers[i].score = (int32_t)next;
        } else if (peers[i].score > 0) {
            int64_t next = (int64_t)peers[i].score - (int64_t)policy->decay_per_tick;
            if (next < 0) next = 0;
            peers[i].score = (int32_t)next;
        }
        peers[i].digest = np_mix64(peers[i].digest ^ now_ns ^ np_edge_mix_score(peers[i].score));
    }
}

uint64_t np_edge_policy_digest(const np_edge_policy* policy) {
    np_edge_policy local;
    if (!policy) { np_edge_policy_default(&local); policy = &local; }
    const uint64_t words[12] = {
        policy->enabled,
        (uint32_t)policy->quarantine_score,
        (uint32_t)policy->penalty_quarantine_score,
        policy->ingress_drop_weight,
        policy->egress_drop_weight,
        policy->qos_drop_weight,
        policy->malformed_weight,
        policy->unknown_weight,
        policy->recovery_weight,
        policy->good_frame_credit,
        policy->decay_per_tick,
        policy->quarantine_ns
    };
    np_hash256 h = np_hash_words(words, 12u);
    return h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
}

uint64_t np_edge_peer_digest(const np_edge_peer_state* peer) {
    if (!peer) return 0u;
    return np_mix64(peer->digest ^ peer->peer_key ^ np_edge_mix_score(peer->score) ^ peer->events ^ (peer->penalties << 1u) ^ (peer->quarantines << 2u));
}

void np_edge_table_init(np_edge_table* table, const np_edge_policy* policy) {
    if (!table) return;
    table->peer_count = 0u;
    table->reloads = 0u;
    table->rejects = 0u;
    table->digest = np_mix64(UINT64_C(0x4000ED6E4000ED6E) ^ np_edge_policy_digest(policy));
}

np_edge_peer_state* np_edge_table_find(np_edge_table* table, uint32_t peer_key) {
    if (!table) return (np_edge_peer_state*)0;
    for (uint32_t i = 0u; i < table->peer_count; ++i) {
        if (table->peers[i].peer_key == peer_key) return &table->peers[i];
    }
    return (np_edge_peer_state*)0;
}

np_edge_peer_state* np_edge_table_get(np_edge_table* table, uint32_t peer_key, const np_edge_policy* policy) {
    if (!table) return (np_edge_peer_state*)0;
    np_edge_peer_state* found = np_edge_table_find(table, peer_key);
    if (found) return found;
    if (table->peer_count >= NP_EDGE_MAX_PEERS) {
        table->rejects += 1u;
        table->digest = np_mix64(table->digest ^ table->rejects ^ UINT64_C(0xBADBADBADBAD));
        return (np_edge_peer_state*)0;
    }
    np_edge_peer_state* peer = &table->peers[table->peer_count++];
    np_edge_peer_init(peer, peer_key, policy);
    table->digest = np_mix64(table->digest ^ np_edge_peer_digest(peer) ^ table->peer_count);
    return peer;
}

np_edge_decision np_edge_table_observe(np_edge_table* table, const np_edge_policy* policy, uint32_t peer_key, const np_edge_sample* sample, uint64_t now_ns) {
    np_edge_peer_state* peer = np_edge_table_get(table, peer_key, policy);
    np_edge_decision d = np_edge_observe(peer, policy, sample, now_ns);
    if (table && peer) table->digest = np_mix64(table->digest ^ d.digest ^ np_edge_peer_digest(peer));
    return d;
}

uint32_t np_edge_table_load_quarantine(np_edge_table* table, const np_edge_policy* policy, uint32_t peer_key, int32_t score, uint64_t quarantined_until_ns, uint64_t penalties, uint64_t quarantines, uint64_t now_ns) {
    np_edge_peer_state* peer = np_edge_table_get(table, peer_key, policy);
    if (!table || !peer) return 0u;
    peer->score = score;
    peer->penalties += penalties;
    peer->quarantines += quarantines;
    peer->quarantined_until_ns = quarantined_until_ns > now_ns ? quarantined_until_ns : 0u;
    peer->last_update_ns = now_ns;
    peer->digest = np_mix64(peer->digest ^ np_edge_mix_score(peer->score) ^ peer->penalties ^ (peer->quarantines << 2u) ^ peer->quarantined_until_ns);
    table->reloads += 1u;
    table->digest = np_mix64(table->digest ^ np_edge_peer_digest(peer) ^ table->reloads);
    return 1u;
}

uint32_t np_edge_table_quarantined_count(const np_edge_table* table, uint64_t now_ns) {
    if (!table) return 0u;
    uint32_t count = 0u;
    for (uint32_t i = 0u; i < table->peer_count; ++i) {
        if (table->peers[i].quarantined_until_ns != 0u && table->peers[i].quarantined_until_ns > now_ns) ++count;
    }
    return count;
}

int32_t np_edge_table_worst_score(const np_edge_table* table) {
    if (!table || table->peer_count == 0u) return 0;
    int32_t worst = table->peers[0].score;
    for (uint32_t i = 1u; i < table->peer_count; ++i) if (table->peers[i].score < worst) worst = table->peers[i].score;
    return worst;
}

uint64_t np_edge_table_digest(const np_edge_table* table) {
    if (!table) return 0u;
    uint64_t d = np_mix64(table->digest ^ table->peer_count ^ (table->reloads << 1u) ^ (table->rejects << 2u));
    for (uint32_t i = 0u; i < table->peer_count; ++i) d = np_mix64(d ^ np_edge_peer_digest(&table->peers[i]));
    return d;
}

uint32_t np_edge_route_weight(const np_edge_peer_state* peer, uint64_t now_ns, uint32_t base_weight) {
    if (!peer || base_weight == 0u) return 0u;
    if (peer->quarantined_until_ns != 0u && peer->quarantined_until_ns > now_ns) return 0u;
    if (peer->score <= -1000) return 1u;
    if (peer->score < 0) {
        uint32_t penalty = (uint32_t)((-peer->score) / 100);
        if (penalty >= base_weight) return 1u;
        return base_weight - penalty;
    }
    uint32_t bonus = (uint32_t)(peer->score / 100);
    uint32_t out = base_weight + bonus;
    return out < base_weight ? UINT32_MAX : out;
}
