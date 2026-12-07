/*
 * gz_ui_help.h — first-run gesture help card (nav redesign §3, LVGL 9). Called
 * only from the UI task in gz_ui.cpp, like every LVGL surface.
 *
 * A card on the top layer, above the nav chrome, naming the gesture set. Built
 * hidden; gz_ui.cpp shows it at boot when the persisted ui_flags lack
 * GZ_UI_FLAG_HELP_SEEN. Layout, line table and the show / mark-seen rules are
 * the pure, host-tested gz_help.h; this file only draws and reports input.
 *
 * Input: while shown, a full-screen scrim takes every touch so nothing reaches
 * the chrome or the screen beneath. A tap on the "GOT IT" button reports `ok`;
 * a tap anywhere else reports `scrim_tap` (gz_ui.cpp hands it to the priority
 * alert first, the overlay being non-clickable); a swipe is swallowed.
 */
#pragma once

#include <stdbool.h>

typedef struct {
    void (*ok)(void);          /* "GOT IT" tapped: dismiss + persist        */
    void (*scrim_tap)(void);   /* tapped off the button: card stays up      */
} gz_ui_help_cb_t;

/* Build the (hidden) card on the top layer. `has_watch` adds the watch-face
 * swipe-up line. Call once, after the chrome, so the card sits above it. */
void gz_ui_help_build(bool has_watch, const gz_ui_help_cb_t *cb);

/* Show / hide the card. */
void gz_ui_help_show(bool on);

/* True while the card is showing. */
bool gz_ui_help_active(void);
