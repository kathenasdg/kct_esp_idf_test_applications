///
/// @file kct_guition_escapism_game.c
///
/// @brief Sector layouts, swept collision, paddle steering, scoring and lives.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "kct_guition_escapism_game.h"

// Each row is a ten-bit occupancy mask. These four original formations
// provide different routes through the bricks, rather than copied levels.
static const uint16_t layouts[KCT_ESCAPISM_SECTORS][KCT_ESCAPISM_ROWS] =
{
    {0x1feu, 0x3ffu, 0x387u, 0x3cfu, 0x1feu, 0x0fcu},
    {0x201u, 0x303u, 0x387u, 0x1ceu, 0x0fcu, 0x078u},
    {0x155u, 0x2aau, 0x3ffu, 0x2aau, 0x155u, 0x3ffu},
    {0x078u, 0x0fcu, 0x1feu, 0x3ffu, 0x1feu, 0x0fcu}
};

static const char *const names[KCT_ESCAPISM_SECTORS] =
{
    "SUNBURST", "AURORA", "MOSAIC", "SUPERNOVA"
};

static const float step_seconds = KCT_ESCAPISM_STEP_US / 1000000.0f;
static const float paddle_speed = 1300.0f;
static const float margin = 2.0f;
static const float gap = 0.05f;

