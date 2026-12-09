#include <math.h>
#include <string.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <benchmark.h>
#include <pathfinding.h>

#define BENCHMARK_SPAWN_ROWS 6

static const PFPoint goal = {GRID_SIZE / 2, GRID_SIZE - 2};
static Bot benchBots[BENCHMARK_BOT_COUNT];
static PFPoint botCells[BENCHMARK_BOT_COUNT];
static int occupied[GRID_SIZE][GRID_SIZE];
static PFPoint spawnCells[BENCHMARK_SPAWN_ROWS * GRID_SIZE];
static int spawnCount;
static int nextSpawn;

static float cell_center(int cell, int origin)
{
    return origin + (cell + 0.5f) * CELL_SIZE;
}

static int place_bot(int index, double simulationTime)
{
    for (int tried = 0; tried < spawnCount; tried++) {
        PFPoint cell = spawnCells[nextSpawn];
        nextSpawn = (nextSpawn + 1) % spawnCount;
        if (occupied[cell.y][cell.x])
            continue;

        Bot* bot = &benchBots[index];
        if (bot->active) {
            PFPoint previous = botCells[index];
            occupied[previous.y][previous.x] = 0;
        }
        botCells[index] = cell;
        occupied[cell.y][cell.x] = 1;
        bot->active = 1;
        bot->x = cell_center(cell.x, fieldX);
        bot->y = cell_center(cell.y, fieldY);
        bot->dirX = 0.0f;
        bot->dirY = 0.0f;
        bot->faceX = 0.0f;
        bot->faceY = 1.0f;
        bot->targetCellX = -1;
        bot->targetCellY = -1;
        bot->animFrame = 0;
        bot->lastAnimTime = simulationTime;
        return 1;
    }
    return 0;
}

int benchmark_reset(void)
{
    static const BotType types[] = {BOT_NORMAL, BOT_HOUND, BOT_HUNTER, BOT_ARMORED};
    memset(benchBots, 0, sizeof(benchBots));
    memset(occupied, 0, sizeof(occupied));
    spawnCount = 0;
    nextSpawn = 0;
    for (int y = 0; y < BENCHMARK_SPAWN_ROWS; y++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            if (map[y][x] == 0 || map[y][x] == 4)
                spawnCells[spawnCount++] = (PFPoint){x, y};
        }
    }
    if (spawnCount < BENCHMARK_BOT_COUNT)
        return 0;

    for (int i = 0; i < BENCHMARK_BOT_COUNT; i++) {
        benchBots[i].type = types[i % (sizeof(types) / sizeof(types[0]))];
        benchBots[i].speed = BOT_SPEED_NORMAL;
        place_bot(i, 0.0);
    }
    return 1;
}

static PFPoint plan_step(PFPoint cell, BenchmarkStats* stats)
{
    double start = stats ? glfwGetTime() : 0.0;
    PFPoint next = pathfind_next_step(cell.x, cell.y, goal.x, goal.y, 0);
    if (stats) {
        stats->pathSeconds += glfwGetTime() - start;
        stats->pathQueries++;
    }
    return next;
}

void benchmark_update(float step, double simulationTime, BenchmarkStats* stats)
{
    for (int i = 0; i < BENCHMARK_BOT_COUNT; i++) {
        Bot* bot = &benchBots[i];
        PFPoint cell = botCells[i];
        if (cell.x == goal.x && cell.y == goal.y) {
            if (place_bot(i, simulationTime) && stats)
                stats->teleports++;
            continue;
        }

        if (bot->targetCellX < 0) {
            PFPoint next = plan_step(cell, stats);
            if (next.x < 0)
                continue;
            bot->targetCellX = next.x;
            bot->targetCellY = next.y;
        }

        PFPoint target = {bot->targetCellX, bot->targetCellY};
        if (bot->dirX == 0.0f && bot->dirY == 0.0f) {
            if (occupied[target.y][target.x]) {
                bot->animFrame = 0;
                continue;
            }
            occupied[target.y][target.x] = 1;
            bot->dirX = bot->faceX = (float)(target.x - cell.x);
            bot->dirY = bot->faceY = (float)(target.y - cell.y);
        }

        float targetX = cell_center(target.x, fieldX);
        float targetY = cell_center(target.y, fieldY);
        float distance = fabsf(targetX - bot->x) + fabsf(targetY - bot->y);
        float travel = bot->speed * step;
        if (distance <= travel) {
            bot->x = targetX;
            bot->y = targetY;
            occupied[cell.y][cell.x] = 0;
            botCells[i] = target;
            bot->targetCellX = -1;
            bot->targetCellY = -1;
            bot->dirX = 0.0f;
            bot->dirY = 0.0f;
        } else {
            bot->x += travel * bot->dirX;
            bot->y += travel * bot->dirY;
        }
        if (simulationTime - bot->lastAnimTime >= 0.15) {
            bot->animFrame = (bot->animFrame + 1) % 4;
            bot->lastAnimTime = simulationTime;
        }
    }
}

const Bot* benchmark_bots(void)
{
    return benchBots;
}

void benchmark_shift_view(int dx, int dy)
{
    for (int i = 0; i < BENCHMARK_BOT_COUNT; i++) {
        if (benchBots[i].active) {
            benchBots[i].x += dx;
            benchBots[i].y += dy;
        }
    }
}
