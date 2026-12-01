#pragma once
/*
 * ir_db — Flipper-Zero .ir file library support (roadmap A2).
 *
 * Reads Flipper-IRDB `.ir` files from SD_IR_DB_DIR (/poseidon/ir) and
 * transmits named signals through the shared IR LED (ir_clone.cpp's
 * blast_raw). The directory tree is manufacturer-folders → remote `.ir`
 * files → named signals, mirroring the public Flipper-IRDB layout.
 *
 * Division of labour: these are the PSPE hooks; PUIE builds the browser
 * UI on top of them. All list_* calls are passive and SD-streamed/paged
 * (nothing resident) so browsing is always available. ir_db_send() is the
 * only transmitter and is TX-arm gated (see note in ir_db.cpp) — it
 * refuses while the master switch is SAFE.
 *
 * Signal coverage: RAW signals transmit exactly (any frequency). Parsed
 * signals support NEC, NECext, Samsung32 and SIRC (Sony 12-bit); other
 * parsed protocols return IR_DB_SEND_UNSUPPORTED so the UI can say so.
 */
#include <stdint.h>
#include <stddef.h>

typedef struct {
    char name[48];   /* basename of a sub-folder or a *.ir file */
    bool is_dir;     /* true = folder, false = .ir file          */
} ir_db_entry_t;

typedef struct {
    char name[40];   /* a signal's `name:` within a .ir file     */
} ir_db_key_t;

/* ir_db_send() result codes. */
enum {
    IR_DB_SEND_OK          = 0,
    IR_DB_SEND_SAFE        = 1,  /* reserved; no longer emitted (#160)  */
    IR_DB_SEND_NOFILE      = 2,  /* SD absent / path missing / bad path */
    IR_DB_SEND_NOKEY       = 3,  /* signal name not found in the file   */
    IR_DB_SEND_UNSUPPORTED = 4,  /* parsed protocol not implemented     */
    IR_DB_SEND_BADSIG      = 5,  /* malformed signal block              */
};

/* List sub-folders and *.ir files directly under `rel` (relative to
 * SD_IR_DB_DIR; "" or nullptr = the root). Fills up to `max` entries
 * starting at `offset` (paged). Returns the number written; 0 if no SD,
 * no dir, or nothing past `offset`. Passive — never gated. */
int ir_db_list_dir(const char *rel, ir_db_entry_t *out, int max, int offset);

/* List the signal names (`name:` fields) in the .ir file at `rel_path`
 * (relative to SD_IR_DB_DIR). Paged via `offset`. Returns the number
 * written. Passive — never gated. */
int ir_db_list_keys(const char *rel_path, ir_db_key_t *out, int max, int offset);

/* Transmit signal `key` from the .ir file at `rel_path` (relative to
 * SD_IR_DB_DIR). Ungated (Authorized use only still binds). Returns
 * IR_DB_SEND_OK or an error code above. */
int ir_db_send(const char *rel_path, const char *key);
