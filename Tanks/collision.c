#include <math.h>

#include <bots.h>
#include <collision.h>
#include <levels.h>
#include <map.h>
#include <player.h>
#include <score.h>
#include "sound.h"

typedef struct {
    float x, y;
    float halfWidth, halfHeight;
} Aabb;

typedef struct {
    int left, right, top, bottom;
} CellRange;

static Aabb bounds(float x, float y, float width, float height)
{
    return (Aabb){x, y, width / 2.0f, height / 2.0f};
}

static Aabb bullet_bounds(const Bullet* bullet)
{
    if (bullet->dirX != 0.0f)
        return bounds(bullet->x, bullet->y, BULLET_WIDTH, BULLET_HEIGHT);
    return bounds(bullet->x, bullet->y, BULLET_HEIGHT, BULLET_WIDTH);
}

static Aabb tile_bounds(int x, int y)
{
    return bounds(fieldX + (x + 0.5f) * CELL_SIZE,
                  fieldY + (y + 0.5f) * CELL_SIZE, CELL_SIZE, CELL_SIZE);
}

static Aabb wood_bounds(int x, int y)
{
    const Wood* wood = &woods[y][x];
    return bounds(wood->x, wood->y, wood->width, wood->height);
}

static int boxes_overlap(Aabb a, Aabb b)
{
    return fabsf(a.x - b.x) < a.halfWidth + b.halfWidth &&
           fabsf(a.y - b.y) < a.halfHeight + b.halfHeight;
}

static int inside_field(Aabb box)
{
    return box.x - box.halfWidth >= fieldX &&
           box.x + box.halfWidth <= fieldX + FIELD_SIZE &&
           box.y - box.halfHeight >= fieldY &&
           box.y + box.halfHeight <= fieldY + FIELD_SIZE;
}

static int clamp_cell(float index)
{
    return (int)fmaxf(0.0f, fminf(GRID_SIZE - 1, index));
}

static CellRange covered_cells(Aabb box, float dx, float dy)
{
    float left = box.x + fminf(0.0f, dx) - box.halfWidth - fieldX;
    float right = box.x + fmaxf(0.0f, dx) + box.halfWidth - fieldX;
    float top = box.y + fminf(0.0f, dy) - box.halfHeight - fieldY;
    float bottom = box.y + fmaxf(0.0f, dy) + box.halfHeight - fieldY;
    return (CellRange){clamp_cell(ceilf(left / CELL_SIZE) - 1.0f),
                       clamp_cell(floorf(right / CELL_SIZE)),
                       clamp_cell(ceilf(top / CELL_SIZE) - 1.0f),
                       clamp_cell(floorf(bottom / CELL_SIZE))};
}

static int tank_hits_map(Aabb tank)
{
    if (!inside_field(tank))
        return 1;

    CellRange cells = covered_cells(tank, 0.0f, 0.0f);
    for (int y = cells.top; y <= cells.bottom; y++) {
        for (int x = cells.left; x <= cells.right; x++) {
            int tile = map[y][x];
            if ((tile == 2 || tile == 3) && boxes_overlap(tank, tile_bounds(x, y)))
                return 1;
            if (tile == 5 && boxes_overlap(tank, wood_bounds(x, y)))
                return 1;
        }
    }
    return 0;
}

static int tank_hits_objects(Aabb tank, int botIndex)
{
    if (gBase.alive &&
        boxes_overlap(tank, bounds(gBase.x, gBase.y, gBase.width, gBase.height)))
        return 1;
    if (botIndex != PLAYER_ENTITY && !player.dead &&
        boxes_overlap(tank, bounds(player.x, player.y, PLAYER_SIZE, PLAYER_SIZE)))
        return 1;

    for (int i = 0; i < MAX_BOTS; i++) {
        if (i != botIndex && bots[i].active &&
            boxes_overlap(tank, bounds(bots[i].x, bots[i].y, BOT_SIZE, BOT_SIZE)))
            return 1;
    }
    return 0;
}

