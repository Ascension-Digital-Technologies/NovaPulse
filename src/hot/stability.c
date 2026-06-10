#include "novapulse/c/stability.h"

#include <string.h>

static void np_sort_u64(uint64_t* values, uint64_t count) {
    for (uint64_t i = 1u; i < count; ++i) {
        const uint64_t v = values[i];
        uint64_t j = i;
        while (j > 0u && values[j - 1u] > v) {
            values[j] = values[j - 1u];
            --j;
        }
        values[j] = v;
    }
}

void np_stability_sample_zero(np_stability_sample* sample) {
    if (sample != 0) memset(sample, 0, sizeof(*sample));
}

void np_stability_summary_zero(np_stability_summary* summary) {
    if (summary != 0) memset(summary, 0, sizeof(*summary));
}

uint64_t np_stability_execution_lag(const np_stability_sample* sample) {
    if (sample == 0) return 0u;
    return sample->tx_finalized > sample->tx_executed ? sample->tx_finalized - sample->tx_executed : 0u;
}

uint64_t np_stability_failure_score(const np_stability_sample* first, const np_stability_sample* last) {
    if (first == 0 || last == 0) return UINT64_MAX;
    const uint64_t invalid_certs = last->invalid_certs >= first->invalid_certs ? last->invalid_certs - first->invalid_certs : 0u;
    const uint64_t invalid_sigs = last->invalid_signatures >= first->invalid_signatures ? last->invalid_signatures - first->invalid_signatures : 0u;
    const uint64_t bad_frames = last->peer_bad_frames >= first->peer_bad_frames ? last->peer_bad_frames - first->peer_bad_frames : 0u;
    const uint64_t checkpoint_bad = last->checkpoint_invalid >= first->checkpoint_invalid ? last->checkpoint_invalid - first->checkpoint_invalid : 0u;
    return invalid_certs * 16u + invalid_sigs * 8u + bad_frames + checkpoint_bad * 16u;
}

int np_stability_summarize(const np_stability_sample* samples, uint64_t count, uint64_t max_allowed_lag, np_stability_summary* out) {
    if (samples == 0 || out == 0 || count == 0u) return 0;
    np_stability_summary_zero(out);
    out->samples = count;
    const np_stability_sample* first = &samples[0];
    const np_stability_sample* last = &samples[count - 1u];
    out->tx_finalized_delta = last->tx_finalized >= first->tx_finalized ? last->tx_finalized - first->tx_finalized : 0u;
    out->tx_executed_delta = last->tx_executed >= first->tx_executed ? last->tx_executed - first->tx_executed : 0u;
    out->certificate_delta = last->certificates >= first->certificates ? last->certificates - first->certificates : 0u;
    out->invalid_total_delta = np_stability_failure_score(first, last);
    out->repair_total_delta = (last->repair_requests >= first->repair_requests ? last->repair_requests - first->repair_requests : 0u) +
                              (last->repair_responses >= first->repair_responses ? last->repair_responses - first->repair_responses : 0u);
    out->memory_growth_kb = last->memory_kb >= first->memory_kb ? last->memory_kb - first->memory_kb : 0u;
    for (uint64_t i = 0u; i < count; ++i) {
        const uint64_t lag = np_stability_execution_lag(&samples[i]);
        if (lag > out->max_execution_lag) out->max_execution_lag = lag;
    }
    uint64_t rates[128];
    uint64_t rate_count = 0u;
    for (uint64_t i = 1u; i < count && rate_count < 128u; ++i) {
        const uint64_t dt = samples[i].timestamp_ms > samples[i - 1u].timestamp_ms ? samples[i].timestamp_ms - samples[i - 1u].timestamp_ms : 0u;
        const uint64_t dx = samples[i].tx_finalized >= samples[i - 1u].tx_finalized ? samples[i].tx_finalized - samples[i - 1u].tx_finalized : 0u;
        if (dt > 0u) rates[rate_count++] = (dx * 1000u) / dt;
    }
    if (rate_count > 0u) {
        np_sort_u64(rates, rate_count);
        out->p50_finalized_per_sec = rates[rate_count / 2u];
        uint64_t p95_index = (rate_count * 95u) / 100u;
        if (p95_index >= rate_count) p95_index = rate_count - 1u;
        out->p95_finalized_per_sec = rates[p95_index];
    }
    out->pass = (out->tx_finalized_delta > 0u && out->max_execution_lag <= max_allowed_lag && last->tx_finalized >= last->tx_executed) ? 1u : 0u;
    return 1;
}
