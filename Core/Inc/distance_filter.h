#ifndef DISTANCE_FILTER_H
#define DISTANCE_FILTER_H

#include <stdint.h>

enum { DISTANCE_WINDOW = 5 };

typedef struct
{
    uint16_t samples[DISTANCE_WINDOW];
    uint8_t count;
    uint8_t next;
    uint32_t lastValidMs;
} DistanceFilter;

uint16_t DistanceFilter_Update(DistanceFilter *filter, uint16_t mm, uint32_t nowMs);

#endif