int tank_can_move(float x, float y, float size, int botIndex)
{
    Aabb tank = bounds(x, y, size, size);
    return !tank_hits_map(tank) && !tank_hits_objects(tank, botIndex);
}

static int clip_axis(float offset, float velocity, float extent,
                     float* enter, float* leave)
{
    if (velocity == 0.0f)
        return fabsf(offset) < extent;

    float a = (-extent - offset) / velocity;
    float b = (extent - offset) / velocity;
    *enter = fmaxf(*enter, fminf(a, b));
    *leave = fminf(*leave, fmaxf(a, b));
    return *enter < *leave;
}

static int swept_contact(Aabb moving, float vx, float vy, Aabb target,
                         float duration, float* time)
{
    float enter = -INFINITY;
    float leave = INFINITY;
    if (!clip_axis(moving.x - target.x, vx, moving.halfWidth + target.halfWidth,
                   &enter, &leave) ||
        !clip_axis(moving.y - target.y, vy, moving.halfHeight + target.halfHeight,
                   &enter, &leave) || leave <= 0.0f || enter > duration)
        return 0;

    *time = fmaxf(0.0f, enter);
    return 1;
}

static void record_hit(BulletHit* hit, BulletHitType type, int target, float time)
{
    if (time < hit->time || (time == hit->time && hit->type == BULLET_HIT_NONE))
        *hit = (BulletHit){type, time, target};
}

static void test_bullet_target(Aabb shot, float vx, float vy, Aabb target,
                               BulletHitType type, int index, BulletHit* hit)
{
    float time;
    if (swept_contact(shot, vx, vy, target, hit->time, &time))
        record_hit(hit, type, index, time);
}

static float field_exit_time(Aabb shot, float vx, float vy)
{
    if (!inside_field(shot))
        return 0.0f;

    float xTime = INFINITY;
    float yTime = INFINITY;
    if (vx > 0.0f)
        xTime = (fieldX + FIELD_SIZE - shot.halfWidth - shot.x) / vx;
    else if (vx < 0.0f)
        xTime = (fieldX + shot.halfWidth - shot.x) / vx;
    if (vy > 0.0f)
        yTime = (fieldY + FIELD_SIZE - shot.halfHeight - shot.y) / vy;
    else if (vy < 0.0f)
        yTime = (fieldY + shot.halfHeight - shot.y) / vy;
    return fminf(xTime, yTime);
}

static void find_bullet_map_hit(Aabb shot, float vx, float vy, int includeWood,
                                BulletHit* hit)
{
    record_hit(hit, BULLET_HIT_SOLID, 0, field_exit_time(shot, vx, vy));
    CellRange cells = covered_cells(shot, vx * hit->time, vy * hit->time);
    for (int y = cells.top; y <= cells.bottom; y++) {
        for (int x = cells.left; x <= cells.right; x++) {
            if (map[y][x] == 2) {
                test_bullet_target(shot, vx, vy, tile_bounds(x, y),
                                   BULLET_HIT_SOLID, 0, hit);
            } else if (includeWood && map[y][x] == 5) {
                test_bullet_target(shot, vx, vy, wood_bounds(x, y),
                                   BULLET_HIT_WOOD, y * GRID_SIZE + x, hit);
            }
        }
    }
}

static void find_bullet_object_hit(Aabb shot, float vx, float vy, int owner,
                                   BulletHit* hit)
{
    if (owner == PLAYER_ENTITY) {
        for (int i = 0; i < MAX_BOTS; i++) {
            if (bots[i].active && bots[i].invincibleTimer <= 0.0f) {
                Aabb bot = bounds(bots[i].x, bots[i].y, BOT_SIZE, BOT_SIZE);
                test_bullet_target(shot, vx, vy, bot, BULLET_HIT_BOT, i, hit);
            }
        }
        return;
    }

    if (!player.dead) {
        Aabb target = bounds(player.x, player.y, PLAYER_SIZE, PLAYER_SIZE);
        test_bullet_target(shot, vx, vy, target, BULLET_HIT_PLAYER, 0, hit);
    }
    if (gBase.alive) {
        Aabb base = bounds(gBase.x, gBase.y, gBase.width, gBase.height);
        test_bullet_target(shot, vx, vy, base, BULLET_HIT_BASE, 0, hit);
    }
}

