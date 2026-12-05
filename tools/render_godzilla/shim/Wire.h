/* Minimal host Wire shim for the render harness. requestFrom/read return a
 * valid PCF85063 time block (Sat 2026-12-05 10:09:42, OS flag clear) so the
 * watch's RTC read succeeds and the face shows a healthy set time. Never
 * touches hardware. */
#pragma once
#include <stdint.h>
#include <stddef.h>
struct HostWire {
    int ridx = 0;
    void begin() {} void begin(int,int) {}
    void beginTransmission(int) {} void beginTransmission(uint8_t) {}
    size_t write(uint8_t) { return 1; }
    int endTransmission() { return 0; } int endTransmission(bool) { return 0; }
    int requestFrom(int,int) { ridx = 0; return 7; }
    int requestFrom(uint8_t,uint8_t) { ridx = 0; return 7; }
    int read() {
        static const uint8_t b[7] = {0x42,0x09,0x10,0x05,0x06,0x12,0x26}; /* s,m,h,day,wd,mon,yr BCD */
        return ridx < 7 ? b[ridx++] : 0;
    }
    int available() { return 0; }
};
static HostWire Wire;
