/*
 * gz_prefs_core.h — pure logic behind gz_prefs.h, host-tested in
 * test/test_godzilla_prefs. The storage is a small backend of callbacks, so
 * the firmware binds it to NVS (gz_prefs.cpp) and the test binds a fake.
 * No allocation here.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gz_prefs.h"   /* GZ_PREFS_KEY_MAX */

typedef struct {
    /* 1 = key found (*out set), 0 = key absent, -1 = storage error */
    int  (*get_u8)(void *ctx, const char *key, uint8_t *out);
    bool (*put_u8)(void *ctx, const char *key, uint8_t v);
    /* Removing an absent key must report success. */
    bool (*erase)(void *ctx, const char *key);
    bool (*erase_all)(void *ctx);
    void *ctx;
} gz_prefs_backend_t;

/* NVS key rule: 1..GZ_PREFS_KEY_MAX printable ASCII chars. */
static inline bool gz_prefs_key_valid(const char *key)
{
    if (!key) return false;
    size_t n = 0;
    for (; key[n]; n++) {
        if (n >= GZ_PREFS_KEY_MAX) return false;
        unsigned char c = (unsigned char)key[n];
        if (c < 0x21 || c > 0x7E) return false;
    }
    return n > 0;
}

static inline bool gz_prefs_core_get_seen(const gz_prefs_backend_t *b, const char *key)
{
    if (!b || !gz_prefs_key_valid(key)) return false;
    uint8_t v = 0;
    return b->get_u8(b->ctx, key, &v) == 1 && v != 0;
}

static inline bool gz_prefs_core_set_seen(const gz_prefs_backend_t *b, const char *key)
{
    if (!b || !gz_prefs_key_valid(key)) return false;
    uint8_t v = 0;
    if (b->get_u8(b->ctx, key, &v) == 1 && v != 0) return true;  /* no flash wear */
    return b->put_u8(b->ctx, key, 1);
}

static inline bool gz_prefs_core_clear_seen(const gz_prefs_backend_t *b, const char *key)
{
    if (!b || !gz_prefs_key_valid(key)) return false;
    return b->erase(b->ctx, key);
}

static inline bool gz_prefs_core_clear_all(const gz_prefs_backend_t *b)
{
    return b && b->erase_all(b->ctx);
}
