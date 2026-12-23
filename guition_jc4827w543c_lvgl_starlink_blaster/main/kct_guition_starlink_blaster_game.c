/// @file kct_guition_starlink_blaster_game.c
/// @brief Fixed 10 ms steps. Positions in pixels, velocities in pixels per second.
/// License: GPL-3.0-or-later

#include <math.h>
#include <string.h>
#include "kct_guition_starlink_blaster_game.h"

const kct_star_sector kct_star_sectors[KCT_STAR_LEVELS] =
{
    {"Azure Belt",  6,  32, 150, 3, 0x39e8ff},
    {"Coral Arc",  10,  42, 125, 4, 0xff627f},
    {"Jade Drift", 14,  53, 105, 5, 0x49ffb4},
    {"Violet Rim", 18,  65,  90, 6, 0xc28aff},
    {"Solar Edge", 22,  78,  75, 7, 0xffbc38}
};

// Screen coordinates. The flight area stays clear of both thumb columns.
const kct_star_control kct_star_buttons[KCT_STAR_BUTTONS] =
{
    {5,   213, 54, 54, KCT_STAR_LEFT,    "LEFT"},
    {421, 213, 54, 54, KCT_STAR_RIGHT,   "RIGHT"},
    {5,   153, 54, 54, KCT_STAR_FORWARD, "FWD"},
    {421, 153, 54, 54, KCT_STAR_REVERSE, "REV"},
    {160, 220, 160, 46, KCT_STAR_FIRE,   "FIRE"}
};

unsigned kct_star_contact(int x, int y)
{
    for(int i = 0; i < KCT_STAR_BUTTONS; ++i)
    {
        const kct_star_control *b = &kct_star_buttons[i];
        if(x < b->x || x >= b->x + b->width || y < b->y || y >= b->y + b->height) continue;
        const int r = b->height / 2;
        const int dy = y - b->y - r;
        int dx = x - b->x;
        dx = dx < r ? dx - r : (dx > b->width - r ? dx - b->width + r : 0);
        if(dx * dx + dy * dy <= r * r) return b->mask;
    }
    return 0;
}

static uint32_t kct_star_random(kct_guition_starlink_blaster_game *game)
{
    game->seed = 1664525u * game->seed + 1013904223u;
    return game->seed >> 8;
}

void kct_star_action(kct_guition_starlink_blaster_game *game)
{
    game->controls = 0;
    game->firing = false;
    if(game->phase == KCT_STAR_PLAY || game->phase == KCT_STAR_PAUSE)
    {
        game->phase = game->phase == KCT_STAR_PLAY ? KCT_STAR_PAUSE : KCT_STAR_PLAY;
        return;
    }
    const bool next = game->phase == KCT_STAR_CLEAR;
    const int level = next ? game->level + 1 : 0;
    const int score = next ? game->score : 0;
    memset(game, 0, sizeof(*game));
    game->level = level;
    game->score = score;
    game->seed = 931u + (unsigned)level;
    game->shields = 3;
    game->ship.x = 240;
    game->ship.y = 92;
    game->dx = 1;
    game->phase = KCT_STAR_PLAY;
}

static float kct_star_distance(float dx, float dy)
{
    return sqrtf(dx * dx + dy * dy);
}

static void kct_star_move(kct_star_body *body)
{
    body->x += body->vx * 0.01f;
    body->y += body->vy * 0.01f;
    const int width = KCT_STAR_X_MAX - KCT_STAR_X_MIN;
    if(body->x < KCT_STAR_X_MIN) body->x += width;
    if(body->x >= KCT_STAR_X_MAX) body->x -= width;
    if(body->y < 0) body->y += KCT_STAR_Y_MAX;
    if(body->y >= KCT_STAR_Y_MAX) body->y -= KCT_STAR_Y_MAX;
}

static bool kct_star_hit(kct_star_body a, kct_star_body b, int radius)
{
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy <= radius * radius;
}

