// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 anarqz and contributors. Part of SpaceAnimalsMP: https://github.com/InfinityMP/SpaceAnimalsMP
// Free software under the GNU AGPL v3 or later (LICENSE) with NobodyPlaysLonelyNow's additional terms
// (npln/ADDITIONAL-TERMS.md). Built on NobodyPlaysLonelyNow by anarqz, https://github.com/InfinityMP/NobodyPlaysLonelyNow
// Friends' Discord avatars in the friends drawer: the picture the Identity Provider names for a friend tied to Discord
// (SeatApiFriend.avatar_url, a 64-pixel PNG on Discord's CDN), loaded from Discord when the drawer shows that friend.
//
// - Asked for only by a build of the drawer, so only for friends on screen. The worker loads one at a time, each its
//   own job, so the account's calls queued meanwhile wait for one picture at most.
// - The request carries no token of the player's (bearer NULL) and follows no redirect: a 3xx is a failure.
// - Kept by URL for the UI's life: a friend's new avatar has a new URL, so it is loaded anew. When the UI closes, the
//   runtime's textures go and so does the cache.
// - A failure (offline, a 404 after a change, not a PNG, over 64 KiB) shows the initials, and that URL is tried again
//   a minute later at the soonest. The log says how it failed, never the URL (it names the friend's Discord account).
#include "ui_online.h"

#include "sfmp.h"

#include "online/core.h"
#include "plat.h"
#include "plat_http.h"
#include "seatapi.h"

#define STBI_NO_STDIO
#include "stb_image.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { SLOTS = SEATAPI_FRIENDS_MAX, BODY_MAX = 64 * 1024, SIDE_MAX = 256, RETRY_MS = 60000, TIMEOUT_MS = 8000 };
enum { AV_EMPTY, AV_WANTED, AV_LOADING, AV_READY, AV_FAILED };

typedef struct {
    char url[SEATAPI_AVATAR_URL_MAX + 1];
    int state;              // AV_*
    uint32_t tex;           // AV_READY: its texture
    uint64_t failed_at;     // AV_FAILED: plat_ms() of the failure
    uint64_t used;          // plat_ms() of the last build that showed it: the oldest makes room
} Slot;

static PlatLock g_lock = PLAT_LOCK_INIT;   // everything below
static Slot g_slot[SLOTS];
static int g_gen;    // counts the UI's closings: a job for an earlier UI keeps nothing
static int g_busy;   // a load is queued or running

static Slot *find(const char *url) {
    for (int i = 0; i < SLOTS; i++)
        if (g_slot[i].state != AV_EMPTY && !strcmp(g_slot[i].url, url)) return &g_slot[i];
    return NULL;
}

static Slot *next_wanted(void) {
    for (int i = 0; i < SLOTS; i++)
        if (g_slot[i].state == AV_WANTED) return &g_slot[i];
    return NULL;
}

// An empty slot, else the one shown longest ago that is not loading; *dropped gets its texture to give back.
static Slot *room(uint32_t *dropped) {
    Slot *old = NULL;
    for (int i = 0; i < SLOTS; i++) {
        Slot *s = &g_slot[i];
        if (s->state == AV_EMPTY) return s;
        if (s->state != AV_LOADING && (!old || s->used < old->used)) old = s;
    }
    if (old && old->state == AV_READY) *dropped = old->tex;
    return old;
}

