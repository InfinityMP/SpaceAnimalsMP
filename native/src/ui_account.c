// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 anarqz and contributors. Part of SpaceAnimalsMP: https://github.com/InfinityMP/SpaceAnimalsMP
// Free software under the GNU AGPL v3 or later (LICENSE) with NobodyPlaysLonelyNow's additional terms
// (npln/ADDITIONAL-TERMS.md). Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow
// Account, the ONLINE tab's one entry for getting connected: NPLN's shared Infinity Account page (npln/mod-core
// infinity/inf_page.c), the one MKWRecompMP shows under Options > Account, drawn with SpaceAnimalsRecomp's builder.
//
// The page does the whole setup by itself, in the order a new player meets it:
//   - the server: the nearest official server of the directory (Beholder) is taken without asking (inf.c pick_server);
//     Advanced keeps the list and an address typed in;
//   - Join with Discord: the Identity Provider's sign-in in the browser, then a gamertag to choose (or the one the
//     Discord account already has), no PIN to type or keep;
//   - Our rules: one switch, "I'm 18 or older and accept the privacy policy", which sends the consent itself;
//   - ready: the game goes on. A sign-in that ONLINE BATTLE started is held while the page is over the game
//     (online.c) and goes on on its own once the player is ready, so the last step only closes the window.
// Signed in, it is the account's home: the gamertag, Discord, the server, the seat, the privacy policy, sign out,
// delete.
//
// ui.c registers the entry and the policy's drawer (ui_account_register); this file only maps InfUi onto SarUiBuilder.
#include "ui_online.h"

#include "sfmp.h"
#include "ui_text.h"

#include "infinity/inf.h"
#include "online/core.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define PAGE_POLICY "sfmp.account.policy"
#define DOC_POLICY "sfmp.account.policy"

static const SfmpText kPlay = {K("sfmp.account.play", "Take me to the game")};
static const SfmpText kPolicyTitle = {K("sfmp.account.policy", "Privacy policy")};

// ---- InfUi from SarUiBuilder (ctx is the builder)
#define B ((const SarUiBuilder *)ctx)

