#ifndef PLAYER_H
#define PLAYER_H

#include "bullet.h"
#include "map.h"

#define PLAYER_SIZE 56
#define PLAYER_SPEED 175.0f
#define PLAYER_SHOOT_DELAY 0.4f
#define INVINCIBLE_DURATION 1.0f

typedef enum {
    PLAYER_DIR_NONE,
    PLAYER_DIR_UP,
    PLAYER_DIR_DOWN,
    PLAYER_DIR_LEFT,
    PLAYER_DIR_RIGHT
} PlayerDirection;

typedef struct {
    Bullet p_bullet;
    float x, y;
    PlayerDirection facing;
    int dead;
    int lives;
    float invincibleTimer;
    int animFrame;
    double lastAnimTime;
} Player;

typedef struct {
    PlayerDirection move;
    int shoot;
} PlayerInput;

extern Player player;
extern Spawner sp_player;

void player_update(PlayerInput input, float deltaTime, double currentTime, int fieldX,
                   int fieldY, int fieldSize);

#endif
