#ifndef CHECKSUM_H
#define CHECKSUM_H
#include <stdint.h>

#define MAX_CHECKSUM_LEN 64 * 1024 // 64 KB

uint32_t compute_checksum(char* buffer, size_t len);

#endif