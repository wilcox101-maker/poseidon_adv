/*
 * term_session — Telnet client transport for the B1 terminal. See the
 * header. SSH will layer onto the same API after the footprint spike.
 */
#include "app.h"
#include "term_session.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <string.h>

static WiFiClient s_cli;
static bool       s_open = false;

/* Telnet IAC negotiation state, carried across poll calls so a sequence
 * split over two reads still parses. 0 = normal, 1 = after IAC,
 * 2 = after IAC+(WILL/WONT/DO/DONT), awaiting the option byte. */
static uint8_t s_iac = 0;
static uint8_t s_iac_cmd = 0;

#define T_IAC  0xFF
#define T_WILL 251
#define T_WONT 252
#define T_DO   253
#define T_DONT 254

int term_connect(const char *host, uint16_t port)
{
    if (!host || !host[0] || port == 0) return TERM_ERR_STATE;
    if (WiFi.status() != WL_CONNECTED)  return TERM_ERR_WIFI;
    term_close();
    s_iac = 0; s_iac_cmd = 0;
    /* Blocking connect, bounded timeout (UI action context). */
    if (!s_cli.connect(host, port, 8000)) return TERM_ERR_CONNECT;
    s_open = true;
    return TERM_OK;
}

bool term_connected(void) { return s_open && s_cli.connected(); }

bool term_send_bytes(const char *data, int len)
{
    if (!term_connected() || !data || len <= 0) return false;
    return s_cli.write((const uint8_t *)data, (size_t)len) == (size_t)len;
}

bool term_send_line(const char *line)
{
    if (!term_connected()) return false;
    if (line && line[0]) s_cli.write((const uint8_t *)line, strlen(line));
    return s_cli.write((const uint8_t *)"\r\n", 2) == 2;
}

/* Refuse any option the server offers — keeps the byte stream clean
 * without implementing Telnet options. DO x -> WONT x ; WILL x -> DONT x.
 * (WONT/WONT and DONT from the server need no reply.) */
static void iac_refuse(uint8_t cmd, uint8_t opt)
{
    uint8_t resp[3] = { T_IAC, 0, opt };
    if      (cmd == T_DO)   resp[1] = T_WONT;
    else if (cmd == T_WILL) resp[1] = T_DONT;
    else return;
    s_cli.write(resp, 3);
}

int term_poll_rx(char *buf, int cap)
{
    if (!s_open) return -1;
    if (!s_cli.connected() && !s_cli.available()) { term_close(); return -1; }
    if (!buf || cap <= 0) return 0;

    int n = 0;
    while (n < cap && s_cli.available()) {
        int ci = s_cli.read();
        if (ci < 0) break;
        uint8_t c = (uint8_t)ci;
        switch (s_iac) {
        case 0:
            if (c == T_IAC) s_iac = 1;
            else buf[n++] = (char)c;
            break;
        case 1:
            if (c == T_IAC) { buf[n++] = (char)T_IAC; s_iac = 0; }   /* escaped 0xFF */
            else if (c == T_WILL || c == T_WONT || c == T_DO || c == T_DONT) {
                s_iac_cmd = c; s_iac = 2;
            } else {
                s_iac = 0;                                           /* other 2-byte cmd */
            }
            break;
        default: /* case 2: option byte */
            iac_refuse(s_iac_cmd, c);
            s_iac = 0;
            break;
        }
    }
    return n;
}

void term_close(void)
{
    if (s_open) { s_cli.stop(); s_open = false; }
}
