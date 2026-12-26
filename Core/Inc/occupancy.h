#ifndef OCCUPANCY_H
#define OCCUPANCY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    OCCUPANCY_UNKNOWN,
    OCCUPANCY_FREE,
    OCCUPANCY_LOADED
} OccupancyState;

// Cells are numbered 1 and 2. Supply only valid, filtered distances.
void Occupancy_Update(uint8_t cell, uint16_t distanceMm, uint32_t nowMs);

// Cancel a pending transition on a failed measurement or I2C error.
void Occupancy_InvalidSample(uint8_t cell);

// Call each polling cycle, including cycles with no valid measurement.
void Occupancy_Expire(uint32_t nowMs);

// Unavailable sensors and invalid cell numbers return OCCUPANCY_UNKNOWN.
OccupancyState Occupancy_GetState(uint8_t cell);

#ifdef __cplusplus
}
#endif

#endif
