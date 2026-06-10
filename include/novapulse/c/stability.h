#ifndef NOVAPULSE_C_STABILITY_H
#define NOVAPULSE_C_STABILITY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rolling soak/failure health counters for long-run validator tests. */
typedef struct np_stability_sample {
    uint64_t timestamp_ms;
    uint64_t tx_finalized;
    uint64_t tx_executed;
    uint64_t certificates;
    uint64_t invalid_certs;
    uint64_t invalid_signatures;
    uint64_t peer_bad_frames;
    uint64_t repair_requests;
    uint64_t repair_responses;
    uint64_t checkpoint_invalid;
    uint64_t memory_kb;
} np_stability_sample;

/* Aggregate summary produced from a time series of stability samples. */
typedef struct np_stability_summary {
    uint64_t samples;
    uint64_t tx_finalized_delta;
    uint64_t tx_executed_delta;
    uint64_t certificate_delta;
    uint64_t invalid_total_delta;
    uint64_t repair_total_delta;
    uint64_t max_execution_lag;
    uint64_t memory_growth_kb;
    uint64_t p50_finalized_per_sec;
    uint64_t p95_finalized_per_sec;
    uint32_t pass;
} np_stability_summary;

void np_stability_sample_zero(np_stability_sample* sample);
void np_stability_summary_zero(np_stability_summary* summary);
uint64_t np_stability_execution_lag(const np_stability_sample* sample);
uint64_t np_stability_failure_score(const np_stability_sample* first, const np_stability_sample* last);
int np_stability_summarize(const np_stability_sample* samples, uint64_t count, uint64_t max_allowed_lag, np_stability_summary* out);

#ifdef __cplusplus
}
#endif

#endif
