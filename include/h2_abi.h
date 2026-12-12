#ifndef H2_ABI_H
#define H2_ABI_H

#include <stdint.h>

/* Byte offsets of the service-table pointers in the V3.20 BDA entry prefix. */
typedef enum {
    H2_SERVICE_GUI = 0x04,
    H2_SERVICE_FILES = 0x08,
    H2_SERVICE_MEDIA = 0x0c,
    H2_SERVICE_HEAP = 0x10,
    H2_SERVICE_KERNEL = 0x18,
    H2_SERVICE_DISPLAY = 0x28,
    H2_SERVICE_INPUT = 0x2c,
    H2_SERVICE_OS2 = 0x34,
} H2Service;

/* Returns a routine's address by byte offset, or 0 for an absent or invalid slot.
 * Call from h2_main or a GUI callback, with the routine's exact o32 signature.
 */
uintptr_t h2_service_entry(H2Service service, unsigned offset);

#endif
