#ifndef UTILS_SHA1_H_
#define UTILS_SHA1_H_

#include "stdio.h"
#include "stdint.h"
#include "stdlib.h"
#include "string.h"

typedef struct {
    uint32_t total[2];
    uint32_t state[5];
    unsigned char buffer[64];
} iot_sha1_context;

void utils_sha1_init(iot_sha1_context *ctx);

void utils_sha1_free(iot_sha1_context *ctx);

void utils_sha1_clone(iot_sha1_context *dst,
                      const iot_sha1_context *src);

void utils_sha1_starts(iot_sha1_context *ctx);

void utils_sha1_update(iot_sha1_context *ctx, const unsigned char *input, size_t ilen);

void utils_sha1_finish(iot_sha1_context *ctx, unsigned char output[20]);

void utils_sha1_process(iot_sha1_context *ctx, const unsigned char data[64]);

void utils_sha1(const unsigned char *input, size_t ilen, unsigned char output[20]);

#endif
