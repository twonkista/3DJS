#include <stdint.h> 
#include <math.h>
#include "dsp.h"
#include "../deck.h"
#include "../audio/audio.h"

void low_pass_fiter(int16_t *samples,int frames, Deck*deck, float alpha) {
    for (int i = 0; i < frames; i++)
    {
        deck->prevLeft = alpha * samples[2*i]
                       + (1.0f - alpha) * deck->prevLeft;

        deck->prevRight = alpha * samples[2*i + 1]
                        + (1.0f - alpha) * deck->prevRight;

        samples[2*i]     = (int16_t)deck->prevLeft;
        samples[2*i + 1] = (int16_t)deck->prevRight;
    }
}

void high_pass_filter(int16_t *samples, int frames, Deck *deck, float alpha)
{
    for (int i = 0; i < frames; i++)
    {
        float left = samples[2*i];
        float right = samples[2*i + 1];

        float outLeft = alpha * (deck->prevOutputLeft
                      + left - deck->prevInputLeft);

        float outRight = alpha * (deck->prevOutputRight
                       + right - deck->prevInputRight);

        deck->prevInputLeft = left;
        deck->prevInputRight = right;

        deck->prevOutputLeft = outLeft;
        deck->prevOutputRight = outRight;

        samples[2*i] = (int16_t)outLeft;
        samples[2*i + 1] = (int16_t)outRight;
    }
}

void band_pass_filter(int16_t *samples, int frames, Deck *deck,
                      float alphaHP, float alphaLP)
{
    high_pass_filter(samples, frames, deck, alphaHP);
    low_pass_filter(samples, frames, deck, alphaLP);
}

void applyEq(int16_t *samples, int frames, Deck *deck)
{
    float lowGain  = powf(10.0f, deck->lowGain / 20.0f);
    float midGain  = powf(10.0f, deck->midGain / 20.0f);
    float highGain = powf(10.0f, deck->highGain / 20.0f);

    float fs = deck->wav.sampleRate;

    float pi = 3.1415927f;

    float alphaLow = (2.0f * pi * 250.0f) /
                     (fs + 2.0f * pi * 250.0f);

    float alphaUpper = (2.0f * pi * 4000.0f) /
                       (fs + 2.0f * pi * 4000.0f);

    for (int i = 0; i < frames; i++)
    {
        float left = samples[2*i];
        float right = samples[2*i + 1];

        // 250 Hz low-pass
        deck->prevLeft += alphaLow * (left - deck->prevLeft);
        deck->prevRight += alphaLow * (right - deck->prevRight);

        // 4000 Hz low-pass
        deck->prevOutputLeft += alphaUpper * (left - deck->prevOutputLeft);
        deck->prevOutputRight += alphaUpper * (right - deck->prevOutputRight);

        // Left channel
        float lowL = deck->prevLeft;
        float highL = left - deck->prevOutputLeft;
        float midL = left - lowL - highL;

        // Right channel
        float lowR = deck->prevRight;
        float highR = right - deck->prevOutputRight;
        float midR = right - lowR - highR;

        // Recombine frequency bands
        float outputL = lowGain * lowL + midGain * midL + highGain * highL;
        float outputR = lowGain * lowR + midGain * midR + highGain * highR;

        // Prevent integer overflow
        samples[2*i] = (int16_t)fmaxf(-32768.0f, fminf(32767.0f, outputL));
        samples[2*i + 1] = (int16_t)fmaxf(-32768.0f, fminf(32767.0f, outputR));
    }
}