static void u_heading(void *ctx, const char *text) {
    if (SAR_UI_HAS(B, SarUiBuilder, heading) && B->heading) B->heading(B, text);
    else B->section(B, text);
}
static void u_section(void *ctx, const char *title) { B->section(B, title); }
static void u_text(void *ctx, int tone, const char *text) { B->text(B, (uint32_t)tone, text); }
static void u_busy(void *ctx, const char *text) { B->busy(B, text); }
static void u_spacer(void *ctx, float height) { B->spacer(B, height); }
static void u_disabled(void *ctx, int on) {
    if (B->disabled) B->disabled(B, on);
}
static int u_card(void *ctx, const char *id, const char *title, const char *text, int tone) {
    return B->card(B, id, title, text, NULL, (uint32_t)tone);
}
static int u_field(void *ctx, const char *id, const char *label, const char *hint, char *buf, int cap, int kind) {
    SarUiTextRule rule = {.size = sizeof rule};
    if (kind == INF_FIELD_NAME) rule.flags = SAR_INPUT_NAME, rule.min_chars = 3, rule.max_chars = 16;
    else if (kind == INF_FIELD_PIN) rule.flags = SAR_INPUT_DIGITS | SAR_INPUT_PASSWORD, rule.min_chars = 6, rule.max_chars = 6;
    if (SAR_UI_HAS(B, SarUiBuilder, row_text2) && B->row_text2) return B->row_text2(B, id, label, hint, buf, cap, &rule);
    return B->row_text(B, id, label, hint, buf, cap, rule.flags);
}
static int u_button(void *ctx, const char *id, const char *label, int style) {
    // DISCORD: the runtime has no colour of its own for a button, so the primary one; QUIET: it has no smaller button
    if (style == INF_BUTTON_DISCORD) style = INF_BUTTON_PRIMARY;
    else if (style != INF_BUTTON_PRIMARY && style != INF_BUTTON_DANGER) style = INF_BUTTON_NORMAL;
    return B->button(B, id, label, (uint32_t)style);
}
static int u_row(void *ctx, const char *id, const char *label, const char *value) {
    return B->row_action(B, id, label, value, NULL);
}
static int u_ask(void *ctx, const char *id, const char *title, const char *text, const char *yes, int style) {
    if (!SAR_UI_HAS(B, SarUiBuilder, ask) || !B->ask) return 1;   // a runtime without questions: the page's button was the yes
    const char *answers[1] = {yes};
    const int r = B->ask(B, id, title, text, answers, 1, (uint32_t)style);
    return r > 0 ? 1 : r;
}
static void u_list_begin(void *ctx, const char *id, const char *empty_text) { B->list_begin(B, id, empty_text); }
static int u_list_item_raw(void *ctx, const char *id, const char *title, const char *subtitle, const char *detail, int tone,
                           const char *const *actions, int n) {
    if (SAR_UI_HAS(B, SarUiBuilder, list_item2) && B->list_item2) {
        SarUiListItem it = {.size = sizeof it, .id = id, .title = title, .detail = detail, .subtitle = subtitle,
                            .tone = (uint32_t)tone, .actions = n ? actions : NULL, .n_actions = n};
        return B->list_item2(B, &it);
    }
    return B->list_item(B, id, title, detail, NULL, SAR_UI_BADGE_NONE, n ? actions : NULL, n);
}
// A pressed item with an action opens the runtime's action menu, which offers only the actions: the item's own choice
// ("Choose") goes first in it, so InfUi's 1 (the item) and 2 (its action) both stay reachable.
static int u_list_item(void *ctx, const char *id, const char *title, const char *subtitle, const char *detail, int tone,
                       const char *action) {
    const char *actions[2] = {sfmp_tr(B, K("sfmp.account.choose", "Choose")), action};
    const int got = u_list_item_raw(ctx, id, title, subtitle, detail, tone, action ? actions : NULL, action ? 2 : 0);
    return action && got >= 2 ? got - 1 : got;   // 2: Choose = the item; 3: the action
}
static void u_list_end(void *ctx) { B->list_end(B); }
static void u_steps(void *ctx, int step, int total, const char *text) {
    if (!SAR_UI_HAS(B, SarUiBuilder, progress) || !B->progress) {
        B->text(B, SAR_UI_TONE_DIM, text);
        return;
    }
    char of[32], n[16], t[16];
    sfmp_trf(B, of, sizeof of, K("sfmp.account.step_of", "{n} of {total}"), "n", sfmp_num(n, sizeof n, step), "total",
             sfmp_num(t, sizeof t, total), NULL);
    B->progress(B, text, total > 0 ? (float)step / (float)total : 0.0f, of, SAR_UI_TONE_NORMAL);
}
static int u_toggle(void *ctx, const char *id, const char *label, const char *caption, int *on) {
    return B->row_toggle(B, id, label, caption, on);
}
static void u_image(void *ctx, uint32_t texture, float width, float height) { B->image(B, texture, width, height); }
static uint32_t u_avatar(void *ctx, const char *url) {
    (void)ctx;
    return ui_avatar_texture(url);
}
static int u_copy(void *ctx, const char *text) {
    (void)ctx;
    const SarUiApi *ui = ui_api();
    return ui && SAR_UI_HAS(ui, SarUiApi, clipboard_set) && ui->clipboard_set && ui->clipboard_set(ui->ctx, text);
}
// "Take me to the game": the window over the game closes. A sign-in that ONLINE BATTLE held goes on by itself once
// the player is ready (online.c), so this is only the way out for a player who reads the last step.
static void u_play(void *ctx) {
    (void)ctx;
    ui_close();
}

