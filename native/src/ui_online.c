// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 anarqz and contributors. Part of SpaceAnimalsMP: https://github.com/InfinityMP/SpaceAnimalsMP
// Free software under the GNU AGPL v3 or later (LICENSE) with NobodyPlaysLonelyNow's additional terms
// (npln/ADDITIONAL-TERMS.md). Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow
// Where the player's setup stands, for the sidebar, the friends shortcut and the game's sign-in (online.c). The pages
// that set it up are NPLN's shared Account page (ui_account.c), as in MKWRecompMP: the mod's own setup, Connection,
// Servers and Profile pages are gone with it.
#include "ui_online.h"

#include "sfmp.h"

#include "online/core.h"
#include "seatapi.h"

static int has_account(const OnlineSnapshot *s) { return seatapi_name_ok(s->name) && s->has_pin; }

// The first step that is not settled. A gamertag just registered stays on its step until the player has its PIN.
int ui_online_step(void) {
    OnlineSnapshot s;
    online_core_snapshot(&s);
    if (!s.running || !s.account_read) return UI_STEP_UNKNOWN;
    if (!s.server[0]) return UI_STEP_SERVER;   // the page takes the nearest official server (the provider's directory)
    if (!has_account(&s) || s.acct.pin_new) return UI_STEP_ACCOUNT;
    return s.consent ? UI_STEP_DONE : UI_STEP_PRIVACY;
}
