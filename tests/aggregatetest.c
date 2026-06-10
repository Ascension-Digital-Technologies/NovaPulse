#include "novapulse/c/aggregate.h"
#include "novapulse/c/crypto.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    np_keypair keys[4];
    np_public_key pubs[4];
    uint8_t has[4] = {1, 1, 1, 1};
    for (uint32_t i = 0; i < 4u; ++i) {
        if (!np_crypto_generate_keypair(&keys[i])) {
            fprintf(stderr, "key generation failed\n");
            return 1;
        }
        pubs[i] = keys[i].public_key;
    }

    const uint8_t msg[] = "novapulse aggregate certificate scaffold";
    np_aggregate_tag tag;
    if (!np_aggregate_build_tag(msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 0x7u, &tag)) {
        fprintf(stderr, "aggregate build failed\n");
        return 1;
    }
    if (!np_aggregate_verify_tag(msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 0x7u, &tag)) {
        fprintf(stderr, "aggregate verify failed\n");
        return 1;
    }
    uint8_t badmsg[] = "novapulse aggregate certificate scaffolf";
    if (np_aggregate_verify_tag(badmsg, (uint32_t)strlen((const char*)badmsg), pubs, has, 4u, 0x7u, &tag)) {
        fprintf(stderr, "aggregate accepted bad message\n");
        return 1;
    }
    if (np_aggregate_verify_tag(msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 0xBu, &tag)) {
        fprintf(stderr, "aggregate accepted wrong signer bitmap\n");
        return 1;
    }
    printf("aggregatetest PASS backend=%s\n", np_crypto_backend());
    return 0;
}