// The privacy policy in the runtime's document area: handed over again when its rev changes (UI thread).
static uint32_t g_doc_rev;
static int g_doc_set;
static int has_documents(const SarUiBuilder *b) {
    const SarUiApi *ui = ui_api();
    return ui && SAR_UI_HAS(ui, SarUiApi, document_set) && ui->document_set && SAR_UI_HAS(b, SarUiBuilder, document) &&
           b->document;
}
static void u_document(void *ctx, const char *id, const char *text, unsigned len, uint32_t rev) {
    (void)id;
    const SarUiApi *ui = ui_api();
    if (!g_doc_set || rev != g_doc_rev) {
        g_doc_set = ui->document_set(ui->ctx, DOC_POLICY, text, len);
        g_doc_rev = rev;
    }
    if (g_doc_set) B->document(B, DOC_POLICY);
}
// InfUi.sidebar: the runtime's drawer (a panel from the right over the page) holding the policy as a document. The
// page asks for it in each build while it wants it open; the drawer's own build marks it seen, and three of the page's
// builds in a row with no drawer build between them mean the player closed it (Back, a click beside it). UI thread.
static struct {
    int open, page_builds;   // asked for; the page's builds since the drawer last built
    uint32_t rev;
    int doc;                 // the document is set for this rev
} g_sb;
static int g_policy_page;    // the drawer page is registered
static void build_policy(const SarUiBuilder *b, void *user) {
    (void)user;
    g_sb.page_builds = 0;
    ui_shown(UI_SEEN_PAGES);
    if (g_sb.doc && SAR_UI_HAS(b, SarUiBuilder, document) && b->document) b->document(b, DOC_POLICY);
    else b->busy(b, T(K("sfmp.account.policy_loading", "Reading the privacy policy...")));
}
static int u_sidebar(void *ctx, const char *id, const char *title, const char *text, unsigned len, uint32_t rev) {
    (void)ctx, (void)id, (void)title;
    const SarUiApi *ui = ui_api();
    if (text && (!g_sb.doc || rev != g_sb.rev)) {
        g_sb.doc = ui->document_set(ui->ctx, DOC_POLICY, text, len);
        g_sb.rev = rev;
    }
    if (!g_sb.open) {
        g_sb.open = 1, g_sb.page_builds = 0;
        ui_open(PAGE_POLICY);
        return 0;
    }
    if (++g_sb.page_builds >= 3) {   // the drawer stopped building: closed
        g_sb.open = 0;
        return 1;
    }
    return 0;
}

// What SpaceAnimalsMP keeps, and for whom: under the consent switch.
static void u_privacy_notes(const InfUi *ui) {
    const SarUiBuilder *b = ui->ctx;
    ui->text(ui->ctx, INF_TONE_NORMAL, T(K("sfmp.account.p1", "SpaceAnimalsMP's online play and friends are for adults: you must be 18 or older.")));
    ui->text(ui->ctx, INF_TONE_NORMAL,
             T(K("sfmp.account.p2", "The server keeps your gamertag, your friends and any report you file. Unused gamertags are deleted "
                                    "after a month; you can delete yours any time (ONLINE > Account).")));
    ui->text(ui->ctx, INF_TONE_DIM,
             T(K("sfmp.account.p3", "The mod keeps no history of your matches on this device: who is in your lobby is known only while "
                                    "you play.")));
}

// Inside the signed-in status list (after Server and Discord): the seat, its tone the dot (DIM: not in a room).
static void u_status(const InfUi *ui) {
    const SarUiBuilder *b = ui->ctx;
    if (b->host != SAR_UI_HOST_GAME) return;   // the start screen has no seat
    const char *line;
    int tone;
    switch (seat_status(NULL, 0, NULL, 0)) {
    case SEAT_SEATED:
        line = T(K("sfmp.account.seat_seated", "Seated: online play is ready")), tone = INF_TONE_OK;
        break;
    case SEAT_WAITING:
        line = T(K("sfmp.account.seat_waiting", "Taking a seat...")), tone = INF_TONE_WARN;
        break;
    case SEAT_REFUSED:
        line = T(K("sfmp.account.seat_refused", "The server refused this account")), tone = INF_TONE_ERROR;
        break;
    default:
        line = T(K("sfmp.account.seat_none", "No seat yet")), tone = INF_TONE_DIM;
    }
    ui->list_begin(ui->ctx, "mod.status", "");   // the page leaves the list to us (inf_ui.h status)
    ui->list_item(ui->ctx, "mod.seat", T(K("sfmp.account.seat", "Seat")), line, NULL, tone, NULL);
    ui->list_end(ui->ctx);
}
#undef B