BulletHit find_bullet_hit(const Bullet* bullet, int owner, float duration)
{
    Aabb shot = bullet_bounds(bullet);
    float vx = bullet->dirX * BULLET_SPEED;
    float vy = bullet->dirY * BULLET_SPEED;
    BulletHit hit = {BULLET_HIT_NONE, duration, 0};
    find_bullet_map_hit(shot, vx, vy, 1, &hit);
    find_bullet_object_hit(shot, vx, vy, owner, &hit);
    return hit;
}

int bullet_line_clear_of_walls(const Bullet* bullet, float duration)
{
    BulletHit hit = {BULLET_HIT_NONE, duration, 0};
    find_bullet_map_hit(bullet_bounds(bullet), bullet->dirX * BULLET_SPEED,
                        bullet->dirY * BULLET_SPEED, 0, &hit);
    return hit.type == BULLET_HIT_NONE;
}

int find_bullet_pair_hit(const Bullet* a, const Bullet* b, float duration, float* time)
{
    return swept_contact(bullet_bounds(a), (a->dirX - b->dirX) * BULLET_SPEED,
                         (a->dirY - b->dirY) * BULLET_SPEED, bullet_bounds(b),
                         duration, time);
}

static void damage_wood(int cell, const Bullet* bullet, int playerShot)
{
    int x = cell % GRID_SIZE;
    int y = cell / GRID_SIZE;
    Wood* wood = &woods[y][x];
    if (bullet->dirX != 0.0f) {
        wood->width -= 16;
        wood->x += bullet->dirX * 8.0f;
        if (playerShot && bullet->dirX > 0.0f)
            wood->uv_u += 16.0f / 64.0f;
    } else {
        wood->height -= 16;
        wood->y += bullet->dirY * 8.0f;
        if (playerShot && bullet->dirY < 0.0f)
            wood->uv_v += 16.0f / 64.0f;
    }
    if (wood->width <= 0.0f || wood->height <= 0.0f) {
        map[y][x] = 0;
        sound_play("wood_break");
    }
    woodGeometryRevision++;
}

static void damage_bot(int index, double currentTime)
{
    Bot* bot = &bots[index];
    bot->hp--;
    bot->flashTimer = 10;
    if (bot->hp <= 0) {
        score_add_kill(bot->type);
        levels[currentLevelIndex].botCurrent--;
        bot->active = 0;
        bot->b_bullet.active = 0;
        bot->deathTime = currentTime;
        sound_play("bot_destroy");
    } else {
        bot->invincibleTimer = 0.5f;
        sound_play("hit_armor");
    }
}

static void damage_player(void)
{
    if (player.invincibleTimer > 0.0f)
        return;

    player.lives--;
    sound_play("player_death");
    if (player.lives <= 0) {
        player.dead = 1;
    } else {
        player.x = sp_player.x;
        player.y = sp_player.y;
        player.invincibleTimer = INVINCIBLE_DURATION;
    }
}

void apply_bullet_hit(const Bullet* bullet, int owner, BulletHit hit,
                      double currentTime)
{
    switch (hit.type) {
        case BULLET_HIT_WOOD:
            damage_wood(hit.target, bullet, owner == PLAYER_ENTITY);
            break;
        case BULLET_HIT_BOT:
            damage_bot(hit.target, currentTime);
            break;
        case BULLET_HIT_PLAYER:
            damage_player();
            break;
        case BULLET_HIT_BASE:
            gBase.hp--;
            if (gBase.hp <= 0)
                gBase.alive = 0;
            break;
        case BULLET_HIT_SOLID:
        case BULLET_HIT_NONE:
            break;
    }
}
