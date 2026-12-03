#ifndef PLAYER_H
#define PLAYER_H

#include "bullet.h"
#include "map.h"

#define PLAYER_SIZE 56
#define PLAYER_SPEED 175.0f
#define PLAYER_SHOOT_DELAY 0.4f
#define INVINCIBLE_DURATION 1.0f

typedef struct {
    Bullet p_bullet;
    float x, y;
    int dead;
    int lives;
    float invincibleTimer;
    int animFrame;
    double lastAnimTime;
} Player;

typedef struct {
    int moveX;
    int moveY;
    int shoot;
} PlayerInput;

extern Player player;
extern Spawner sp_player;

void player_update(PlayerInput input, float deltaTime, double currentTime, int fieldX,
                   int fieldY, int fieldSize);

#endif
