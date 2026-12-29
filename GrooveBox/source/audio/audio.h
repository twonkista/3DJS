#pragma once

int audioPlayTest(void); // 0 on success
void audioUpdate(void);  // call once per frame
void audioExit(void);
void audioPauseResume(void);
void audioSetVolume(float volume);