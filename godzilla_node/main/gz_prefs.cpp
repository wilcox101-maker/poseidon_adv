/*
 * gz_prefs.cpp — binds gz_prefs_core.h to NVS via Arduino Preferences.
 * Firmware-only; the logic is host-tested in test/test_godzilla_prefs.
 *
 * Every call opens GZ_PREFS_NS, does one operation, and closes it again, so
 * nothing stays allocated between calls (internal RAM is tight on GODZILLA).
 */
#include "gz_prefs.h"
#include "gz_prefs_core.h"

#include <Preferences.h>

static int nvs_get_u8(void *, const char *key, uint8_t *out)
{
    Preferences p;
    /* A read-only open fails with NOT_FOUND until the namespace is first
     * written: that is "never seen", not an error. */
    if (!p.begin(GZ_PREFS_NS, /*readOnly=*/true)) return 0;
    int r = 0;
    if (p.isKey(key)) { *out = p.getUChar(key, 0); r = 1; }
    p.end();
    return r;
}

static bool nvs_put_u8(void *, const char *key, uint8_t v)
{
    Preferences p;
    if (!p.begin(GZ_PREFS_NS, /*readOnly=*/false)) return false;
    bool ok = p.putUChar(key, v) == 1;
    p.end();
    return ok;
}

static bool nvs_erase(void *, const char *key)
{
    Preferences p;
    if (!p.begin(GZ_PREFS_NS, /*readOnly=*/false)) return false;
    bool ok = !p.isKey(key) || p.remove(key);
    p.end();
    return ok;
}

static bool nvs_erase_all(void *)
{
    Preferences p;
    if (!p.begin(GZ_PREFS_NS, /*readOnly=*/false)) return false;
    bool ok = p.clear();
    p.end();
    return ok;
}

static const gz_prefs_backend_t s_nvs = { nvs_get_u8, nvs_put_u8, nvs_erase, nvs_erase_all, nullptr };

extern "C" bool gz_prefs_get_seen(const char *key)   { return gz_prefs_core_get_seen(&s_nvs, key); }
extern "C" bool gz_prefs_set_seen(const char *key)   { return gz_prefs_core_set_seen(&s_nvs, key); }
extern "C" bool gz_prefs_clear_seen(const char *key) { return gz_prefs_core_clear_seen(&s_nvs, key); }
extern "C" bool gz_prefs_clear_all_seen(void)        { return gz_prefs_core_clear_all(&s_nvs); }
