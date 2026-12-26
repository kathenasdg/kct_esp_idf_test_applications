///
/// @file kct_guition_prism_game.c
///
/// @brief Deterministic bag, movement, collisions, row clears and game timing.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "kct_guition_prism_game.h"

// Original mixture: bar and corner triads; square, elbow and stair quartets;
// fork, crown and cross quintets. Colours are assigned by the art module.
static const kct_guition_prism_shape shapes[KCT_PRISM_SHAPES] =
{
    {0x0007u, 3u, 1u}, {0x0013u, 2u, 2u}, {0x0033u, 2u, 2u},
    {0x0071u, 3u, 2u}, {0x0063u, 3u, 2u}, {0x0227u, 3u, 3u},
    {0x0075u, 3u, 2u}, {0x0272u, 3u, 3u}
};

kct_guition_prism_shape kct_guition_prism_shape_at(unsigned int kind, unsigned int rotation)
{
    if(kind >= KCT_PRISM_SHAPES)
    {
        return (kct_guition_prism_shape){0};
    }

    kct_guition_prism_shape shape = shapes[kind];
    for(unsigned int turn = 0u; turn < rotation % 4u; ++turn)
    {
        kct_guition_prism_shape rotated = {0u, shape.height, shape.width};
        for(unsigned int y = 0u; y < shape.height; ++y)
        {
            for(unsigned int x = 0u; x < shape.width; ++x)
            {
                if((shape.mask & (1u << (y * 4u + x))) != 0u)
                {
                    rotated.mask |= (uint16_t)(1u << (x * 4u + shape.height - 1u - y));
                }
            }
        }
        shape = rotated;
    }

    return shape;
}

bool kct_guition_prism_fits(const kct_guition_prism_game *game, kct_guition_prism_piece piece)
{
    const kct_guition_prism_shape shape = kct_guition_prism_shape_at(piece.kind, piece.rotation);
    if(shape.mask == 0u || piece.x < 0 || piece.y < 0 ||
        piece.x > KCT_PRISM_COLUMNS - (int)shape.width ||
        piece.y > KCT_PRISM_ROWS - (int)shape.height)
    {
        return false;
    }

    for(unsigned int y = 0u; y < shape.height; ++y)
    {
        for(unsigned int x = 0u; x < shape.width; ++x)
        {
            if((shape.mask & (1u << (y * 4u + x))) != 0u &&
                game->cells[piece.y + (int)y][piece.x + (int)x] != 0u)
            {
                return false;
            }
        }
    }
    return true;
}

int kct_guition_prism_landing(const kct_guition_prism_game *game)
{
    kct_guition_prism_piece piece = game->piece;
    if(!kct_guition_prism_fits(game, piece))
    {
        return piece.y;
    }

    do
    {
        ++piece.y;
    }
    while(kct_guition_prism_fits(game, piece));

    return piece.y - 1;
}

unsigned int kct_guition_prism_level(const kct_guition_prism_game *game)
{
    const uint32_t level = 1u + game->rows / KCT_PRISM_ROWS_PER_LEVEL;
    return level < KCT_PRISM_MAX_LEVEL ? (unsigned int)level : KCT_PRISM_MAX_LEVEL;
}

/// @brief Bounded scores keep the on-screen numeric field readable.
static void kct_guition_prism_add_score(kct_guition_prism_game *game, uint32_t points)
{
    const uint32_t maximum = 9999999u;
    game->score += points > maximum - game->score ? maximum - game->score : points;
    if(game->score > game->best)
    {
        game->best = game->score;
    }
}

static uint32_t kct_guition_prism_random(kct_guition_prism_game *game)
{
    uint32_t state = game->random_state;
    state ^= state << 13u;
    state ^= state >> 17u;
    state ^= state << 5u;
    game->random_state = state;
    return state;
}

static uint8_t kct_guition_prism_take(kct_guition_prism_game *game)
{
    if(game->bag_index >= KCT_PRISM_SHAPES)
    {
        for(unsigned int index = 0u; index < KCT_PRISM_SHAPES; ++index)
        {
            game->bag[index] = (uint8_t)index;
        }
        for(unsigned int index = KCT_PRISM_SHAPES - 1u; index > 0u; --index)
        {
            const unsigned int other = kct_guition_prism_random(game) % (index + 1u);
            const uint8_t temporary = game->bag[index];
            game->bag[index] = game->bag[other];
            game->bag[other] = temporary;
        }
        game->bag_index = 0u;
    }

    return game->bag[game->bag_index++];
}

