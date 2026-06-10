#include "novapulse/c/iouring.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    np_iouring_udp_plan p;
    if (!np_iouring_udp_plan_build(1u, 128u, 0u, &p)) return 1;
    if (p.queue_depth != 128u) return 2;
    if (p.active != 0u) return 3;
    const char* status = np_iouring_udp_status(&p);
    if (!status || strlen(status) == 0u) return 4;
    printf("iouringtest PASS status=%s digest=%llu\n", status, (unsigned long long)p.digest);
    return 0;
}
