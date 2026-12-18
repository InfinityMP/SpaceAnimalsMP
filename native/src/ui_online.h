// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 anarqz and contributors. Part of SpaceAnimalsMP: https://github.com/InfinityMP/SpaceAnimalsMP
// Free software under the GNU AGPL v3 or later (LICENSE) with NobodyPlaysLonelyNow's additional terms
// (npln/ADDITIONAL-TERMS.md). Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow
// The ONLINE tab's parts: ui.c registers the tab, its page and the sidebar; ui_account.c has Account (NPLN's shared
// Account page), ui_online.c where the setup stands; ui_friends.c the friends drawer.
#ifndef SFMP_UI_ONLINE_H
#define SFMP_UI_ONLINE_H

#include "sar_ui.h"

// ---- ui.c
const SarUiApi *ui_api(void);            // the runtime's table while the mod's UI is open, else NULL
int ui_open(const char *page);           // a page of the mod's over the tab (NULL: back to what was under it)
int ui_open_entry(const char *entry);    // the tab on one of its sidebar entries; 0: not here (open a page instead)
int ui_open_online(void);                // the ONLINE tab: the setup while something is missing, else Connection
enum { UI_SEEN_PAGES = 1, UI_SEEN_WELCOME };
void ui_shown(int page);                // a build of the mod's window ran: UI_SEEN_*
uint64_t ui_seen(int *page);            // plat_ms() of the last one, 0 never
int ui_welcome_show(void);              // the Discord welcome, when it was never shown; 1 it comes (any thread)
void ui_close(void);                    // the window the mod's pages are in over the game; nothing over an overlay the player opened
int ui_open_url(const char *url);        // an address in the player's browser
// 1: the runtime's toasts can be answered during play (SarUiToast.hold_button, dismiss_button). again: asked anew
// (another run of the mod, another table), else as it was found for this table.
int ui_toast_holds(const SarUiApi *ui, int again);
void ui_invalidate(void);                // what a page shows changed: built again; any thread
void ui_nav_sync(void);                  // the sidebar follows the setup's state and the friends' requests; any thread
void ui_nav_icons(void);                 // the sidebar's entries again, with the icons there are now; any thread

// ---- ui_welcome.c: the Discord welcome (a two-column popup, or a question on a runtime without popups)
int ui_welcome_register(const SarUiApi *ui);   // the popup's page; 1 registered (this runtime has popups)
void ui_welcome_closed(void);                  // the runtime closed the mod's UI
void ui_welcome_pictures(void);                // asks the worker for the logo (once); any thread
uint32_t ui_welcome_logo(void);                // the logo's texture, 0 while there is none
// The part (u0, v0, u1, v1) of a picture pw x ph that covers a box w x h without bending it.
void ui_welcome_cover(float w, float h, float pw, float ph, float uv[4]);

// ---- ui_online.c
// Where the setup stands: the first step that is not settled, DONE once the player is connected (a server, a gamertag
// on it, its privacy policy accepted), UNKNOWN until the settings were read.
enum { UI_STEP_UNKNOWN = -1, UI_STEP_SERVER, UI_STEP_ACCOUNT, UI_STEP_PRIVACY, UI_STEP_DONE };
int ui_online_step(void);

// ---- ui_account.c: Account, NPLN's shared Infinity Account page (Join with Discord, the official server, the rules)
void ui_account_build(const SarUiBuilder *b, void *user);   // the sidebar's Account entry
int ui_account_register(const SarUiApi *ui);                // the policy's drawer and the Infinity engine; 1 registered

// ---- ui_friends.c
#define UI_FRIENDS_PAGE "sfmp.friends"
int ui_friends_register(const SarUiApi *ui);                   // the drawer; 1 registered
void ui_friends_entry_build(const SarUiBuilder *b, void *user);   // Friends in the sidebar: who is around, and the drawer
int ui_friends_requests(void);                                 // friend requests waiting for the player: the badge
void ui_friends_changed(void);                                 // the friends service's view changed: the toasts
void ui_friends_reset(void);
uint32_t ui_friends_my_avatar(const char *name);               // the player's own Discord avatar (a build); 0: initials

// ---- ui_discord_link.c: DISCORD_REQUIRED, the popup that sends the player to #my-account in the Infinity Discord server
int ui_discord_link_register(const SarUiApi *ui);   // the popup's page; 1 registered
void ui_discord_link_closed(void);                  // the runtime closed the mod's UI

// ---- ui_avatar.c: friends' Discord avatars, loaded from Discord's CDN when the drawer shows them
uint32_t ui_avatar_texture(const char *url);   // a build: the picture's texture, 0 while there is none (initials)
void ui_avatar_closed(void);                   // the runtime closed the mod's UI
uint32_t ui_avatar_decode(const SarUiApi *ui, const uint8_t *bytes, size_t n);   // a small PNG as a texture, else 0

#endif