static float kct_guition_escapism_clamp(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

kct_guition_escapism_rectangle kct_guition_escapism_brick_rectangle(unsigned int row, unsigned int column)
{
    return (kct_guition_escapism_rectangle){
        KCT_ESCAPISM_BRICK_X + (int)column * KCT_ESCAPISM_BRICK_STEP_X,
        KCT_ESCAPISM_BRICK_Y + (int)row * KCT_ESCAPISM_BRICK_STEP_Y,
        KCT_ESCAPISM_BRICK_WIDTH, KCT_ESCAPISM_BRICK_HEIGHT};
}

const char *kct_guition_escapism_sector_name(unsigned int sector)
{
    return sector >= 1u && sector <= KCT_ESCAPISM_SECTORS ? names[sector - 1u] : "";
}

static void kct_guition_escapism_score(kct_guition_escapism_game *game, uint32_t points)
{
    const uint32_t maximum = 9999999u;
    game->score += points > maximum - game->score ? maximum - game->score : points;
    if(game->score > game->best)
    {
        game->best = game->score;
    }
}

static void kct_guition_escapism_attach_ball(kct_guition_escapism_game *game)
{
    game->ball_x = game->paddle_x;
    game->ball_y = KCT_ESCAPISM_PADDLE_Y - KCT_ESCAPISM_BALL_RADIUS - gap;
    game->velocity_x = 0.0f;
    game->velocity_y = 0.0f;
}

static void kct_guition_escapism_serve(kct_guition_escapism_game *game)
{
    game->phase = KCT_ESCAPISM_SERVE;
    game->chain = 0u;
    game->paddle_x = KCT_ESCAPISM_WIDTH / 2.0f;
    game->target_x = game->paddle_x;
    game->remainder_microseconds = 0u;
    kct_guition_escapism_attach_ball(game);
}

static void kct_guition_escapism_load_sector(kct_guition_escapism_game *game)
{
    game->remaining = 0u;
    for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
    {
        for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
        {
            uint8_t health = 0u;
            if((layouts[game->sector - 1u][row] & (1u << column)) != 0u)
            {
                health = 1u;
                if(game->sector >= 2u && (row + column) % 3u == 0u)
                {
                    health = 2u;
                }
                if(game->sector == KCT_ESCAPISM_SECTORS && row == 3u && column % 2u == 0u)
                {
                    health = 3u;
                }
                ++game->remaining;
            }
            game->bricks[row][column] = health;
        }
    }
    game->initial_bricks = game->remaining;
    kct_guition_escapism_serve(game);
}

void kct_guition_escapism_initialize(kct_guition_escapism_game *game, uint64_t now)
{
    memset(game, 0, sizeof(*game));
    game->sector = 1u;
    game->lives = KCT_ESCAPISM_LIVES;
    game->last_microseconds = now;
    kct_guition_escapism_load_sector(game);
}

static float kct_guition_escapism_speed(const kct_guition_escapism_game *game)
{
    const float cleared = (float)(game->initial_bricks - game->remaining);
    return fminf(270.0f, 150.0f + 18.0f * (float)(game->sector - 1u) + 1.2f * cleared);
}

void kct_guition_escapism_action(kct_guition_escapism_game *game, uint64_t now)
{
    game->last_microseconds = now;
    game->remainder_microseconds = 0u;
    switch(game->phase)
    {
        case KCT_ESCAPISM_SERVE:
        {
            const float speed = kct_guition_escapism_speed(game);
            // Alternate shallow launch angles; the launch is never vertical.
            const float direction = (game->launch_count++ & 1u) == 0u ? 1.0f : -1.0f;
            game->velocity_x = direction * speed * 0.40f;
            game->velocity_y = -sqrtf(speed * speed - game->velocity_x * game->velocity_x);
            game->phase = KCT_ESCAPISM_PLAYING;
            break;
        }
        case KCT_ESCAPISM_PLAYING:
            game->phase = KCT_ESCAPISM_PAUSED;
            break;
        case KCT_ESCAPISM_PAUSED:
            game->phase = KCT_ESCAPISM_PLAYING;
            break;
        case KCT_ESCAPISM_NEXT:
            ++game->sector;
            kct_guition_escapism_load_sector(game);
            break;
        case KCT_ESCAPISM_COMPLETE:
        case KCT_ESCAPISM_GAME_OVER:
        {
            const uint32_t best = game->best;
            kct_guition_escapism_initialize(game, now);
            game->best = best;
            break;
        }
        default:
            break;
    }
}

void kct_guition_escapism_steer(kct_guition_escapism_game *game, float x)
{
    if(game->phase != KCT_ESCAPISM_PLAYING && game->phase != KCT_ESCAPISM_SERVE)
    {
        return;
    }
    const float half = KCT_ESCAPISM_PADDLE_WIDTH / 2.0f;
    game->target_x = kct_guition_escapism_clamp(x, half + margin, KCT_ESCAPISM_WIDTH - half - margin);
    if(game->phase == KCT_ESCAPISM_SERVE)
    {
        game->paddle_x = game->target_x;
        kct_guition_escapism_attach_ball(game);
    }
}

static void kct_guition_escapism_hit(kct_guition_escapism_game *game,
    unsigned int row, unsigned int column)
{
    if(--game->bricks[row][column] != 0u)
    {
        kct_guition_escapism_score(game, 15u * game->sector);
        return;
    }

    --game->remaining;
    if(game->chain < 99u)
    {
        ++game->chain;
    }
    kct_guition_escapism_score(game, 60u * game->sector + 10u * (game->chain - 1u));
    if(game->remaining == 0u)
    {
        kct_guition_escapism_score(game, 500u * game->sector);
        game->phase = game->sector == KCT_ESCAPISM_SECTORS ? KCT_ESCAPISM_COMPLETE : KCT_ESCAPISM_NEXT;
    }

    // Change speed while preserving the current direction.
    const float magnitude = sqrtf(game->velocity_x * game->velocity_x +
        game->velocity_y * game->velocity_y);
    if(magnitude > 0.0f)
    {
        const float scale = kct_guition_escapism_speed(game) / magnitude;
        game->velocity_x *= scale;
        game->velocity_y *= scale;
    }
}

/// @brief Sweep one coordinate against the brick faces and choose the first hit.
/// @note The ball's bounding square is used for conservative corner collision.
static void kct_guition_escapism_sweep(kct_guition_escapism_game *game, bool horizontal)
{
    float *position = horizontal ? &game->ball_x : &game->ball_y;
    float *velocity = horizontal ? &game->velocity_x : &game->velocity_y;
    const float old = *position;
    const float destination = old + *velocity * step_seconds;
    const float perpendicular = horizontal ? game->ball_y : game->ball_x;
    const float radius = KCT_ESCAPISM_BALL_RADIUS;
    const bool positive = *velocity > 0.0f;
    float nearest = destination;
    int hit_row = -1;
    int hit_column = -1;

    // Reject coordinates outside the brick band before walking the small grid.
    const float band_start = horizontal ? KCT_ESCAPISM_BRICK_Y : KCT_ESCAPISM_BRICK_X;
    const float band_end = horizontal ?
        KCT_ESCAPISM_BRICK_Y + (KCT_ESCAPISM_ROWS - 1) * KCT_ESCAPISM_BRICK_STEP_Y + KCT_ESCAPISM_BRICK_HEIGHT :
        KCT_ESCAPISM_BRICK_X + (KCT_ESCAPISM_COLUMNS - 1) * KCT_ESCAPISM_BRICK_STEP_X + KCT_ESCAPISM_BRICK_WIDTH;
    if(perpendicular + radius > band_start && perpendicular - radius < band_end && *velocity != 0.0f)
    {
        for(unsigned int row = 0u; row < KCT_ESCAPISM_ROWS; ++row)
        {
            for(unsigned int column = 0u; column < KCT_ESCAPISM_COLUMNS; ++column)
            {
                if(game->bricks[row][column] == 0u)
                {
                    continue;
                }
                const kct_guition_escapism_rectangle brick =
                    kct_guition_escapism_brick_rectangle(row, column);
                const float other_start = horizontal ? brick.y : brick.x;
                const float other_end = other_start + (horizontal ? brick.height : brick.width);
                if(perpendicular + radius <= other_start || perpendicular - radius >= other_end)
                {
                    continue;
                }
                const float face = positive ?
                    (float)(horizontal ? brick.x : brick.y) - radius :
                    (float)(horizontal ? brick.x + brick.width : brick.y + brick.height) + radius;
                const bool crossed = positive ? old <= face && destination >= face :
                    old >= face && destination <= face;
                const bool closer = positive ? face <= nearest : face >= nearest;
                if(crossed && closer)
                {
                    nearest = face;
                    hit_row = (int)row;
                    hit_column = (int)column;
                }
            }
        }
    }

    if(hit_row >= 0)
    {
        // Separation prevents repeated damage to the same face in later steps.
        *position = nearest + (positive ? -gap : gap);
        *velocity = -*velocity;
        kct_guition_escapism_hit(game, (unsigned int)hit_row, (unsigned int)hit_column);
    }
    else
    {
        *position = destination;
    }
}

static void kct_guition_escapism_step(kct_guition_escapism_game *game)
{
    const float old_paddle = game->paddle_x;
    const float travel = paddle_speed * step_seconds;
    game->paddle_x += kct_guition_escapism_clamp(game->target_x - game->paddle_x, -travel, travel);

    const float radius = KCT_ESCAPISM_BALL_RADIUS;
    kct_guition_escapism_sweep(game, true);
    if(game->phase != KCT_ESCAPISM_PLAYING)
    {
        return;
    }
    if(game->ball_x < margin + radius)
    {
        game->ball_x = margin + radius;
        game->velocity_x = fabsf(game->velocity_x);
    }
    else if(game->ball_x > KCT_ESCAPISM_WIDTH - margin - radius)
    {
        game->ball_x = KCT_ESCAPISM_WIDTH - margin - radius;
        game->velocity_x = -fabsf(game->velocity_x);
    }

    const float old_y = game->ball_y;
    kct_guition_escapism_sweep(game, false);
    if(game->phase != KCT_ESCAPISM_PLAYING)
    {
        return;
    }
    if(game->ball_y < margin + radius)
    {
        game->ball_y = margin + radius;
        game->velocity_y = fabsf(game->velocity_y);
    }

    if(game->velocity_y > 0.0f && old_y + radius <= KCT_ESCAPISM_PADDLE_Y &&
        game->ball_y + radius >= KCT_ESCAPISM_PADDLE_Y &&
        fabsf(game->ball_x - game->paddle_x) <= KCT_ESCAPISM_PADDLE_WIDTH / 2.0f + radius)
    {
        // Return angle depends on the impact position and paddle motion.
        const float speed = kct_guition_escapism_speed(game);
        const float impact = kct_guition_escapism_clamp((game->ball_x - game->paddle_x) /
            (KCT_ESCAPISM_PADDLE_WIDTH / 2.0f), -1.0f, 1.0f);
        const float influence = (game->paddle_x - old_paddle) / travel * 0.22f;
        float angle = kct_guition_escapism_clamp(0.83f * impact + influence, -0.90f, 0.90f);
        if(fabsf(angle) < 0.13f)
        {
            angle = game->velocity_x < 0.0f ? -0.13f : 0.13f;
        }
        game->velocity_x = speed * angle;
        game->velocity_y = -sqrtf(speed * speed - game->velocity_x * game->velocity_x);
        game->ball_y = KCT_ESCAPISM_PADDLE_Y - radius - gap;
        game->chain = 0u;
    }
    else if(game->ball_y - radius > KCT_ESCAPISM_HEIGHT)
    {
        if(--game->lives == 0u)
        {
            game->phase = KCT_ESCAPISM_GAME_OVER;
        }
        else
        {
            kct_guition_escapism_serve(game);
        }
    }
}

bool kct_guition_escapism_advance(kct_guition_escapism_game *game, uint64_t now)
{
    const uint64_t elapsed = now >= game->last_microseconds ? now - game->last_microseconds : 0u;
    game->last_microseconds = now;
    if(game->phase != KCT_ESCAPISM_PLAYING)
    {
        return false;
    }

    game->remainder_microseconds += elapsed > KCT_ESCAPISM_MAX_ELAPSED_US ?
        KCT_ESCAPISM_MAX_ELAPSED_US : (uint32_t)elapsed;
    bool changed = false;
    while(game->remainder_microseconds >= KCT_ESCAPISM_STEP_US && game->phase == KCT_ESCAPISM_PLAYING)
    {
        game->remainder_microseconds -= KCT_ESCAPISM_STEP_US;
        kct_guition_escapism_step(game);
        changed = true;
    }
    return changed;
}

// End of file.