static void kct_guition_prism_spawn(kct_guition_prism_game *game)
{
    const uint8_t kind = game->next[0];
    game->next[0] = game->next[1];
    game->next[1] = kct_guition_prism_take(game);
    game->piece = (kct_guition_prism_piece){kind, 0u,
        (KCT_PRISM_COLUMNS - (int)shapes[kind].width) / 2, 0};
    game->fall_microseconds = 0u;
    game->lock_microseconds = 0u;
    game->lock_resets = 0u;
    if(!kct_guition_prism_fits(game, game->piece))
    {
        game->phase = KCT_PRISM_OVER;
    }
}

void kct_guition_prism_initialize(kct_guition_prism_game *game, uint32_t seed, uint64_t now)
{
    memset(game, 0, sizeof(*game));
    game->random_state = seed != 0u ? seed : 0x8d3819e5u;
    game->bag_index = KCT_PRISM_SHAPES;
    game->phase = KCT_PRISM_READY;
    game->last_microseconds = now;
    for(unsigned int index = 0u; index < KCT_PRISM_NEXT; ++index)
    {
        game->next[index] = kct_guition_prism_take(game);
    }
    kct_guition_prism_spawn(game);
}

void kct_guition_prism_toggle(kct_guition_prism_game *game, uint64_t now)
{
    if(game->phase == KCT_PRISM_OVER)
    {
        const uint32_t best = game->best;
        const uint32_t seed = game->random_state;
        kct_guition_prism_initialize(game, seed, now);
        game->best = best;
    }
    game->phase = game->phase == KCT_PRISM_RUNNING ? KCT_PRISM_PAUSED : KCT_PRISM_RUNNING;
    game->last_microseconds = now;
}

static bool kct_guition_prism_grounded(const kct_guition_prism_game *game)
{
    kct_guition_prism_piece piece = game->piece;
    ++piece.y;
    return !kct_guition_prism_fits(game, piece);
}

static bool kct_guition_prism_move(kct_guition_prism_game *game, kct_guition_prism_piece piece)
{
    if(!kct_guition_prism_fits(game, piece))
    {
        return false;
    }

    const bool grounded = kct_guition_prism_grounded(game);
    game->piece = piece;
    if(!kct_guition_prism_grounded(game))
    {
        game->lock_microseconds = 0u;
    }
    else if(grounded && game->lock_resets < KCT_PRISM_LOCK_RESETS)
    {
        ++game->lock_resets;
        game->lock_microseconds = 0u;
    }
    return true;
}

static bool kct_guition_prism_rotate(kct_guition_prism_game *game, bool clockwise)
{
    static const int8_t kicks[][2] =
    {
        {0, 0}, {-1, 0}, {1, 0}, {-2, 0}, {2, 0},
        {0, -1}, {-1, -1}, {1, -1}, {0, -2}
    };
    kct_guition_prism_piece candidate = game->piece;
    candidate.rotation = (uint8_t)((candidate.rotation + (clockwise ? 1u : 3u)) % 4u);
    const kct_guition_prism_shape original = kct_guition_prism_shape_at(game->piece.kind,
        game->piece.rotation);
    const kct_guition_prism_shape rotated = kct_guition_prism_shape_at(candidate.kind,
        candidate.rotation);
    if(original.mask == rotated.mask && original.width == rotated.width && original.height == rotated.height)
    {
        return false;
    }

    for(size_t index = 0u; index < sizeof(kicks) / sizeof(kicks[0]); ++index)
    {
        candidate.x = game->piece.x + kicks[index][0];
        candidate.y = game->piece.y + kicks[index][1];
        if(kct_guition_prism_move(game, candidate))
        {
            return true;
        }
    }
    return false;
}

static void kct_guition_prism_lock(kct_guition_prism_game *game)
{
    const kct_guition_prism_piece piece = game->piece;
    const kct_guition_prism_shape shape = kct_guition_prism_shape_at(piece.kind, piece.rotation);
    if(!kct_guition_prism_fits(game, piece))
    {
        game->phase = KCT_PRISM_OVER;
        return;
    }

    for(unsigned int y = 0u; y < shape.height; ++y)
    {
        for(unsigned int x = 0u; x < shape.width; ++x)
        {
            if((shape.mask & (1u << (y * 4u + x))) != 0u)
            {
                game->cells[piece.y + (int)y][piece.x + (int)x] = (uint8_t)(piece.kind + 1u);
            }
        }
    }

    // Retain complete rows for a short, time-based clearance animation.
    for(unsigned int y = 0u; y < KCT_PRISM_ROWS; ++y)
    {
        bool full = true;
        for(unsigned int x = 0u; x < KCT_PRISM_COLUMNS; ++x)
        {
            full = full && game->cells[y][x] != 0u;
        }
        if(full)
        {
            game->clear_mask |= (uint16_t)(1u << y);
        }
    }

    if(game->clear_mask != 0u)
    {
        game->clear_microseconds = 0u;
    }
    else
    {
        game->combo = 0u;
        kct_guition_prism_spawn(game);
    }
}

