#pragma once
/*
 * term_session — interactive outbound terminal client (roadmap B1).
 *
 * A line/byte-oriented client session over the joined Wi-Fi STA, for
 * PUIE's terminal screen. Telnet ships first (this module); the SSH
 * variant reuses the same API once the crypto-footprint spike clears.
 *
 * Division of labour: PSPE owns the transport (connect / send / drain +
 * Telnet IAC handling). PUIE owns the screen and the scrollback — which
 * per the B1 brief is a RAM-only bounded ring, never spooled to SD, and
 * session credentials are never logged. This transport keeps no history
 * of its own; term_poll_rx() hands the UI only the bytes since the last
 * poll, so nothing accumulates here.
 *
 * Not an RF transmitter — no tx_arm gate (a legitimate network client).
 * Requires a joined STA (the SaltyJack / Network path); term_connect()
 * returns TERM_ERR_WIFI if not connected.
 */
#include <stdint.h>

enum {
    TERM_OK          = 0,
    TERM_ERR_WIFI    = 1,  /* no joined STA */
    TERM_ERR_CONNECT = 2,  /* TCP connect failed / timed out */
    TERM_ERR_STATE   = 3,  /* bad arguments */
};

/* Open a session to host:port. Blocking with an ~8 s timeout (called from
 * the UI on a user action). Returns TERM_OK or a TERM_ERR_* code. */
int  term_connect(const char *host, uint16_t port);

/* True while the socket is open and connected. */
bool term_connected(void);

/* Drain newly-arrived bytes into buf (up to cap), with Telnet IAC option
 * negotiation handled/stripped so the caller sees clean text. Returns the
 * byte count (0 if none waiting), or -1 if the peer has closed. Call from
 * loopTask each frame; non-blocking. */
int  term_poll_rx(char *buf, int cap);

/* Send a line (CRLF appended) or raw bytes. False if not connected. */
bool term_send_line(const char *line);
bool term_send_bytes(const char *data, int len);

/* Close the session. Safe to call when already closed. */
void term_close(void);
