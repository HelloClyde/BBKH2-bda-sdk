#include "h2_sdk.h"

const char *device_summary(void)
{
    return h2_firmware() == H2_V320_NAND ? "V3.20 NAND　480 × 272" : "V3.20 eMMC　480 × 272";
}
