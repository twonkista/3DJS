#include <stdint.h> 
#include "dsp.h"

void applyGain(int16_t *samples, uint32_t count, float gain)
{
    for (uint32_t i = 0; i < count; i++)
    {
        samples[i] *= gain;
    }
}