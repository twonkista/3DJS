#pragma once

#include <3ds.h>
#include "audio/dr_wav.h"

#define NUM_BUFFERS 3

typedef struct
{
    int track;
    float position;
    float currentBPM;

    drwav wav;
    bool playing;
    float currentVolume;

    s16 *audioBuffer;
    ndspWaveBuf waveBufs[NUM_BUFFERS];

    float highGain;
    float midGain;
    float lowGain;

    int channel;

    float prevLeft;
    float prevRight;

    float prevInputLeft;
    float prevInputRight;
    float prevOutputLeft;
    float prevOutputRight;

    float lowState[2];
    float upperState[2];

} Deck;