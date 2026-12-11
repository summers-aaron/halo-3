// Single source of truth for the current PC release version and its launch MOTD popup card.
// Shown once per version on interactive main-menu launch (set HALO3_SHOW_UPDATE_TOAST=1 to preview again,
// or 0 to suppress).
#pragma once

#define PORT_RELEASE_VERSION "v0.11.3"
#define PORT_RELEASE_MOTD_HEADER "HALO 3 UPDATED"
#define PORT_RELEASE_MOTD_SUBTITLE "TITLE UPDATE " PORT_RELEASE_VERSION

typedef struct {
    const char *heading;
    const char *detail;
} port_release_note_item;

static const port_release_note_item k_port_release_notes[] = {
    { "Pre-Release Channel",
      "Opt into preview builds anytime from the launcher version menu or Android settings." },
    { "High-Res Graphics Fixes",
      "Fixed bloom, depth of field, and sniper scope outlines at higher resolutions." },
    { "High-FPS Exposure & Bloom",
      "Locked bloom and color transitions to retail timing at high frame rates." },
};
