#pragma once
#include <stdint.h>
#include "../deck.h"
void applyGain(int16_t *samples, uint32_t count, float gain);
void applyCrossfader(Deck *decks, float vol1, float vol2, float x);
void low_pass_filter(int16_t *samples, int frames, Deck *deck, float alpha);
void high_pass_filter(int16_t *samples, int frames, Deck *deck, float alpha);
void band_pass_filter(int16_t *samples, int frames, Deck *deck,
                      float alphaHP, float alphaLP);
void applyEq(int16_t *samples, int frames, Deck *deck);