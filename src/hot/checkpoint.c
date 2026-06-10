#include "novapulse/c/checkpoint.h"
#include "novapulse/c/hash.h"

static uint32_t np_popcount64_local(uint64_t v) {
    uint32_t c = 0u;
    while (v) { c += (uint32_t)(v & 1u); v >>= 1u; }
    return c;
}

uint64_t np_checkpoint_root_low(const np_checkpoint_record* r) {
    if (!r) return 0u;
    uint64_t v = 0x43484B50544C4F57ull; /* CHKPTLOW */
    v = np_mix64(v ^ r->epoch);
    v = np_mix64(v ^ r->sequence);
    v = np_mix64(v ^ r->from_batch);
    v = np_mix64(v ^ r->to_batch);
    v = np_mix64(v ^ r->state_root_low);
    v = np_mix64(v ^ r->cert_root_low);
    v = np_mix64(v ^ r->total_tx);
    v = np_mix64(v ^ r->signer_bitmap);
    return v;
}

uint64_t np_checkpoint_root_high(const np_checkpoint_record* r) {
    if (!r) return 0u;
    uint64_t v = 0x43484B5054484947ull; /* CHKPTHIG */
    v = np_mix64(v ^ r->epoch);
    v = np_mix64(v ^ (r->sequence << 1u));
    v = np_mix64(v ^ r->from_batch);
    v = np_mix64(v ^ r->to_batch);
    v = np_mix64(v ^ r->state_root_high);
    v = np_mix64(v ^ r->cert_root_high);
    v = np_mix64(v ^ (r->total_tx << 1u));
    v = np_mix64(v ^ np_mix64(r->signer_bitmap));
    return v;
}

void np_checkpoint_record_build(uint64_t epoch, uint64_t sequence, uint64_t from_batch, uint64_t to_batch,
                                const np_state_checkpoint* state, uint64_t cert_root_low, uint64_t cert_root_high,
                                uint64_t signer_bitmap, np_checkpoint_record* out) {
    if (!out) return;
    out->epoch = epoch;
    out->sequence = sequence;
    out->from_batch = from_batch;
    out->to_batch = to_batch;
    out->state_root_low = state ? state->global_low : 0u;
    out->state_root_high = state ? state->global_high : 0u;
    out->cert_root_low = cert_root_low;
    out->cert_root_high = cert_root_high;
    out->total_tx = state ? state->total_tx : 0u;
    out->signer_bitmap = signer_bitmap;
    out->checkpoint_root_low = np_checkpoint_root_low(out);
    out->checkpoint_root_high = np_checkpoint_root_high(out);
}

int np_checkpoint_vote_matches_record(const np_checkpoint_vote* v, const np_checkpoint_record* r) {
    if (!v || !r) return 0;
    return v->epoch == r->epoch && v->sequence == r->sequence &&
           v->from_batch == r->from_batch && v->to_batch == r->to_batch &&
           v->state_root_low == r->state_root_low && v->state_root_high == r->state_root_high &&
           v->cert_root_low == r->cert_root_low && v->cert_root_high == r->cert_root_high;
}

int np_checkpoint_cert_build(const np_checkpoint_vote* votes, uint32_t vote_count, uint32_t validator_count,
                             uint32_t quorum, np_checkpoint_cert* out) {
    if (!out) return 0;
    out->record = (np_checkpoint_record){0};
    out->validator_count = validator_count;
    out->quorum = quorum;
    out->vote_count = vote_count;
    out->valid = 0u;
    if (!votes || vote_count == 0u || validator_count == 0u || validator_count > NP_CHECKPOINT_MAX_VALIDATORS || quorum == 0u) return 0;

    uint64_t signers = 0u;
    const np_checkpoint_vote* first = &votes[0];
    for (uint32_t i = 0; i < vote_count; ++i) {
        const np_checkpoint_vote* v = &votes[i];
        if (v->signer >= validator_count) return 0;
        if (v->epoch != first->epoch || v->sequence != first->sequence || v->from_batch != first->from_batch || v->to_batch != first->to_batch) return 0;
        if (v->state_root_low != first->state_root_low || v->state_root_high != first->state_root_high) return 0;
        if (v->cert_root_low != first->cert_root_low || v->cert_root_high != first->cert_root_high) return 0;
        signers |= (1ull << v->signer);
    }
    if (np_popcount64_local(signers) < quorum) return 0;

    np_state_checkpoint state = {0};
    state.checkpoint = first->sequence;
    state.global_low = first->state_root_low;
    state.global_high = first->state_root_high;
    state.total_tx = 0u;
    state.max_height = 0u;
    np_checkpoint_record_build(first->epoch, first->sequence, first->from_batch, first->to_batch,
                               &state, first->cert_root_low, first->cert_root_high, signers, &out->record);
    out->valid = 1u;
    return 1;
}

int np_checkpoint_cert_verify(const np_checkpoint_cert* cert) {
    if (!cert || !cert->valid) return 0;
    if (cert->validator_count == 0u || cert->validator_count > NP_CHECKPOINT_MAX_VALIDATORS) return 0;
    const uint64_t allowed = cert->validator_count == 64u ? ~0ull : ((1ull << cert->validator_count) - 1ull);
    if ((cert->record.signer_bitmap & ~allowed) != 0u) return 0;
    if (np_popcount64_local(cert->record.signer_bitmap) < cert->quorum) return 0;
    return cert->record.checkpoint_root_low == np_checkpoint_root_low(&cert->record) &&
           cert->record.checkpoint_root_high == np_checkpoint_root_high(&cert->record);
}
