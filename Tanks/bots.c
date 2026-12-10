#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <bots.h>
#include <collision.h>
#include <levels.h>
#include <map.h>
#include <pathfinding.h>
#include <player.h>
#include "sound.h"

typedef struct {
    float x, y;
    float width, height;
    BulletHitType type;
} AttackTarget;

Bot bots[MAX_BOTS];
Base gBase;
Spawner sp_bots[GRID_SIZE * GRID_SIZE];
static double nextSpawnTime;
static const double spawnRetryDelay = 0.25;
static const double routeRetryDelay = 0.25;
static const double stuckDelay = 0.4;
static const double avoidCellDelay = 0.75;

void base_init(int fieldX, int fieldY)
{
    gBase.width = 64.0f;
    gBase.height = 64.0f;
    gBase.x = fieldX + (GRID_SIZE / 2) * CELL_SIZE + CELL_SIZE / 2.0f;
    gBase.y = fieldY + (GRID_SIZE - 1) * CELL_SIZE + CELL_SIZE / 2.0f;
    gBase.hp = 3;
    gBase.alive = 1;
}

int base_is_destroyed(void)
{
    return !gBase.alive;
}

static float bot_speed(BotType type)
{
    switch (type) {
        case BOT_HOUND:
            return BOT_SPEED_HOUND;
        case BOT_HUNTER:
            return BOT_SPEED_HUNTER;
        case BOT_ARMORED:
            return BOT_SPEED_ARMORED;
        default:
            return BOT_SPEED_NORMAL;
    }
}

static PFPoint cell_at(float x, float y)
{
    return (PFPoint){(int)floorf((x - fieldX) / CELL_SIZE),
                     (int)floorf((y - fieldY) / CELL_SIZE)};
}

static float cell_center(int cell, int origin)
{
    return origin + (cell + 0.5f) * CELL_SIZE;
}

static int in_grid(int x, int y)
{
    return x >= 0 && x < GRID_SIZE && y >= 0 && y < GRID_SIZE;
}

static AttackTarget base_target(void)
{
    return (AttackTarget){gBase.x, gBase.y, gBase.width, gBase.height, BULLET_HIT_BASE};
}

static AttackTarget player_target(void)
{
    return (AttackTarget){player.x, player.y, PLAYER_SIZE, PLAYER_SIZE, BULLET_HIT_PLAYER};
}

static int aim_shot(float x, float y, AttackTarget target, Bullet* shot, float* duration)
{
    float dx = target.x - x;
    float dy = target.y - y;
    float forward;
    float dirX = 0.0f;
    float dirY = 0.0f;
    if (fabsf(dx) >= fabsf(dy)) {
        if (fabsf(dy) >= (target.height + BULLET_HEIGHT) / 2.0f)
            return 0;
        dirX = dx > 0.0f ? 1.0f : -1.0f;
        forward = fabsf(dx);
    } else {
        if (fabsf(dx) >= (target.width + BULLET_HEIGHT) / 2.0f)
            return 0;
        dirY = dy > 0.0f ? 1.0f : -1.0f;
        forward = fabsf(dy);
    }
    if (forward < BOT_SIZE / 2.0f)
        return 0;

    *shot = (Bullet){.x = x + dirX * BOT_SIZE / 2.0f,
                     .y = y + dirY * BOT_SIZE / 2.0f,
                     .dirX = dirX, .dirY = dirY, .active = 1};
    *duration = (forward - BOT_SIZE / 2.0f) / BULLET_SPEED;
    return 1;
}

static int shot_ready(const Bot* bot, double currentTime)
{
    float delay = bot->type == BOT_ARMORED ? BOT_ARMORED_SHOOT_DELAY : BOT_SHOOT_DELAY;
    return !bot->b_bullet.active && currentTime - bot->b_bullet.lastShootTime >= delay;
}

static void fire(Bot* bot, Bullet shot, double currentTime)
{
    shot.lastShootTime = currentTime;
    bot->b_bullet = shot;
    bot->faceX = shot.dirX;
    bot->faceY = shot.dirY;
    sound_play("bot_shoot");
}

static int attack_line(const Bullet* shot, int index, float duration,
                       BulletHitType target)
{
    BulletHit hit = find_bullet_hit(shot, index, duration);
    return hit.type == target ||
           (hit.type == BULLET_HIT_WOOD && bullet_line_clear_of_walls(shot, duration));
}

static void try_attack(Bot* bot, int index, AttackTarget target, double currentTime)
{
    if (!shot_ready(bot, currentTime))
        return;

    Bullet shot;
    float duration;
    if (aim_shot(bot->x, bot->y, target, &shot, &duration) &&
        attack_line(&shot, index, duration, target.type))
        fire(bot, shot, currentTime);
}

