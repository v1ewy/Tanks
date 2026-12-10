#include <pathfinding.h>
#include <map.h>
#include <string.h>

enum { PF_CLOSED = -1, PF_UNSEEN = 0 };

typedef struct {
    float g, f;
    int parent;
    int heapIndex;
} PFNode;

typedef struct {
    int cells[PF_MAX_NODES + 1];
    int count;
} PFHeap;

typedef struct {
    PFPoint min, max;
    const unsigned char* cells;
} PFGoals;

static PFNode nodes[PF_MAX_NODES];

static int has_priority(int left, int right)
{
    return nodes[left].f < nodes[right].f ||
           (nodes[left].f == nodes[right].f && left < right);
}

static void set_heap_cell(PFHeap* heap, int index, int cell)
{
    heap->cells[index] = cell;
    nodes[cell].heapIndex = index;
}

static void heap_push_or_decrease(PFHeap* heap, int cell)
{
    int index = nodes[cell].heapIndex;
    if (index == PF_UNSEEN)
        index = ++heap->count;

    while (index > 1 && has_priority(cell, heap->cells[index / 2])) {
        set_heap_cell(heap, index, heap->cells[index / 2]);
        index /= 2;
    }
    set_heap_cell(heap, index, cell);
}

static int heap_pop_min(PFHeap* heap)
{
    int minimum = heap->cells[1];
    int last = heap->cells[heap->count--];
    int index = 1;

    while (2 * index <= heap->count) {
        int child = 2 * index;
        if (child < heap->count &&
            has_priority(heap->cells[child + 1], heap->cells[child]))
            child++;
        if (!has_priority(heap->cells[child], last))
            break;
        set_heap_cell(heap, index, heap->cells[child]);
        index = child;
    }
    if (heap->count > 0)
        set_heap_cell(heap, index, last);
    nodes[minimum].heapIndex = PF_CLOSED;
    return minimum;
}

static float tile_cost(int x, int y, int canBreakWood)
{
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE)
        return 1e9f;

    int t = map[y][x];
    if (t == 2)
        return 1e9f;
    if (t == 3)
        return 1e9f;
    if (t == 5)
        return canBreakWood ? 10.0f : 1e9f;
    if (t == 4)
        return 1.0f;
    return 1.0f;
}

static float heuristic(int x, int y, PFGoals goals)
{
    int dx = x < goals.min.x ? goals.min.x - x : (x > goals.max.x ? x - goals.max.x : 0);
    int dy = y < goals.min.y ? goals.min.y - y : (y > goals.max.y ? y - goals.max.y : 0);
    return (float)(dx + dy);
}

static int in_grid(PFPoint point)
{
    return point.x >= 0 && point.x < GRID_SIZE && point.y >= 0 && point.y < GRID_SIZE;
}

static PFPoint search(PFPoint from, PFGoals goals, const unsigned char* blocked,
                      int canBreakWood)
{
    PFPoint fail = {-1, -1};
    memset(nodes, 0, sizeof(nodes));
    int start = from.y * GRID_SIZE + from.x;
    int singleGoal = goals.min.y * GRID_SIZE + goals.min.x;
    PFHeap open;
    open.count = 0;
    nodes[start].f = heuristic(from.x, from.y, goals);
    heap_push_or_decrease(&open, start);

    int dx4[] = {1, -1, 0, 0};
    int dy4[] = {0, 0, -1, 1};

    while (open.count > 0) {
        int cell = heap_pop_min(&open);
        int isGoal = goals.cells ? goals.cells[cell] : cell == singleGoal;
        if (isGoal && (!blocked || !blocked[cell])) {
            while (cell != start && nodes[cell].parent != start)
                cell = nodes[cell].parent;
            return (PFPoint){cell % GRID_SIZE, cell / GRID_SIZE};
        }

        int cx = cell % GRID_SIZE;
        int cy = cell / GRID_SIZE;
        for (int d = 0; d < 4; d++) {
            int nx = cx + dx4[d];
            int ny = cy + dy4[d];

            if (nx < 0 || nx >= GRID_SIZE || ny < 0 || ny >= GRID_SIZE)
                continue;
            int next = ny * GRID_SIZE + nx;
            PFNode* node = &nodes[next];
            if (node->heapIndex == PF_CLOSED || (blocked && blocked[next]))
                continue;

            float cost = tile_cost(nx, ny, canBreakWood);
            if (cost >= 1e8f)
                continue;

            float newG = nodes[cell].g + cost;

            if (node->heapIndex == PF_UNSEEN || newG < node->g) {
                node->g = newG;
                node->f = newG + heuristic(nx, ny, goals);
                node->parent = cell;
                heap_push_or_decrease(&open, next);
            }
        }
    }

    return fail;
}

PFPoint pathfind_next_step(int fromX, int fromY, int toX, int toY, int canBreakWood)
{
    PFPoint from = {fromX, fromY};
    PFPoint goal = {toX, toY};
    if (!in_grid(from) || !in_grid(goal) || (fromX == toX && fromY == toY))
        return (PFPoint){-1, -1};
    return search(from, (PFGoals){goal, goal, NULL}, NULL, canBreakWood);
}

PFPoint pathfind_attack_step(PFPoint start, const unsigned char goals[PF_MAX_NODES],
                             const unsigned char blocked[PF_MAX_NODES])
{
    PFGoals set = {{GRID_SIZE, GRID_SIZE}, {-1, -1}, goals};
    for (int i = 0; i < PF_MAX_NODES; i++) {
        if (!goals[i] || blocked[i])
            continue;
        int x = i % GRID_SIZE;
        int y = i / GRID_SIZE;
        if (x < set.min.x)
            set.min.x = x;
        if (x > set.max.x)
            set.max.x = x;
        if (y < set.min.y)
            set.min.y = y;
        if (y > set.max.y)
            set.max.y = y;
    }
    if (!in_grid(start) || set.max.x < 0)
        return (PFPoint){-1, -1};
    return search(start, set, blocked, 1);
}
