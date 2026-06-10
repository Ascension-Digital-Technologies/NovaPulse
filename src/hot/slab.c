#include "novapulse/c/slab.h"
#include "novapulse/c/hash.h"
#include <string.h>

int np_slab_init(np_slab* slab, void* memory, uint32_t capacity) {
    if (slab == 0 || memory == 0 || capacity == 0u) {
        return 0;
    }
    slab->bytes = (uint8_t*)memory;
    slab->capacity = capacity;
    slab->cursor = 0u;
    slab->overflow = 0u;
    return 1;
}

int np_slab_write(np_slab* slab, const void* data, uint32_t size, np_slab_ref* out_ref) {
    if (slab == 0 || data == 0 || out_ref == 0) {
        return 0;
    }
    if (size > slab->capacity || slab->cursor > slab->capacity - size) {
        slab->overflow++;
        return 0;
    }
    memcpy(slab->bytes + slab->cursor, data, size);
    const np_hash256 digest = np_hash_bytes(data, size);
    out_ref->offset = slab->cursor;
    out_ref->size = size;
    out_ref->hash_low = digest.word[0];
    out_ref->hash_high = digest.word[1];
    slab->cursor += size;
    return 1;
}

int np_slab_read(const np_slab* slab, np_slab_ref ref, void* out, uint32_t out_capacity) {
    if (slab == 0 || out == 0 || ref.size > out_capacity) {
        return 0;
    }
    if (ref.offset > slab->capacity || ref.size > slab->capacity - ref.offset) {
        return 0;
    }
    memcpy(out, slab->bytes + ref.offset, ref.size);
    return 1;
}

const uint8_t* np_slab_ptr(const np_slab* slab, np_slab_ref ref) {
    if (slab == 0 || ref.offset > slab->capacity || ref.size > slab->capacity - ref.offset) {
        return 0;
    }
    return slab->bytes + ref.offset;
}

uint32_t np_slab_used(const np_slab* slab) {
    return slab == 0 ? 0u : slab->cursor;
}

uint32_t np_slab_remaining(const np_slab* slab) {
    if (slab == 0 || slab->cursor > slab->capacity) {
        return 0u;
    }
    return slab->capacity - slab->cursor;
}

void np_slab_reset(np_slab* slab) {
    if (slab == 0) {
        return;
    }
    slab->cursor = 0u;
    slab->overflow = 0u;
}
