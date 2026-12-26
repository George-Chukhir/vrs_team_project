#include "occupancy.h"

static struct
{
    uint16_t loadedBelowMm;
    uint16_t freeAboveMm;
    OccupancyState state;
    uint32_t lastValidMs;
} cells[] =
{
    {.loadedBelowMm = 150, .freeAboveMm = 180},
    {.loadedBelowMm = 150, .freeAboveMm = 180},
};

enum { 
    STALE_MS = 300,
    CELL_COUNT = sizeof cells / sizeof cells[0]
};

void Occupancy_Expire(uint32_t nowMs)
{
    for (unsigned i = 0; i < CELL_COUNT; ++i)
    {
        if (nowMs - cells[i].lastValidMs >= STALE_MS)
            cells[i].state = OCCUPANCY_UNKNOWN;
    }
}

void Occupancy_Update(uint8_t cell, uint16_t distanceMm, uint32_t nowMs)
{
    if (cell == 0 || cell > CELL_COUNT)
        return;

    unsigned i = cell - 1U;
    cells[i].lastValidMs = nowMs;

    if (distanceMm < cells[i].loadedBelowMm)
        cells[i].state = OCCUPANCY_LOADED;
    else if (distanceMm > cells[i].freeAboveMm)
        cells[i].state = OCCUPANCY_FREE;
}

OccupancyState Occupancy_GetState(uint8_t cell)
{
    if (cell == 0 || cell > CELL_COUNT)
        return OCCUPANCY_UNKNOWN;

    return cells[cell - 1U].state;
}
