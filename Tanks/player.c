#include <math.h>

#include <player.h>
#include <collision.h>
#include "sound.h"

Player player = {.facing = PLAYER_DIR_UP};
Spawner sp_player;

typedef struct {
    float x, y;
} DirectionVector;

static DirectionVector direction_vector(PlayerDirection direction)
{
    switch (direction) {
        case PLAYER_DIR_UP:
            return (DirectionVector){0.0f, -1.0f};
        case PLAYER_DIR_DOWN:
            return (DirectionVector){0.0f, 1.0f};
        case PLAYER_DIR_LEFT:
            return (DirectionVector){-1.0f, 0.0f};
        case PLAYER_DIR_RIGHT:
            return (DirectionVector){1.0f, 0.0f};
        case PLAYER_DIR_NONE:
        default:
            return (DirectionVector){0.0f, 0.0f};
    }
}

void player_update(PlayerInput input, float deltaTime, double currentTime, int fieldX,
                   int fieldY, int fieldSize)
{
    if (!player.dead) {
        DirectionVector move = direction_vector(input.move);

        if (move.x != 0.0f || move.y != 0.0f) {
            player.facing = input.move;
            if (currentTime - player.lastAnimTime >= 0.15) {
                player.animFrame = (player.animFrame + 1) % 4;
                player.lastAnimTime = currentTime;
            }

            float half = PLAYER_SIZE / 2.0f;
            if (move.x != 0.0f) {
                float newX = player.x + move.x * PLAYER_SPEED * deltaTime;
                newX = fmaxf(fieldX + half, fminf(fieldX + fieldSize - half, newX));
                if (tank_can_move(newX, player.y, PLAYER_SIZE, PLAYER_ENTITY))
                    player.x = newX;
            } else {
                float newY = player.y + move.y * PLAYER_SPEED * deltaTime;
                newY = fmaxf(fieldY + half, fminf(fieldY + fieldSize - half, newY));
                if (tank_can_move(player.x, newY, PLAYER_SIZE, PLAYER_ENTITY))
                    player.y = newY;
            }
        } else {
            player.animFrame = 0;
        }

        if (input.shoot && !player.p_bullet.active &&
            currentTime - player.p_bullet.lastShootTime >= PLAYER_SHOOT_DELAY) {
            DirectionVector heading = direction_vector(player.facing);
            float muzzleOffset = PLAYER_SIZE / 2.0f;
            player.p_bullet = (Bullet){.lastShootTime = currentTime,
                                       .x = player.x + heading.x * muzzleOffset,
                                       .y = player.y + heading.y * muzzleOffset,
                                       .dirX = heading.x, .dirY = heading.y, .active = 1};
            sound_play("player_shoot");
        }
    }

    if (player.invincibleTimer > 0.0f) {
        player.invincibleTimer -= deltaTime;
        if (player.invincibleTimer < 0.0f)
            player.invincibleTimer = 0.0f;
    }
}
