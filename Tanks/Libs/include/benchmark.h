#ifndef BENCHMARK_H
#define BENCHMARK_H

#include <bots.h>

#define BENCHMARK_BOT_COUNT 24

typedef struct {
    unsigned int pathQueries;
    unsigned int teleports;
    double pathSeconds;
} BenchmarkStats;

int benchmark_reset(void);
void benchmark_update(float step, double simulationTime, BenchmarkStats* stats);
const Bot* benchmark_bots(void);
void benchmark_shift_view(int dx, int dy);

#endif
