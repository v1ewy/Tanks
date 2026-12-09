#ifndef MAP_H
#define MAP_H

#define GRID_SIZE 13
#define CELL_SIZE 64
#define BLOCK_SIZE 64
#define FIELD_SIZE 832

typedef struct {
    float x, y;
    float width, height;
    float uv_u, uv_v;
} Wood;

typedef struct {
    float x, y;
} Spawner;

extern int map[GRID_SIZE][GRID_SIZE];
extern Wood woods[GRID_SIZE][GRID_SIZE];
extern unsigned int mapGeometryRevision;
extern unsigned int woodGeometryRevision;
extern int fieldX, fieldY;

#endif
