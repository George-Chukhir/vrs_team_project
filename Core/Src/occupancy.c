#include "occupancy.h"

static struct
{
    uint16_t loadedBelowMm;
    uint16_t freeAboveMm;
    OccupancyState state;
    OccupancyState candidate;
    uint8_t consecutive;
    uint32_t lastValidMs;
} cells[] =
{
    {.loadedBelowMm = 150, .freeAboveMm = 180},
    {.loadedBelowMm = 150, .freeAboveMm = 180},
};

enum
{
    REQUIRED_SAMPLES = 3,
    STALE_MS = 300,
    CELL_COUNT = sizeof cells / sizeof cells[0]
};

void Occupancy_Expire(uint32_t nowMs)
{
    for (unsigned i = 0; i < CELL_COUNT; ++i)
    {
        if (nowMs - cells[i].lastValidMs >= STALE_MS)
        {
            cells[i].state = OCCUPANCY_UNKNOWN;
            cells[i].consecutive = 0;
        }
    }
}

void Occupancy_InvalidSample(uint8_t cell)
{
    if (cell >= 1 && cell <= CELL_COUNT)
        cells[cell - 1U].consecutive = 0;
}

void Occupancy_Update(uint8_t cell, uint16_t distanceMm, uint32_t nowMs)
{
    if (cell == 0 || cell > CELL_COUNT)
        return;

    unsigned i = cell - 1U;
    cells[i].lastValidMs = nowMs;

    OccupancyState target = cells[i].state;

    if (distanceMm < cells[i].loadedBelowMm)
        target = OCCUPANCY_LOADED;
    else if (distanceMm > cells[i].freeAboveMm)
        target = OCCUPANCY_FREE;

    if (target == cells[i].state)
    {
        cells[i].consecutive = 0;
        return;
    }

    if (target != cells[i].candidate)
    {
        cells[i].candidate = target;
        cells[i].consecutive = 0;
    }

    if (++cells[i].consecutive >= REQUIRED_SAMPLES)
    {
        cells[i].state = target;
        cells[i].consecutive = 0;
    }
}

OccupancyState Occupancy_GetState(uint8_t cell)
{
    if (cell == 0 || cell > CELL_COUNT)
        return OCCUPANCY_UNKNOWN;

    return cells[cell - 1U].state;
}
