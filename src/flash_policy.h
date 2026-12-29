#ifndef RAMBLE_FLASH_POLICY_H
#define RAMBLE_FLASH_POLICY_H
#include <stdint.h>

/* A failed read returns 0. No capacity-only or vendor-only matches. */
static inline int ramble_flash_known(uint32_t jedec) {
    return jedec == 0x856014u || jedec == 0xb36014u;
}
#endif
