#include <bullet.h>
#include <bots.h>
#include <collision.h>
#include <player.h>

static int bullet_is_active(const Bullet* bullet)
{
    return bullet && bullet->active;
}

static void advance_bullets(Bullet* const shots[], float time)
{
    float distance = BULLET_SPEED * time;
    for (int i = 0; i <= MAX_BOTS; i++) {
        if (bullet_is_active(shots[i])) {
            shots[i]->x += shots[i]->dirX * distance;
            shots[i]->y += shots[i]->dirY * distance;
        }
    }
}

void bullets_update(float deltaTime, double currentTime)
{
    Bullet* shots[MAX_BOTS + 1] = {&player.p_bullet};
    for (int i = 0; i < MAX_BOTS; i++)
        if (bots[i].active)
            shots[i + 1] = &bots[i].b_bullet;

    float remaining = deltaTime;
    for (;;) {
        BulletHit first = {BULLET_HIT_NONE, remaining, 0};
        int shotIndex = -1;
        int opposingIndex = -1;
        for (int i = 0; i <= MAX_BOTS; i++) {
            if (!bullet_is_active(shots[i]))
                continue;
            BulletHit hit = find_bullet_hit(shots[i], i - 1, first.time);
            if (hit.type != BULLET_HIT_NONE &&
                (shotIndex < 0 || hit.time < first.time)) {
                first = hit;
                shotIndex = i;
            }
        }

        if (bullet_is_active(shots[0])) {
            for (int i = 1; i <= MAX_BOTS; i++) {
                float time;
                if (bullet_is_active(shots[i]) &&
                    find_bullet_pair_hit(shots[0], shots[i], first.time, &time) &&
                    (shotIndex < 0 || time < first.time)) {
                    first.time = time;
                    shotIndex = 0;
                    opposingIndex = i;
                }
            }
        }

        advance_bullets(shots, first.time);
        if (shotIndex < 0)
            return;

        remaining -= first.time;
        shots[shotIndex]->active = 0;
        if (opposingIndex >= 0)
            shots[opposingIndex]->active = 0;
        else
            apply_bullet_hit(shots[shotIndex], shotIndex - 1, first, currentTime);
    }
}