// A PNG of at most SIDE_MAX pixels a side, as a texture; 0 for anything else.
uint32_t ui_avatar_decode(const SarUiApi *ui, const uint8_t *bytes, size_t n) {
    static const uint8_t kPng[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    int w = 0, h = 0, comp = 0;
    if (!ui || !ui->texture_create || n < sizeof kPng || n >= BODY_MAX || memcmp(bytes, kPng, sizeof kPng)) return 0;
    if (!stbi_info_from_memory(bytes, (int)n, &w, &h, &comp) || w < 1 || h < 1 || w > SIDE_MAX || h > SIDE_MAX) return 0;
    uint8_t *rgba = stbi_load_from_memory(bytes, (int)n, &w, &h, &comp, 4);
    if (!rgba) return 0;
    uint32_t tex = ui->texture_create(ui->ctx, w, h, rgba, w * 4, 0);
    stbi_image_free(rgba);
    return tex;
}

static uint32_t fetch(const SarUiApi *ui, const char *url) {
    uint8_t *body = malloc(BODY_MAX + 1);
    if (!body) return 0;
    PlatHttpRequest q = {.method = "GET", .url = url, .bearer = NULL, .accept = "image/png", .timeout_ms = TIMEOUT_MS,
                         .no_redirect = 1};
    PlatHttpResult r = plat_http_ex(&q, (char *)body, BODY_MAX + 1);
    uint32_t tex = 0;
    if (r.status == 200 && r.length < BODY_MAX) tex = ui_avatar_decode(ui, body, r.length);
    free(body);
    if (!tex) {
        if (r.status == 200) sfmp_log("avatar: not shown (over 64 KiB, or not a PNG of up to %d pixels a side)", SIDE_MAX);
        else if (r.status) sfmp_log("avatar: not shown (HTTP %d)", r.status);
        else sfmp_log("avatar: not shown (no answer: %s)", plat_http_error());
    }
    return tex;
}

static void job(void *arg);

// The next load, when one is wanted and none is on its way. Called with g_lock held; 1: post a job after unlocking.
static int want_job(void) {
    if (g_busy || !next_wanted()) return 0;
    g_busy = 1;
    return 1;
}

static void post(int gen) {
    if (online_core_post(job, (void *)(intptr_t)gen)) return;
    plat_lock(&g_lock);   // the worker does not take it (stopping, or full): asked again by the next build
    if (gen == g_gen) g_busy = 0;
    plat_unlock(&g_lock);
}

static void job(void *arg) {
    int gen = (int)(intptr_t)arg;
    char url[SEATAPI_AVATAR_URL_MAX + 1];
    const SarUiApi *ui = ui_api();
    plat_lock(&g_lock);
    Slot *s = gen == g_gen ? next_wanted() : NULL;
    if (gen != g_gen) {   // the UI closed meanwhile: that closing ended this chain
        plat_unlock(&g_lock);
        return;
    }
    if (!s || !ui) {
        g_busy = 0;
        plat_unlock(&g_lock);
        return;
    }
    s->state = AV_LOADING;
    memcpy(url, s->url, sizeof url);
    plat_unlock(&g_lock);

    uint32_t tex = fetch(ui, url);

    int kept = 0, more = 0;
    plat_lock(&g_lock);
    if (gen == g_gen && ui_api() == ui) {
        s = find(url);
        if (s && s->state == AV_LOADING) {
            if (tex) s->state = AV_READY, s->tex = tex, kept = 1;
            else s->state = AV_FAILED, s->failed_at = plat_ms();
        }
        g_busy = 0;
        more = want_job();
    }
    plat_unlock(&g_lock);
    if (tex && !kept && ui->texture_destroy) ui->texture_destroy(ui->ctx, tex);
    if (kept) ui_invalidate();
    if (more) post(gen);
}

uint32_t ui_avatar_texture(const char *url) {
    if (!url || !url[0] || strlen(url) > SEATAPI_AVATAR_URL_MAX) return 0;
    uint64_t now = plat_ms();
    uint32_t tex = 0, dropped = 0;
    int go = 0, gen;
    plat_lock(&g_lock);
    Slot *s = find(url);
    if (!s && (s = room(&dropped))) {
        memset(s, 0, sizeof *s);
        memcpy(s->url, url, strlen(url) + 1);
        s->state = AV_WANTED;
    }
    if (s) {
        s->used = now;
        if (s->state == AV_READY) tex = s->tex;
        else if (s->state == AV_FAILED && now - s->failed_at >= RETRY_MS) s->state = AV_WANTED;
    }
    go = want_job();
    gen = g_gen;
    plat_unlock(&g_lock);
    const SarUiApi *ui = ui_api();
    if (dropped && ui && ui->texture_destroy) ui->texture_destroy(ui->ctx, dropped);
    if (go) post(gen);
    return tex;
}

void ui_avatar_closed(void) {
    plat_lock(&g_lock);   // the runtime took its textures with it
    g_gen++;
    g_busy = 0;
    memset(g_slot, 0, sizeof g_slot);
    plat_unlock(&g_lock);
}
