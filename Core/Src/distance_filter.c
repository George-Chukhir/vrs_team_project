#include "distance_filter.h"

uint16_t DistanceFilter_Update(DistanceFilter *filter, uint16_t mm, uint32_t nowMs)
{
    if (nowMs - filter->lastValidMs >= 300U)
    {
        filter->count = 0;
        filter->next = 0;
    }

    filter->lastValidMs = nowMs;
    filter->samples[filter->next] = mm;
    filter->next = (filter->next + 1U) % DISTANCE_WINDOW;

    if (filter->count < DISTANCE_WINDOW)
        ++filter->count;

    uint16_t sorted[DISTANCE_WINDOW];

    for (unsigned i = 0; i < filter->count; ++i)
    {
        unsigned j = i;
        while (j > 0 && sorted[j - 1] > filter->samples[i])
        {
            sorted[j] = sorted[j - 1];
            --j;
        }
        sorted[j] = filter->samples[i];
    }

    unsigned mid = filter->count / 2U;
    if (filter->count % 2U == 0)
        return ((uint32_t)sorted[mid - 1] + sorted[mid]) / 2U;

    return sorted[mid];
}