// ---- About: the attribution line NobodyPlaysLonelyNow's license asks for (npln/ADDITIONAL-TERMS.md sections 1 and 3),
// on every state of the page, as written and untranslated, its link one press away; beside it the license and where
// SpaceAnimalsMP's source is.
#define NPLN_URL "https://github.com/InfinityMP/NobodyPlaysLonelyNow"
#define SFMP_SOURCE_URL "https://github.com/InfinityMP/SpaceAnimalsMP"
static const char *const kAttribution = "Built on NobodyPlaysLonelyNow by anarqz, " NPLN_URL;
static const char *const kLicenseLine = "GNU AGPL-3.0-or-later + ADDITIONAL-TERMS.md";
static void about(const SarUiBuilder *b) {
    b->section(b, T(K("sfmp.account.about", "About")));
    b->text(b, SAR_UI_TONE_NORMAL, kAttribution);
    if (b->button(b, "about.npln", NPLN_URL, SAR_UI_BUTTON_NORMAL)) ui_open_url(NPLN_URL);
    b->text(b, SAR_UI_TONE_DIM, kLicenseLine);
    b->text(b, SAR_UI_TONE_DIM, T(K("sfmp.account.source", "SpaceAnimalsMP's source code:")));
    if (b->button(b, "about.source", SFMP_SOURCE_URL, SAR_UI_BUTTON_NORMAL)) ui_open_url(SFMP_SOURCE_URL);
}

void ui_account_build(const SarUiBuilder *b, void *user) {
    (void)user;
    ui_shown(UI_SEEN_PAGES);
    // The Discord welcome, once, to a player who is set up: never over the setup, nor while ONLINE BATTLE waits (closing
    // the welcome would close the window the sign-in is held in)
    const int seat = seat_status(NULL, 0, NULL, 0);
    if (ui_online_step() == UI_STEP_DONE && !online_sign_in_held() && seat != SEAT_WAITING && seat != SEAT_REFUSED)
        ui_discord_first_visit();
    const int game = b->host == SAR_UI_HOST_GAME;
    InfUi ui = {
        .ctx = (void *)b, .opened = b->opened, .play_label = sfmp_tr(b, kPlay.key, kPlay.en),
        .heading = u_heading, .section = u_section, .text = u_text, .busy = u_busy, .spacer = u_spacer,
        .disabled = u_disabled, .card = u_card, .field = u_field, .button = u_button, .row = u_row, .ask = u_ask,
        .list_begin = u_list_begin, .list_item = u_list_item, .list_end = u_list_end,
        .steps = u_steps, .image = u_image, .avatar = u_avatar, .copy = u_copy,
        .play = game ? u_play : NULL,   // the start screen has no game to go to
        .status = u_status, .toggle = u_toggle, .privacy_notes = u_privacy_notes,
        .document = has_documents(b) ? u_document : NULL,
        .sidebar = has_documents(b) && g_policy_page ? u_sidebar : NULL,
    };
    inf_page(&ui);
    about(b);
}

static void open_url(const char *url) { ui_open_url(url); }

int ui_account_register(const SarUiApi *ui) {
    g_doc_set = 0, g_doc_rev = 0;   // a new UI: the runtime holds no document of ours
    memset(&g_sb, 0, sizeof g_sb);
    SarUiPage drawer = {.size = sizeof drawer, .layout = SAR_UI_LAYOUT_CONTENT, .id = PAGE_POLICY, .title = kPolicyTitle.en,
                        .build = build_policy, .title_key = kPolicyTitle.key, .present = SAR_UI_PRESENT_DRAWER};
    g_policy_page = ui->page(ui->ctx, &drawer) != 0;
    inf_start();
    inf_set_links(features_discord(), NULL, open_url);
    return g_policy_page;
}