static void kct_star_spawn(kct_guition_starlink_blaster_game *game, const kct_star_sector *sector)
{
    int count = 0;
    kct_star_body *slot = NULL;
    for(int i = 0; i < sector->capacity; ++i)
    {
        if(game->satellites[i].life) ++count;
        else slot = &game->satellites[i];
    }
    if(slot == NULL || count + game->cleared >= sector->quota) return;
    const uint32_t r = kct_star_random(game);
    // Five approach patterns: paired rails, polar gates, four corners,
    // a marching perimeter and a split fan with changing lanes.
    const unsigned n = game->arrivals++;
    float x = n % 2 ? 398 : 82;
    float y = 22 + r % 140;
    switch(game->level)
    {
        case 0: y = 52 + 80 * ((n / 2) % 2); break;
        case 1: x = 103 + (n * 89) % 274; y = n % 2 ? 166 : 18; break;
        case 2: y = (n % 4 == 0 || n % 4 == 3) ? 23 : 161; break;
        case 3:
            if(n % 4 == 1 || n % 4 == 3)
            {
                x = 86 + (n * 47) % 308;
                y = n % 4 == 1 ? 18 : 166;
            }
            else x = n % 4 ? 398 : 82;
            break;
        default:
            x = (n / 3) % 2 ? 82 : 398;
            y = 30 + 60 * (n % 3) + r % 12;
            break;
    }
    if(kct_star_distance(x - game->ship.x, y - game->ship.y) < 100)
    {
        x = game->ship.x < 240 ? 398 : 82;
    }
    *slot = (kct_star_body){x, y, 0, 0, 1};
    // Stagger the opening formation before switching to the regular cadence.
    game->spawn = game->tick < 100u && count < 1 + game->level / 2 ? 28 : sector->interval;
}

static void kct_star_burst(kct_guition_starlink_blaster_game *game, kct_star_body body)
{
    ++game->impacts;
    body.life = 40;
    game->bursts[game->burst_index] = body;
    game->burst_index = (game->burst_index + 1) % KCT_STAR_BURSTS;
}

void kct_star_step(kct_guition_starlink_blaster_game *game, unsigned controls)
{
    if(game->phase != KCT_STAR_PLAY) return;
    const kct_star_sector *sector = &kct_star_sectors[game->level];
    kct_star_body *ship = &game->ship;
    ++game->tick;
    if(game->protection) --game->protection;
    if(game->cooldown) --game->cooldown;
    if(game->spawn) --game->spawn;
    if(!game->spawn) kct_star_spawn(game, sector);
    for(int i = 0; i < KCT_STAR_BURSTS; ++i)
    {
        if(game->bursts[i].life) --game->bursts[i].life;
    }
    game->controls = controls;
    const int turn = !!(controls & KCT_STAR_RIGHT) - !!(controls & KCT_STAR_LEFT);
    if(turn)
    {
        const float angle = atan2f(game->dy, game->dx) + turn * 0.042f;
        game->dx = cosf(angle);
        game->dy = sinf(angle);
    }
    game->firing = (controls & KCT_STAR_FIRE) != 0;
    if(game->firing && !game->cooldown)
    {
        for(int i = 0; i < KCT_STAR_BOLTS; ++i)
        {
            if(game->bolts[i].life) continue;
            game->bolts[i] = (kct_star_body){ship->x + 10 * game->dx, ship->y + 10 * game->dy,
                350 * game->dx, 350 * game->dy, 120};
            ++game->shots;
            game->cooldown = 13;
            break;
        }
    }
    const float thrust = 2.4f * (!!(controls & KCT_STAR_FORWARD) -
        !!(controls & KCT_STAR_REVERSE));
    ship->vx = 0.976f * ship->vx + thrust * game->dx;
    ship->vy = 0.976f * ship->vy + thrust * game->dy;
    kct_star_move(ship);
    for(int j = 0; j < KCT_STAR_BOLTS; ++j)
    {
        if(!game->bolts[j].life) continue;
        kct_star_move(&game->bolts[j]);
        --game->bolts[j].life;
    }
    for(int i = 0; i < sector->capacity; ++i)
    {
        kct_star_body *satellite = &game->satellites[i];
        if(!satellite->life) continue;
        const float sx = ship->x - satellite->x;
        const float sy = ship->y - satellite->y;
        const float range = kct_star_distance(sx, sy);
        if(range > 0.01f)
        {
            satellite->vx = sx * sector->speed / range;
            satellite->vy = sy * sector->speed / range;
        }
        kct_star_move(satellite);
        for(int j = 0; j < KCT_STAR_BOLTS; ++j)
        {
            kct_star_body *bolt = &game->bolts[j];
            if(!bolt->life || !kct_star_hit(*bolt, *satellite, 14)) continue;
            bolt->life = 0;
            satellite->life = 0;
            kct_star_burst(game, *satellite);
            game->score += 100 * (game->level + 1);
            if(++game->cleared == sector->quota)
            {
                game->phase = game->level == KCT_STAR_LEVELS - 1 ? KCT_STAR_WON : KCT_STAR_CLEAR;
                return;
            }
            break;
        }
        if(satellite->life && kct_star_hit(*ship, *satellite, 18))
        {
            satellite->life = 0;
            kct_star_burst(game, *satellite);
            if(game->protection) continue;
            game->protection = 130;
            if(--game->shields == 0)
            {
                game->phase = KCT_STAR_LOST;
                return;
            }
        }
    }
}

// End of file.
