/*
 * tx_arm — transmit gate shims. See tx_arm.h.
 *
 * The SAFE/ARMED interlock was removed 2026-12-01 (the owner's call): the
 * transmitting features are always available. These remain only so the
 * existing call sites compile unchanged.
 */
#include "tx_arm.h"

bool tx_armed(void)
{
    return true;
}

void tx_arm_set(bool on)
{
    (void)on;
}

bool tx_arm_require(void)
{
    return true;
}
