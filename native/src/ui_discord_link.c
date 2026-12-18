// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 anarqz and contributors. Part of SpaceAnimalsMP: https://github.com/InfinityMP/SpaceAnimalsMP
// Free software under the GNU AGPL v3 or later (LICENSE) with NobodyPlaysLonelyNow's additional terms
// (npln/ADDITIONAL-TERMS.md). Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow
// DISCORD_REQUIRED: the Identity Provider plays only gamertags tied to a Discord account, which the player ties in the
// Infinity Discord server (#my-account: /link gamertag PIN). When a sign-in, a token or a seat comes back with it
// (online_core_on_discord_required: the account's worker, the friends service, seat.c), a popup says where to go:
// heading, text, the 24-hour rule, Join the Discord server, Not now. At most once every 5 minutes, since the friends
// service tries a refused sign-in again every minute. Without popups, a question; without the ui extension, a notice.
// The error lines of Friends say the short text (kDiscordLinkShort).
//
// The invitation is SpaceAnimalsMP's own (features_discord): it opens the Infinity server, where #my-account is.
// "Infinity", "Discord" and "#my-account" are names: never translated.
#include "ui_online.h"

#include "sfmp.h"
#include "ui_text.h"

#include "online/core.h"
#include "plat.h"

#include <string.h>

#define PAGE "discord-link"
enum { EVERY_MS = 5 * 60 * 1000 };

static const SfmpText kTitle = {K("sfmp.discord_link.title", "Link your Discord account")};
static const SfmpText kHeading = {K("sfmp.discord_link.heading", "Your gamertag needs a Discord account")};
static const SfmpText kText = {K("sfmp.discord_link.text", "To play online, link your gamertag to your Discord account. Join the "
                                                           "Infinity Discord server, open the #my-account channel and link your "
                                                           "gamertag there with its PIN. Then go online again.")};
static const SfmpText kExpiry = {K("sfmp.discord_link.expiry", "A gamertag that stays unlinked for 24 hours is deleted.")};
static const SfmpText kJoin = {K("sfmp.discord_link.join", "Join the Discord server")};
const SfmpText kDiscordLinkShort = {K("sfmp.discord_link.short", "Link your gamertag to your Discord account first: in the Infinity "
                                                                 "Discord server, open the #my-account channel.")};

static int32_t g_page;        // the popup's page is registered
static uint64_t g_shown_at;   // plat_ms() of the last time it was shown (0: never)
static PlatLock g_lock = PLAT_LOCK_INIT;

static void close_popup(void) {
    const SarUiApi *ui = ui_api();
    if (ui && SAR_UI_HAS(ui, SarUiApi, popup) && ui->popup) ui->popup(ui->ctx, NULL);
}

static void build(const SarUiBuilder *b, void *user) {
    (void)user;
    const char *url = features_discord();
    b->section(b, sfmp_tr(b, kHeading.key, kHeading.en));
    b->text(b, SAR_UI_TONE_NORMAL, sfmp_tr(b, kText.key, kText.en));
    b->text(b, SAR_UI_TONE_WARN, sfmp_tr(b, kExpiry.key, kExpiry.en));
    if (url[0] && b->button(b, "discord_link.join", sfmp_tr(b, kJoin.key, kJoin.en), SAR_UI_BUTTON_PRIMARY)) {
        ui_open_url(url);
        close_popup();
    }
    if (b->button(b, "discord_link.later", T(K("sfmp.welcome.later", "Not now")), SAR_UI_BUTTON_NORMAL)) close_popup();
    if (url[0]) b->text(b, SAR_UI_TONE_DIM, !strncmp(url, "https://", 8) ? url + 8 : url);
}

static void answered(void *user, const char *id, int32_t answer) {
    (void)user, (void)id;
    if (answer == 0 && features_discord()[0]) ui_open_url(features_discord());
}

// Worded when it is shown: in the menu language of that moment. Any thread.
static void show(void) {
    const SarUiApi *ui = ui_api();
    if (ui && plat_load(&g_page) && ui->popup(ui->ctx, PAGE)) return;
    if (ui && SAR_UI_HAS(ui, SarUiApi, ask) && ui->ask) {
        const char *const answers[] = {sfmp_tr(NULL, kJoin.key, kJoin.en)};
        SarUiAsk q = {.size = sizeof q, .style = SAR_UI_BUTTON_PRIMARY, .id = "discord_link", .title = sfmp_tr(NULL, kTitle.key, kTitle.en),
                      .text = sfmp_tr(NULL, kText.key, kText.en), .answers = answers, .n_answers = features_discord()[0] ? 1 : 0,
                      .answer = answered};
        if (ui->ask(ui->ctx, &q)) return;
    }
    sfmp_notice(12, kDiscordLinkShort.key, kDiscordLinkShort.en, NULL);
}

// online_core_on_discord_required: the thread that got the answer, no lock of the core held.
void ui_discord_link_required(void) {
    uint64_t now = plat_ms();
    int due;
    plat_lock(&g_lock);
    due = !g_shown_at || now - g_shown_at >= EVERY_MS;
    if (due) g_shown_at = now;
    plat_unlock(&g_lock);
    sfmp_log("account: the gamertag is not linked to a Discord account (DISCORD_REQUIRED)%s", due ? "" : "; said lately");
    if (due) show();
}

void ui_discord_link_closed(void) { plat_store(&g_page, 0); }

int ui_discord_link_register(const SarUiApi *ui) {
    plat_store(&g_page, 0);
    if (!SAR_UI_HAS(ui, SarUiApi, popup) || !ui->popup) return 0;
    SarUiPage page = {.size = sizeof page, .layout = SAR_UI_LAYOUT_CONTENT, .id = PAGE, .title = kTitle.en, .build = build,
                      .title_key = kTitle.key, .present = SAR_UI_PRESENT_POPUP};
    plat_store(&g_page, ui->page(ui->ctx, &page) != 0);
    return plat_load(&g_page);
}

#ifdef SFMP_TESTING
void ui_discord_link_reset(void) {
    plat_lock(&g_lock);
    g_shown_at = 0;
    plat_unlock(&g_lock);
}
#endif
