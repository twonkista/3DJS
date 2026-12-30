#include <stdint.h> 
#include "dsp.h"
#include "../deck.h"
#include "../audio/audio.h"

void applyCrossfader(Deck *decks, float vol1, float vol2, float x)
{
    audioSetVolume(&decks[0], vol1 * (1.0f - x));
    audioSetVolume(&decks[1], vol2 * x);
}