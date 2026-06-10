#ifndef NOVAPULSE_C_AFFINITY_H
#define NOVAPULSE_C_AFFINITY_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Best-effort hot-path thread affinity helpers.
 * Return 1 on success, 0 if unsupported or rejected by the OS.
 */
int np_pin_current_thread(uint32_t cpu_index);
uint32_t np_detect_cpu_count(void);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_AFFINITY_H */
