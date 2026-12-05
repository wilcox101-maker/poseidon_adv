/* Minimal host Arduino.h shim — only what the GODZILLA UI modules use when
 * compiled for the render harness (millis + a no-op Serial). Not firmware. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static inline unsigned long millis(void) { return 134000UL; }
static inline unsigned long micros(void) { return 134000000UL; }
static inline void delay(unsigned long) {}
static inline void delayMicroseconds(unsigned int) {}

struct HostSerial {
    template <class... A> void printf(const char *, A...) {}
    template <class T> void print(T) {}
    template <class T> void println(T) {}
    void println() {}
    void begin(unsigned long) {}
};
static HostSerial Serial;
