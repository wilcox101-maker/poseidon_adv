/*
 * gz_prefs.h — tiny persisted "seen" flags for GODZILLA UI (first-run help
 * cards, one-time tips). PSPE owns this API; PUIE codes against it.
 *
 * Each flag is one byte in NVS namespace GZ_PREFS_NS ("gzseen"), one key per
 * flag. A flag that was never set reads as not seen. Keys are NVS keys: 1..15
 * printable ASCII chars (GZ_PREFS_KEY_MAX); an invalid key reads as not seen
 * and is never written.
 *
 * RAM: no persistent handle and no cache. Each call opens the namespace, does
 * one read or write, and closes it (a few dozen bytes, freed at once). Call
 * gz_prefs_get_seen() once when a screen is built, not every frame.
 * gz_prefs_set_seen() skips the flash write when the flag is already set.
 *
 * Use:
 *     if (!gz_prefs_get_seen(GZ_SEEN_GESTURE_HELP)) {
 *         show_card();                              // ...on dismiss:
 *         gz_prefs_set_seen(GZ_SEEN_GESTURE_HELP);
 *     }
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GZ_PREFS_NS       "gzseen"   /* own NVS namespace, separate from gzui */
#define GZ_PREFS_KEY_MAX  15         /* NVS key limit, excluding the NUL */

/* Well-known keys. Add new ones here so they stay unique and <= 15 chars. */
#define GZ_SEEN_GESTURE_HELP "gesture_help"  /* first-run gesture help card */

/* True if `key` was marked seen. False if never set, invalid key, or NVS error. */
bool gz_prefs_get_seen(const char *key);

/* Mark `key` seen. True if it is now persisted (or already was). */
bool gz_prefs_set_seen(const char *key);

/* Forget `key` (e.g. a "show help again" option). True if it is now unset. */
bool gz_prefs_clear_seen(const char *key);

/* Forget every seen flag in GZ_PREFS_NS. True on success. */
bool gz_prefs_clear_all_seen(void);

#ifdef __cplusplus
}
#endif
