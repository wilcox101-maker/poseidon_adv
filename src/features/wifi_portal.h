#pragma once
/*
 * wifi_portal — public surface for the evil captive portal.
 *
 * feat_wifi_portal() is the menu entry. It is already TX-arm gated via
 * TX_ACTIONS[] in menu.cpp — bringing the portal up (serving) is an ARMED
 * action, so everything below inherits that gate; selection is passive.
 *
 * A1 (custom-HTML-from-SD) hooks, for PUIE's picker:
 *   portal_list_templates() enumerates operator HTML dropped into
 *   SD_PORTALS_DIR (/poseidon/portals), paged via `offset` so the UI never
 *   holds the directory resident.
 *   portal_set_active(path) selects an SD file to serve on the next run;
 *   pass nullptr/"" to revert to the built-in templates. The HTML is
 *   streamed from SD at serve time (bounded, never held in RAM), so file
 *   size does not touch the FN8 host's 512 KB SRAM ceiling.
 */
#include <stdint.h>

void feat_wifi_portal(void);

typedef struct {
    char name[32];   /* basename, e.g. "mycorp.html" */
    char path[72];   /* full SD path, for portal_set_active() */
} portal_sd_entry_t;

/* Enumerate *.html / *.htm under SD_PORTALS_DIR. Fills up to `max` entries
 * starting at `offset` (virtualized/paged lists). Returns the number
 * written; 0 if no SD, no dir, or nothing past `offset`. */
int  portal_list_templates(portal_sd_entry_t *out, int max, int offset);

/* Select an SD HTML file as the active portal page for the next run.
 * nullptr/"" reverts to the built-in template set. Returns false if the
 * path cannot be opened (SD absent / missing / not a regular file). */
bool portal_set_active(const char *sd_path);
