#include <player.h>
#include <collision.h>
#include "sound.h"

Player player;
Spawner sp_player;
float gPlayerDirX = 0.0f;
float gPlayerDirY = -1.0f;

void player_update(PlayerInput input, float deltaTime, double currentTime, int fieldX,
                   int fieldY, int fieldSize)
{
    if (!player.dead) {
        float dx = (float)input.moveX;
        float dy = (float)input.moveY;

        if (dx != 0.0f || dy != 0.0f) {
            gPlayerDirX = dx;
            gPlayerDirY = dy;
            if (currentTime - player.lastAnimTime >= 0.15) {
                player.animFrame = (player.animFrame + 1) % 4;
                player.lastAnimTime = currentTime;
            }

            if (!player.p_bullet.active) {
                if (dx != 0.0f) {
                    player.p_bullet.dirX = (dx > 0) ? 1.0f : -1.0f;
                    player.p_bullet.dirY = 0.0f;
                } else {
                    player.p_bullet.dirX = 0.0f;
                    player.p_bullet.dirY = (dy > 0) ? 1.0f : -1.0f;
                }
            }

            float newX = player.x + dx * PLAYER_SPEED * deltaTime;
            if (!check_rect_collision_with_map(COLLISION_PLAYER, newX, player.y,
                                               PLAYER_SIZE, PLAYER_SIZE, 0, 0,
                                               currentTime))
                player.x = newX;

            float newY = player.y + dy * PLAYER_SPEED * deltaTime;
            if (!check_rect_collision_with_map(COLLISION_PLAYER, player.x, newY,
                                               PLAYER_SIZE, PLAYER_SIZE, 0, 0,
                                               currentTime))
                player.y = newY;
        } else {
            player.animFrame = 0;
        }

        float half = PLAYER_SIZE / 2.0f;
        if (player.x < fieldX + half)
            player.x = fieldX + half;
        if (player.x > fieldX + fieldSize - half)
            player.x = fieldX + fieldSize - half;
        if (player.y < fieldY + half)
            player.y = fieldY + half;
        if (player.y > fieldY + fieldSize - half)
            player.y = fieldY + fieldSize - half;

        if (input.shoot) {
            if (!player.p_bullet.active &&
                currentTime - player.p_bullet.lastShootTime >= PLAYER_SHOOT_DELAY) {
                player.p_bullet.active = 1;
                if (player.p_bullet.dirX != 0) {
                    player.p_bullet.x =
                        player.x + player.p_bullet.dirX * PLAYER_SIZE / 2.0f;
                    player.p_bullet.y = player.y;
                } else {
                    player.p_bullet.x = player.x;
                    player.p_bullet.y =
                        player.y + player.p_bullet.dirY * PLAYER_SIZE / 2.0f;
                }
                player.p_bullet.lastShootTime = currentTime;
                sound_play("player_shoot");
            }
        }
    }

    if (player.invincibleTimer > 0.0f) {
        player.invincibleTimer -= deltaTime;
        if (player.invincibleTimer < 0.0f)
            player.invincibleTimer = 0.0f;
    }

    bullet_update(&player.p_bullet, COLLISION_PLAYER_BULLET, deltaTime, currentTime,
                  fieldX, fieldY, fieldSize);
}