static int spawn_next_bot(const Spawner* spawnPoints, int spawnCount, double currentTime)
{
    Bot* slot = NULL;
    for (int i = 0; i < MAX_BOTS; i++) {
        Bot* bot = &bots[i];
        if (bot->active || (bot->deathTime != 0.0 &&
                            currentTime - bot->deathTime < BOT_SPAWN_INTERVAL))
            continue;
        slot = bot;
        break;
    }
    if (!slot)
        return 0;

    const Level* level = &levels[currentLevelIndex];
    const BotWave* wave = &level->botQueue[botQueueIndex];
    int preferred = wave->spawnPointIndex;
    if (preferred < 0 || preferred >= spawnCount)
        preferred = 0;

    for (int offset = 0; offset < spawnCount; offset++) {
        Spawner spawn = spawnPoints[(preferred + offset) % spawnCount];
        if (!tank_can_move(spawn.x, spawn.y, BOT_SIZE, SPAWNING_BOT_ENTITY))
            continue;

        *slot = (Bot){.b_bullet = {.lastShootTime = currentTime},
                      .x = spawn.x, .y = spawn.y, .faceY = -1.0f,
                      .speed = bot_speed(wave->type), .active = 1,
                      .invincibleTimer = INVINCIBLE_DURATION,
                      .lastMoveTime = currentTime, .type = wave->type,
                      .hp = wave->type == BOT_ARMORED ? 3 : 1,
                      .targetCellX = -1, .targetCellY = -1,
                      .lastAnimTime = currentTime, .lastDirChangeTime = currentTime};
        botQueueIndex++;
        return 1;
    }
    return 0;
}

static void block_occupied_cells(unsigned char* blocked, float x, float y,
                                 float width, float height)
{
    PFPoint center = cell_at(x, y);
    for (int row = center.y - 1; row <= center.y + 1; row++) {
        for (int col = center.x - 1; col <= center.x + 1; col++) {
            if (in_grid(col, row) &&
                fabsf(cell_center(col, fieldX) - x) < (BOT_SIZE + width) / 2.0f &&
                fabsf(cell_center(row, fieldY) - y) < (BOT_SIZE + height) / 2.0f)
                blocked[row * GRID_SIZE + col] = 1;
        }
    }
}

static PFPoint path_to_attack(PFPoint start, AttackTarget target, int index,
                              const unsigned char* blocked)
{
    unsigned char goals[PF_MAX_NODES] = {0};
    for (int y = 0; y < GRID_SIZE; y++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            int cell = y * GRID_SIZE + x;
            int tile = map[y][x];
            if (blocked[cell] || tile == 2 || tile == 3 || tile == 5)
                continue;
            Bullet shot;
            float duration;
            if (!aim_shot(cell_center(x, fieldX), cell_center(y, fieldY), target,
                          &shot, &duration))
                continue;
            if (attack_line(&shot, index, duration, target.type))
                goals[cell] = 1;
        }
    }
    return pathfind_attack_step(start, goals, blocked);
}

static PFPoint choose_next_cell(const Bot* bot, int index, PFPoint start,
                                double currentTime)
{
    unsigned char blocked[PF_MAX_NODES] = {0};
    block_occupied_cells(blocked, gBase.x, gBase.y, gBase.width, gBase.height);
    if (!player.dead)
        block_occupied_cells(blocked, player.x, player.y, PLAYER_SIZE, PLAYER_SIZE);
    for (int i = 0; i < MAX_BOTS; i++) {
        if (i != index && bots[i].active)
            block_occupied_cells(blocked, bots[i].x, bots[i].y, BOT_SIZE, BOT_SIZE);
    }
    if (currentTime < bot->avoidCellUntil &&
        in_grid(bot->avoidedCellX, bot->avoidedCellY))
        blocked[bot->avoidedCellY * GRID_SIZE + bot->avoidedCellX] = 1;

    if (bot->type == BOT_HUNTER && !player.dead) {
        PFPoint next = path_to_attack(start, player_target(), index, blocked);
        if (next.x >= 0)
            return next;
    }

    if (bot->type == BOT_HOUND && !player.dead) {
        PFPoint playerCell = cell_at(player.x, player.y);
        if (abs(start.x - playerCell.x) > 2 || abs(start.y - playerCell.y) > 2) {
            unsigned char preferred[PF_MAX_NODES];
            memcpy(preferred, blocked, sizeof(preferred));
            for (int y = playerCell.y - 2; y <= playerCell.y + 2; y++)
                for (int x = playerCell.x - 2; x <= playerCell.x + 2; x++)
                    if (in_grid(x, y))
                        preferred[y * GRID_SIZE + x] = 1;
            PFPoint next = path_to_attack(start, base_target(), index, preferred);
            if (next.x >= 0)
                return next;
        }
    }
    return path_to_attack(start, base_target(), index, blocked);
}

static void clear_waypoint(Bot* bot)
{
    bot->targetCellX = -1;
    bot->targetCellY = -1;
    bot->dirX = 0.0f;
    bot->dirY = 0.0f;
}

