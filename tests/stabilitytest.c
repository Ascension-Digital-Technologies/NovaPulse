#include "novapulse/c/stability.h"
#include <stdio.h>

int main(void) {
    np_stability_sample s[4];
    for (int i = 0; i < 4; ++i) np_stability_sample_zero(&s[i]);
    s[0].timestamp_ms = 0;    s[0].tx_finalized = 100; s[0].tx_executed = 100; s[0].certificates = 1; s[0].memory_kb = 1000;
    s[1].timestamp_ms = 1000; s[1].tx_finalized = 200; s[1].tx_executed = 198; s[1].certificates = 2; s[1].memory_kb = 1004;
    s[2].timestamp_ms = 2000; s[2].tx_finalized = 320; s[2].tx_executed = 320; s[2].certificates = 3; s[2].memory_kb = 1008;
    s[3].timestamp_ms = 3000; s[3].tx_finalized = 450; s[3].tx_executed = 449; s[3].certificates = 4; s[3].memory_kb = 1012;
    np_stability_summary out;
    if (!np_stability_summarize(s, 4, 10, &out)) return 1;
    if (out.samples != 4 || out.tx_finalized_delta != 350 || out.max_execution_lag != 2 || !out.pass) return 2;
    if (np_stability_failure_score(&s[0], &s[3]) != 0) return 3;
    s[3].invalid_signatures = 2;
    if (np_stability_failure_score(&s[0], &s[3]) != 16) return 4;
    printf("stabilitytest PASS\n");
    return 0;
}