static void kct_guition_prism_clear(kct_guition_prism_game *game)
{
    int destination = KCT_PRISM_ROWS - 1;
    unsigned int count = 0u;
    for(int source = KCT_PRISM_ROWS - 1; source >= 0; --source)
    {
        if((game->clear_mask & (1u << (unsigned int)source)) != 0u)
        {
            ++count;
        }
        else
        {
            if(destination != source)
            {
                memcpy(game->cells[destination], game->cells[source], KCT_PRISM_COLUMNS);
            }
            --destination;
        }
    }

    while(destination >= 0)
    {
        memset(game->cells[destination--], 0, KCT_PRISM_COLUMNS);
    }
    if(game->combo < 99u)
    {
        ++game->combo;
    }
    const unsigned int level = kct_guition_prism_level(game);
    kct_guition_prism_add_score(game, (150u * count * count + 50u * (game->combo - 1u)) * level);
    if(game->rows <= UINT32_MAX - count)
    {
        game->rows += count;
    }
    game->clear_mask = 0u;
    game->clear_microseconds = 0u;
    kct_guition_prism_spawn(game);
}

bool kct_guition_prism_action(kct_guition_prism_game *game, kct_guition_prism_control control)
{
    if(game->phase != KCT_PRISM_RUNNING || game->clear_mask != 0u)
    {
        return false;
    }

    kct_guition_prism_piece candidate = game->piece;
    switch(control)
    {
        case KCT_PRISM_LEFT:
        case KCT_PRISM_RIGHT:
            candidate.x += control == KCT_PRISM_LEFT ? -1 : 1;
            return kct_guition_prism_move(game, candidate);
        case KCT_PRISM_ROTATE_LEFT:
        case KCT_PRISM_ROTATE_RIGHT:
            return kct_guition_prism_rotate(game, control == KCT_PRISM_ROTATE_RIGHT);
        case KCT_PRISM_DOWN:
            ++candidate.y;
            if(kct_guition_prism_fits(game, candidate))
            {
                game->piece = candidate;
                game->lock_microseconds = 0u;
                game->fall_microseconds = 0u;
                kct_guition_prism_add_score(game, 1u);
                return true;
            }
            return false;
        case KCT_PRISM_DROP:
        {
            const int landing = kct_guition_prism_landing(game);
            kct_guition_prism_add_score(game, (uint32_t)(landing - candidate.y) * 2u);
            game->piece.y = landing;
            kct_guition_prism_lock(game);
            return true;
        }
        default:
            return false;
    }
}

bool kct_guition_prism_advance(kct_guition_prism_game *game, uint64_t now)
{
    uint64_t elapsed = now >= game->last_microseconds ? now - game->last_microseconds : 0u;
    game->last_microseconds = now;
    if(game->phase != KCT_PRISM_RUNNING || elapsed == 0u)
    {
        return false;
    }
    if(elapsed > 250000u)
    {
        elapsed = 250000u;
    }
    const uint32_t step = (uint32_t)elapsed;
    if(game->clear_mask != 0u)
    {
        game->clear_microseconds += step;
        if(game->clear_microseconds >= KCT_PRISM_CLEAR_MS * 1000u)
        {
            kct_guition_prism_clear(game);
        }
        return true;
    }

    if(kct_guition_prism_grounded(game))
    {
        game->lock_microseconds += step;
        if(game->lock_microseconds >= KCT_PRISM_LOCK_MS * 1000u)
        {
            kct_guition_prism_lock(game);
            return true;
        }
        return false;
    }

    game->lock_microseconds = 0u;
    game->fall_microseconds += step;
    const unsigned int level = kct_guition_prism_level(game);
    const uint32_t period = (820u - (level - 1u) * 50u) * 1000u;
    bool changed = false;
    while(game->fall_microseconds >= period)
    {
        game->fall_microseconds -= period;
        kct_guition_prism_piece candidate = game->piece;
        ++candidate.y;
        if(!kct_guition_prism_fits(game, candidate))
        {
            game->fall_microseconds = 0u;
            break;
        }
        game->piece = candidate;
        changed = true;
    }
    return changed;
}

// End of file.
