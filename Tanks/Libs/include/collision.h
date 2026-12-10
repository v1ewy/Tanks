#ifndef COLLISION_H
#define COLLISION_H

#include <bullet.h>

enum { PLAYER_ENTITY = -1, SPAWNING_BOT_ENTITY = -2 };

typedef enum {
    BULLET_HIT_NONE,
    BULLET_HIT_SOLID,
    BULLET_HIT_WOOD,
    BULLET_HIT_BOT,
    BULLET_HIT_PLAYER,
    BULLET_HIT_BASE
} BulletHitType;

typedef struct {
    BulletHitType type;
    float time;
    int target;
} BulletHit;

int tank_can_move(float x, float y, float size, int botIndex);
BulletHit find_bullet_hit(const Bullet* bullet, int owner, float duration);
int bullet_line_clear_of_walls(const Bullet* bullet, float duration);
int find_bullet_pair_hit(const Bullet* a, const Bullet* b, float duration, float* time);
void apply_bullet_hit(const Bullet* bullet, int owner, BulletHit hit,
                      double currentTime);

#endif