static void avoid_waypoint(Bot* bot, double currentTime)
{
    bot->avoidedCellX = bot->targetCellX;
    bot->avoidedCellY = bot->targetCellY;
    bot->avoidCellUntil = currentTime + avoidCellDelay;
    bot->nextRouteTime = currentTime + routeRetryDelay;
    clear_waypoint(bot);
}

static void clear_wood_on_route(Bot* bot, int index, double currentTime)
{
    bot->dirX = 0.0f;
    bot->dirY = 0.0f;
    if (!shot_ready(bot, currentTime))
        return;

    int x = bot->targetCellX;
    int y = bot->targetCellY;
    const Wood* wood = &woods[y][x];
    AttackTarget target = {wood->x, wood->y, wood->width, wood->height, BULLET_HIT_WOOD};
    Bullet shot;
    float duration;
    if (aim_shot(bot->x, bot->y, target, &shot, &duration)) {
        BulletHit hit = find_bullet_hit(&shot, index, duration);
        if (hit.type == BULLET_HIT_WOOD && hit.target == y * GRID_SIZE + x) {
            fire(bot, shot, currentTime);
            return;
        }
    }
    avoid_waypoint(bot, currentTime);
}

static void move_bot(Bot* bot, int index, float step, double currentTime)
{
    if (bot->targetCellX < 0) {
        if (currentTime < bot->nextRouteTime)
            return;
        PFPoint start = cell_at(bot->x, bot->y);
        PFPoint next = choose_next_cell(bot, index, start, currentTime);
        if (next.x < 0 || (bot->x == cell_center(next.x, fieldX) &&
                           bot->y == cell_center(next.y, fieldY))) {
            bot->nextRouteTime = currentTime + routeRetryDelay;
            return;
        }
        bot->targetCellX = next.x;
        bot->targetCellY = next.y;
        bot->lastMoveTime = currentTime;
    }

    if (map[bot->targetCellY][bot->targetCellX] == 5) {
        clear_wood_on_route(bot, index, currentTime);
        return;
    }

    float targetX = cell_center(bot->targetCellX, fieldX);
    float targetY = cell_center(bot->targetCellY, fieldY);
    float maxTravel = bot->speed * step;
    float dx = targetX - bot->x;
    float dy = targetY - bot->y;
    float moveX = fminf(maxTravel, fmaxf(-maxTravel, dx));
    float moveY = dx == 0.0f ? fminf(maxTravel, fmaxf(-maxTravel, dy)) : 0.0f;
    float nextX = bot->x + moveX;
    float nextY = bot->y + moveY;
    if (!tank_can_move(nextX, nextY, BOT_SIZE, index)) {
        if (currentTime - bot->lastMoveTime >= stuckDelay)
            avoid_waypoint(bot, currentTime);
        return;
    }

    float dirX = (float)((moveX > 0.0f) - (moveX < 0.0f));
    float dirY = (float)((moveY > 0.0f) - (moveY < 0.0f));
    if (dirX != bot->dirX || dirY != bot->dirY)
        bot->lastDirChangeTime = currentTime;
    bot->x = nextX;
    bot->y = nextY;
    bot->dirX = bot->faceX = dirX;
    bot->dirY = bot->faceY = dirY;
    bot->lastMoveTime = currentTime;
    if (nextX == targetX && nextY == targetY)
        clear_waypoint(bot);
}

void bots_reset_wave(void)
{
    nextSpawnTime = 0.0;
    botQueueIndex = 0;
    memset(bots, 0, sizeof(bots));
}

void bots_update(float deltaTime, double currentTime, const Spawner* spawnPoints,
                 int spawnCount)
{
    if (!gBase.alive)
        return;
    if (spawnCount > 0 && botQueueIndex < levels[currentLevelIndex].botCount &&
        currentTime >= nextSpawnTime) {
        int spawned = spawn_next_bot(spawnPoints, spawnCount, currentTime);
        nextSpawnTime = currentTime + (spawned ? BOT_SPAWN_INTERVAL : spawnRetryDelay);
    }

    for (int i = 0; i < MAX_BOTS; i++) {
        Bot* bot = &bots[i];
        if (!bot->active)
            continue;

        bot->invincibleTimer = fmaxf(0.0f, bot->invincibleTimer - deltaTime);
        if (bot->flashTimer > 0)
            bot->flashTimer--;

        move_bot(bot, i, deltaTime, currentTime);
        if (bot->type != BOT_HOUND && !player.dead &&
            currentTime - bot->lastDirChangeTime >= BOT_TURN_DELAY)
            try_attack(bot, i, player_target(), currentTime);
        try_attack(bot, i, base_target(), currentTime);

        if (bot->dirX == 0.0f && bot->dirY == 0.0f) {
            bot->animFrame = 0;
        } else if (currentTime - bot->lastAnimTime >= 0.15) {
            bot->animFrame = (bot->animFrame + 1) % 4;
            bot->lastAnimTime = currentTime;
        }
    }
}
