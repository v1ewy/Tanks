#ifndef PATHFINDING_H
#define PATHFINDING_H

#include <map.h>

#define PF_MAX_NODES (GRID_SIZE * GRID_SIZE)

typedef struct {
    int x, y;
} PFPoint;

PFPoint pathfind_next_step(int fromX, int fromY, int toX, int toY, int canBreakWood);
PFPoint pathfind_attack_step(PFPoint start, const unsigned char goals[PF_MAX_NODES],
                             const unsigned char blocked[PF_MAX_NODES]);

#endif
