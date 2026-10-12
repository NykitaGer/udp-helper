#include "checksum.h"
#include "../protocols/udp.h"

uint32_t compute_checksum(char* buffer, size_t len) {
    if (len > MAX_CHECKSUM_LEN) {
        printf("Length to compute checksum is bigger than %d\n", MAX_CHECKSUM_LEN);
        len = MAX_CHECKSUM_LEN;
    }

    uint32_t checksum = 0;
    for (size_t i = 0; i < len; i++) {
        checksum += (uint32_t)buffer[i];
    }
    checksum |= ((uint16_t)len) << 16;
    return checksum;
}