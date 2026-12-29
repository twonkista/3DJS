#pragma once
#include "../deck.h"
int audioPlayTest(Deck *deck, const char *songName);
void audioUpdate(Deck *deck);  // call once per frame
void audioExit(Deck *decks);
void audioPauseResume(Deck *deck);
void audioSetVolume(Deck *deck, float volume);
void audioStop(Deck* deck);


extern int debugFrames;
extern int debugPeak;
extern int debugBuffers;