/*
 * tx_arm — transmit gate (interlock removed 2026-12-01, the owner's call).
 *
 * Poseidon is operated as professional RF gear: the transmitting
 * features are always available, with no SAFE/ARMED arming step in front
 * of them. The global arm interlock that used to gate deauth, jammers,
 * beacon spam, BLE spam/flood, sub-GHz/nRF24 TX and the C5 TX commands
 * has been removed, along with its status-bar badge and the Settings
 * toggle.
 *
 * These three functions are retained as always-allow shims so the
 * existing transmit call sites keep compiling unchanged; they no longer
 * block anything. A later pass (PSPE, against a real build) may remove
 * the call sites outright.
 *
 * The project's hard rule is unchanged: AUTHORIZED USE ONLY — hardware
 * and networks the owner owns or has written permission to test (see
 * README / AGENTS.md).
 */
#pragma once

#include <Arduino.h>

/* Always true now. Retained for call-site compatibility. */
bool tx_armed(void);

/* No-op now (there is no arm state to set). Retained for compatibility. */
void tx_arm_set(bool on);

/* Transmit gate. Always returns true now — transmitting features are
 * always available. Retained so existing callers compile unchanged. */
bool tx_arm_require(void);
