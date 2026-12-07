/* Minimal host esp_heap_caps.h shim for the render harness (gz_ui_alert.cpp
 * includes it for a diagnostic print that is compiled out). Not firmware. */
#pragma once
#include <stddef.h>
#define MALLOC_CAP_INTERNAL 0
static inline size_t heap_caps_get_free_size(unsigned) { return 0; }
