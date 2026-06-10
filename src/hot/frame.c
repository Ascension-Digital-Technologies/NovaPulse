#include "novapulse/c/frame.h"
#include <string.h>

static void np_put16(uint8_t* out, uint16_t value) {
    out[0] = (uint8_t)(value & 0xffu);
    out[1] = (uint8_t)((value >> 8u) & 0xffu);
}

static void np_put32(uint8_t* out, uint32_t value) {
    for (unsigned i = 0; i < 4u; ++i) {
        out[i] = (uint8_t)((value >> (8u * i)) & 0xffu);
    }
}

static void np_put64(uint8_t* out, uint64_t value) {
    for (unsigned i = 0; i < 8u; ++i) {
        out[i] = (uint8_t)((value >> (8u * i)) & 0xffu);
    }
}

static uint16_t np_get16(const uint8_t* in) {
    return (uint16_t)in[0] | ((uint16_t)in[1] << 8u);
}

static uint32_t np_get32(const uint8_t* in) {
    uint32_t value = 0u;
    for (unsigned i = 0; i < 4u; ++i) {
        value |= ((uint32_t)in[i]) << (8u * i);
    }
    return value;
}

static uint64_t np_get64(const uint8_t* in) {
    uint64_t value = 0u;
    for (unsigned i = 0; i < 8u; ++i) {
        value |= ((uint64_t)in[i]) << (8u * i);
    }
    return value;
}

void np_frame_header_init(np_frame_header* header, uint16_t kind) {
    if (header == 0) {
        return;
    }
    memset(header, 0, sizeof(*header));
    header->magic = NP_FRAME_MAGIC;
    header->version = NP_FRAME_VERSION;
    header->kind = kind;
}

int np_frame_encode_header(const np_frame_header* header, void* out, uint32_t out_capacity) {
    if (header == 0 || out == 0 || out_capacity < NP_FRAME_HEADER_WIRE_SIZE) {
        return 0;
    }
    uint8_t* p = (uint8_t*)out;
    memset(p, 0, NP_FRAME_HEADER_WIRE_SIZE);
    np_put32(p + 0, header->magic);
    np_put16(p + 4, header->version);
    np_put16(p + 6, header->kind);
    np_put64(p + 8, header->network);
    np_put64(p + 16, header->epoch);
    np_put64(p + 24, header->pulse);
    np_put16(p + 32, header->lane);
    np_put16(p + 34, header->flags);
    np_put32(p + 36, header->payload_size);
    np_put64(p + 40, header->digest_low);
    np_put64(p + 48, header->digest_high);
    return (int)NP_FRAME_HEADER_WIRE_SIZE;
}

int np_frame_decode_header(const void* data, uint32_t size, np_frame_header* out_header) {
    if (data == 0 || out_header == 0 || size < NP_FRAME_HEADER_WIRE_SIZE) {
        return 0;
    }
    const uint8_t* p = (const uint8_t*)data;
    out_header->magic = np_get32(p + 0);
    out_header->version = np_get16(p + 4);
    out_header->kind = np_get16(p + 6);
    out_header->network = np_get64(p + 8);
    out_header->epoch = np_get64(p + 16);
    out_header->pulse = np_get64(p + 24);
    out_header->lane = np_get16(p + 32);
    out_header->flags = np_get16(p + 34);
    out_header->payload_size = np_get32(p + 36);
    out_header->digest_low = np_get64(p + 40);
    out_header->digest_high = np_get64(p + 48);
    return 1;
}

int np_frame_validate_header(const np_frame_header* header, uint32_t packet_size) {
    if (header == 0) {
        return 0;
    }
    if (header->magic != NP_FRAME_MAGIC || header->version != NP_FRAME_VERSION) {
        return 0;
    }
    if (packet_size < NP_FRAME_HEADER_WIRE_SIZE) {
        return 0;
    }
    const uint32_t available = packet_size - NP_FRAME_HEADER_WIRE_SIZE;
    return header->payload_size <= available ? 1 : 0;
}
