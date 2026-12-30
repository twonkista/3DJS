#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <3ds.h>
#include <math.h>
#include <citro2d.h>
#include "audio/audio.h"
#include "audio/dr_wav.h"
#include "dsp/dsp.h"
#include <dirent.h>
#include "deck.h"



#define SCREEN_WIDTH  400
#define BOTTOM_WIDTH  320
#define SCREEN_HEIGHT 240
#define NUM_BUFFERS 3
#define MAX_TRACKS 100

//bottom definitions
#define MARGIN 10
#define GAP 10
#define SLIDER_WIDTH 25


// Draws one deck's HI, MID and LOW values on a single line
static void drawEqLine(C2D_TextBuf buf, float x, float y,
                       float high, float mid, float low, u32 color)
{
	char str[64];
	C2D_Text text;

	snprintf(str, sizeof(str), "HI: %.0f dB  MID: %.0f dB  LOW: %.0f dB", high, mid, low);
	C2D_TextParse(&text, buf, str);

	// shrink the text if it would run past the deck's half of the screen
	float scale = 0.4f;
	float width;
	C2D_TextGetDimensions(&text, scale, scale, &width, NULL);
	if (width > 140.0f)
		scale *= 140.0f / width;

	C2D_DrawText(&text, C2D_WithColor, x, y, 0.5f, scale, scale, color);
}

typedef struct
{
    char name[256];
    float bpm;
    int length;
} Track;
// Placeholder tracks until real songs get loaded from the SD card
// static const Track tracks[] =
// {
// 	{ "Test Track 1", 120.0f, 180 },
// 	{ "Test Track 2", 128.0f, 215 },
// 	{ "Test Track 3", 140.0f, 154 },
// };
// #define TRACK_COUNT ((int)(sizeof(tracks) / sizeof(tracks[0])))

static int loadTracks(Track *tracks) {
	DIR *directory = opendir("sdmc:/exampleMusic/");
	int count = 0;
	if (directory == NULL)
    {
        return 0;
    }

	struct dirent *entry;

	while ((entry = readdir(directory)) != NULL &&
           count < MAX_TRACKS)
    {
        const char *extension = strrchr(entry->d_name, '.');

        if (extension && strcasecmp(extension, ".wav") == 0)
        {
            snprintf(tracks[count].name, sizeof(tracks[count].name),"%s", entry->d_name);
            count++;
        }
    }

	closedir(directory);
	return count;
}

// Draws text, shrinking it if it's wider than maxWidth.
// With C2D_AlignRight in flags, x is the right edge instead of the left.
static void drawFitText(C2D_TextBuf buf, const char* str, u32 flags, float x, float y,
                        float scale, float maxWidth, u32 color)
{
	C2D_Text text;
	C2D_TextParse(&text, buf, str);

	float width;
	C2D_TextGetDimensions(&text, scale, scale, &width, NULL);
	if (width > maxWidth)
		scale *= maxWidth / width;

	C2D_DrawText(&text, C2D_WithColor | flags, x, y, 0.5f, scale, scale, color);
}

// Draws one deck's half of the top screen (120px tall, starting at y)
static void drawDeckInfo(C2D_TextBuf buf, const Deck* deck, int number, float y, bool active, Track* tracks)
{
	int index = deck->track;
	u32 white  = C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF);
	u32 orange = C2D_Color32(0xFF, 0xB3, 0x47, 0xFF);
	u32 barBg  = C2D_Color32(0x10, 0x10, 0x10, 0xFF);
	char str[32];

	// deck label, orange when the shoulder buttons control this deck
	snprintf(str, sizeof(str), "Deck %d", number);
	drawFitText(buf, str, 0, 10, y + 6, 0.45f, 100, active ? orange : white);

	// track name and BPM
	drawFitText(buf, tracks[index].name, 0, 10, y + 20, 0.65f, 260, white);
	snprintf(str, sizeof(str), "%.1f BPM", deck->currentBPM);
	drawFitText(buf, str, C2D_AlignRight, 365, y + 22, 0.5f, 85, white);

	// next track arrow
	u32 arrow = active ? orange : white;
	C2D_DrawTriangle(375, y + 22, arrow, 375, y + 38, arrow, 389, y + 30, arrow, 0);

	// (y + 42 to y + 82 is free for the waveform)

	// playback bar
	float progress = 0.0f;

	if (tracks[index].length > 0)
	{
    	progress = deck->position / tracks[index].length;
	}
	if (progress < 0.0f) progress = 0.0f;
	if (progress > 1.0f) progress = 1.0f;
	float playX = 10 + progress * 380;

	C2D_DrawRectSolid(10, y + 88, 0, 380, 6, barBg);
	C2D_DrawRectSolid(10, y + 88, 0, playX - 10, 6, orange);
	C2D_DrawRectSolid(playX - 2, y + 84, 0, 4, 14, white);

	// elapsed time on the left, track length on the right
	int elapsed = (int)deck->position;
	snprintf(str, sizeof(str), "%d:%02d", elapsed / 60, elapsed % 60);
	drawFitText(buf, str, 0, 10, y + 99, 0.45f, 100, white);
	
	float duration = 0.0f;

	if (deck->playing && deck->wav.sampleRate > 0)
	{
    	duration = (float)deck->wav.totalPCMFrameCount /
               deck->wav.sampleRate;
	}

	// Duration text
	int seconds = (int)duration;

	snprintf(str, sizeof(str), "%d:%02d",
         seconds / 60, seconds % 60);

	drawFitText(buf, str, C2D_AlignRight,
            390, y + 99, 0.45f, 100, white);

	// Playback cursor
	float gap = 0.0f;

	if (duration > 0.0f)
	{
    	gap = 380.0f / duration;
	}

	float playX2 = 10.0f + gap * deck->position;

	C2D_DrawRectSolid(10, y + 88, 0, 380, 6, barBg);
	C2D_DrawRectSolid(10, y + 88, 0, playX2 - 10, 6, orange);
	C2D_DrawRectSolid(playX2 - 2, y + 84, 0, 4, 14, white);
}

typedef struct
{
	float x, y;   // center
	float radius; // everything else on the wheel scales with this
	float currAngle;
	float angle;
	float previousAngle;
	float angularVelocity;
	bool isTouched;
} JogWheel;

// Draws a whole jog wheel, with an orange ring around it when its deck is selected
static void drawJogWheel(const JogWheel* wheel, bool active)
{
	u32 black  = C2D_Color32(0x00, 0x00, 0x00, 0xFF);
	u32 orange = C2D_Color32(0xFF, 0xB3, 0x47, 0xFF);

	if (active)
		C2D_DrawCircleSolid(wheel->x, wheel->y, 0, wheel->radius * 1.06f, orange);

	// shaded rim: circles shrinking from 100% to 80% size, getting darker
	for (int i = 50; i >= 40; i--)
	{
		float t = (i - 1) / 49.0f;
		u8 shade = (u8)(192.0f * t * t);
		u32 color = C2D_Color32(shade, shade, shade, 0xFF);

		C2D_DrawCircleSolid(wheel->x, wheel->y, 0, wheel->radius * i / 50.0f, color);
	}

	// center hole
	C2D_DrawCircleSolid(wheel->x, wheel->y, 1, wheel->radius * 0.1f, black);
}

typedef struct
{
	float x,y; //starting coords
	float width;
	float height;
} cueButton;

static void drawCue(const cueButton *cue, bool active) {
	u32 pressedOrange = C2D_Color32(0x80, 0x30, 0x00, 0xFF);
	//unpressed params below
	u32 lightOrange = C2D_Color32(0xFF, 0xB3, 0x47, 0xFF);
	u32 darkOrange  = C2D_Color32(0xCC, 0x55, 0x00, 0xFF);

	if(active) {
		C2D_DrawRectangle(cue->x, cue->y, 0, cue->width, cue->height,
                       pressedOrange, pressedOrange,
                       pressedOrange, pressedOrange);
	}
	else {
		C2D_DrawRectangle(cue->x, cue->y, 0, cue->width, cue->height,
                       lightOrange, lightOrange,
                       darkOrange, darkOrange);
	}
}

typedef struct
{
    float minX;
    float maxX;
    float y;
    float value;
} Slider; //volume sliders

typedef struct
{
	float x,y,z;
	float width;
	float height;
} JogRect; //general area of the jog wheel;

int main(int argc, char* argv[])
{
	// gfxInitDefault();
	// consoleInit(GFX_TOP, NULL);

	// printf("Testing!\n");

	// // Main loop
	// while (aptMainLoop())
	// {
	// 	gspWaitForVBlank();
	// 	gfxSwapBuffers();
	// 	hidScanInput();

	// 	// Your code goes here
	// 	u32 kDown = hidKeysDown();
	// 	if (kDown & KEY_START)
	// 		break; // break in order to return to hbmenu
	// }

	// gfxExit();
	// return 0;
	// Init libs

	static Track tracks[MAX_TRACKS] = {0};
	int trackCount = loadTracks(tracks);
	int audioError = -1;

	u64 previousTime = osGetTime();

	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();

	// Create screens
	C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT); //bottom screen

	// Create colors

	u32 clrClear = C2D_Color32(0x31, 0x3C, 0x4D, 0x68); // background color

	u32 black = C2D_Color32(0x00,0x00,0x00,0xFF);
	u32 knob_color = C2D_Color32(0xC0, 0xC0, 0xC0,0xFF);
	u32 white = C2D_Color32(0xFF,0xFF,0xFF,0xFF);

	u32 bgTop = C2D_Color32(0x28, 0x28, 0x28, 0xFF);
	u32 bgBottom = C2D_Color32(0x05, 0x05, 0x05, 0xFF);

	//cue colors

	//text buffer
	C2D_TextBuf textBuffer = C2D_TextBufNew(256);
	C2D_Text cueText;

	C2D_TextParse(&cueText, textBuffer, "CUE");
	C2D_TextOptimize(&cueText);

	C2D_Text vol1Text;
	C2D_Text vol2Text;

	C2D_TextParse(&vol1Text, textBuffer, "Deck 1 Volume");
	C2D_TextOptimize(&vol1Text);

	C2D_TextParse(&vol2Text, textBuffer, "Deck 2 Volume");
	C2D_TextOptimize(&vol2Text);

	C2D_Text vol1Percent;
	C2D_Text vol2Percent;


	//editable text
	C2D_TextBuf dynamicBuffer = C2D_TextBufNew(512);

	float volume1 = 00.0f;
	char volume1Text[16];

	snprintf(volume1Text, sizeof(volume1Text), "%.0f%%", volume1);

	float volume2 = 00.0f;
	char volume2Text[16];

	snprintf(volume2Text, sizeof(volume2Text), "%.0f%%", volume2);

	//BPM text
	

	Slider volume[2] = {
    	{10, 150, 130, 0.0f},
    	{170, 310, 130, 0.0f}
	};

	//EQ stuff
	float EQ1HighNum = 0.0f;
	float EQ1MidNum = 0.0f;
	float EQ1LowNum = 0.0f;

	float EQ2HighNum = 0.0f;
	float EQ2MidNum = 0.0f;
	float EQ2LowNum = 0.0f;

	//crossfader position: 0 = all deck 1, 0.5 = center, 1 = all deck 2
	u32 faderLine = C2D_Color32(0x70, 0x70, 0x70, 0xFF);
	Slider crossfader = {110, 210, 220, 0.5f};

	//decks: deck 1 starts on the first track, deck 2 on the second
	static Deck decks[2] = { { 0, 0.0f }, { 1, 0.0f } };
	int activeDeck = 0; // 0 = deck 1, 1 = deck 2

	//jog wheels: one per deck { x, y, radius }
	JogWheel jogWheels[2] = { { 80, 60, 50 }, { 240, 60, 50 } };
	JogRect rectWheel[2] = {
    	{30, 10, 0, 100, 100},
    	{190, 10, 0, 100, 100}
	};

	cueButton cues[2] = {{60,210,40,20},{220, 210, 40,20}};
	bool cueActive[2] = {false, false};

	decks[0].channel = 0;
	decks[1].channel = 1;

	// Main loop
	while (aptMainLoop()) 
	{
		hidScanInput();
		// Respond to user input
		circlePosition circle;
		hidCircleRead(&circle);
		u32 kHeld = hidKeysHeld();

		u32 kDown = hidKeysDown();
		touchPosition touch; //touch control stuff
		hidTouchRead(&touch);

		float sensitivity1 = 0.005f;

		if (kDown & KEY_L)
		{
    		activeDeck = 0;
		}

		if (kDown & KEY_R)
		{
    		activeDeck = 1;
		}

		if (abs(circle.dy) > 15)
		{
    		float change = circle.dy * sensitivity1;

			if(activeDeck == 0) {
    			if (kHeld & KEY_X)
    			{
        			EQ1HighNum = fmaxf(-12.0f, fminf(12.0f, EQ1HighNum + change));
					decks[0].highGain = EQ1HighNum;
    			}

    			if (kHeld & KEY_Y)
    			{
        			EQ1MidNum = fmaxf(-12.0f, fminf(12.0f, EQ1MidNum + change));
					decks[0].midGain = EQ1MidNum;
    			}

    			if (kHeld & KEY_A)
    			{	
        			EQ1LowNum = fmaxf(-12.0f, fminf(12.0f, EQ1LowNum + change));
					decks[0].lowGain = EQ1LowNum;
    			}
			}
			if (activeDeck == 1)
			{
    			if (kHeld & KEY_X)
    			{
        			EQ2HighNum = fmaxf(-12.0f, fminf(12.0f, EQ2HighNum + change));
					decks[1].highGain = EQ1HighNum;
    			}

    			if (kHeld & KEY_Y)
    			{
        			EQ2MidNum = fmaxf(-12.0f, fminf(12.0f, EQ2MidNum + change));
					decks[1].midGain = EQ2MidNum;
    			}

    			if (kHeld & KEY_A)
    			{
        			EQ2LowNum = fmaxf(-12.0f, fminf(12.0f, EQ2LowNum + change));
					decks[1].lowGain = EQ2LowNum;
    			}
			}
		}

		//song selector
			// break in order to return to hbmenu

		// SELECT: play the test track

		for (int i = 0; i < 2; i++)
		{
    		audioUpdate(&decks[i]);
		}
		// Outer shoulders: L selects deck 1, R selects deck 2
		// if (kDown & KEY_L)
		// 	activeDeck = 0;
		// if (kDown & KEY_R)
		// 	activeDeck = 1;

		// Inner shoulders: ZL = previous track, ZR = next track on the selected deck
		Deck *deck = &decks[activeDeck];
		int trackStep = 0;

		if (kDown & KEY_ZL)
		{
    		trackStep--;
		}

		if (kDown & KEY_ZR)
		{
    		trackStep++;
		}

		if (trackStep != 0 && trackCount > 0)
		{
			audioStop(deck);

    		deck->track = (deck->track + trackStep + trackCount) % trackCount;
    		deck->position = 0.0f;
    		deck->currentBPM = tracks[deck->track].bpm;
		}

		for (int i = 0; i < 2; i++)
		{
    		u32 playButton = (i == 0) ? KEY_START : KEY_SELECT;

   			if ((kDown & playButton) && trackCount > 0)
    		{
        		if (!decks[i].playing)
        		{
            		audioError = audioPlayTest(&decks[i],
                                       tracks[decks[i].track].name);

					if (audioError == 0)
					{
    					tracks[decks[i].track].length =
        				(int)(decks[i].wav.totalPCMFrameCount / decks[i].wav.sampleRate);
					}
        		}
        		else
        		{
            	audioPauseResume(&decks[i]);
        		}
    		}
		}
		// printf("\x1b[1;1HSimple citro2d shapes example");
		// printf("\x1b[2;1HCPU:     %6.2f%%\x1b[K", C3D_GetProcessingTime()*6.0f);
		// printf("\x1b[3;1HGPU:     %6.2f%%\x1b[K", C3D_GetDrawingTime()*6.0f);
		// printf("\x1b[4;1HCmdBuf:  %6.2f%%\x1b[K", C3D_GetCmdBufUsage()*100.0f);


		// Render the scene
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TargetClear(top, clrClear);
		C2D_SceneBegin(top);
		C2D_TextBufClear(dynamicBuffer);

		// Draw waveforms
		// Draw track names (done)
		// Draw BPM (done)
		// Draw playback bars (done)
		// Draw beat grid
		drawDeckInfo(dynamicBuffer, &decks[0], 1, 0, activeDeck == 0, tracks);
		drawDeckInfo(dynamicBuffer, &decks[1], 2, 120, activeDeck == 1, tracks);

		//char errorText[64];

		// snprintf(errorText, sizeof(errorText),
        //  "Tracks: %d Audio: %d", trackCount, audioError);

		// drawFitText(dynamicBuffer, errorText,
        //     0, 10, 60, 0.5f, 300, white);

		// snprintf(errorText, sizeof(errorText),
        //  "F:%d P:%d B:%d",
        //  debugFrames, debugPeak, debugBuffers);

		// drawFitText(dynamicBuffer, errorText,
        //     0, 10, 60, 0.5f, 300, white);
		// char errorText[32];

		// // snprintf(errorText, sizeof(errorText),
        // //  "Audio status: %d", audioError);

		// snprintf(errorText, sizeof(errorText),
        //  "Tracks: %d Audio: %d", trackCount, audioError);

		// drawFitText(dynamicBuffer, errorText,
        //     0, 10, 60, 0.5f, 300, white);
		// C2D_DrawRectSolid(0, 119, 0, SCREEN_WIDTH, 2, black); //line between the decks
		


		//Bottom Screen
		C2D_TargetClear(bottom, black);
		C2D_SceneBegin(bottom);

		C2D_DrawRectangle(0, 0, 0, BOTTOM_WIDTH, SCREEN_HEIGHT, bgTop, bgTop, bgBottom, bgBottom);

		// Draw jog wheels (done)
		// Draw volume sliders (done)
		// Draw crossfader (done)
		// Draw cue buttons (done)

		u64 currentTime = osGetTime();
		float deltaTime = (currentTime - previousTime) / 1000.0f;
		previousTime = currentTime;

		const float sensitivity = 0.01f;
		const float pi = 3.14159265f;

		static float speed[2] = {1.0f, 1.0f};

		for (int i = 0; i < 2; i++) {
			JogWheel *wheel = &jogWheels[i];
			bool insideJog = (
        		touch.px >= rectWheel[i].x &&
        		touch.px < rectWheel[i].x + rectWheel[i].width &&
    			touch.py >= rectWheel[i].y &&
    			touch.py < rectWheel[i].y + rectWheel[i].height
			);
			bool touching = (kHeld & KEY_TOUCH) && insideJog;
			jogWheels[i].angularVelocity = 0.0f;
			if (touching)
			{
        		float dx = touch.px - wheel->x;
        		float dy = touch.py - wheel->y;
        		wheel->currAngle = atan2f(dy, dx);

        		if (wheel->isTouched && deltaTime > 0.0f)
    			{
    				float deltaAngle = wheel->currAngle -wheel->previousAngle;

            			// Handle crossing the +/- pi boundary
        			if (deltaAngle > pi)
        			{
            			deltaAngle -= 2.0f * pi;
        			}
        			if (deltaAngle < -pi)
        			{
            			deltaAngle += 2.0f * pi;
        			}
        			wheel->angularVelocity = deltaAngle / deltaTime;
					speed[i] += sensitivity * deltaAngle;

					speed[i] = fmaxf(0.5f, fminf(1.5f, speed[i]));

					if (decks[i].playing)
					{
    					ndspChnSetRate(decks[i].channel, decks[i].wav.sampleRate * speed[i]);
					}
    			}
    			wheel->previousAngle = wheel->currAngle;
			}
			wheel->isTouched = touching;
			// float baseBPM = tracks[decks[i].track].bpm;
			// decks[i].currentBPM = fmaxf(baseBPM * 0.5f,
    		// fminf(baseBPM * 1.5f, decks[i].currentBPM));
		}


		for (int i = 0; i < 2; i++)
		{
    		drawJogWheel(&jogWheels[i], jogWheels[i].isTouched);
		}
		//slider text
		C2D_DrawText(&vol1Text, C2D_WithColor,
             10, 113, 0.4f,
             0.4f, 0.4f,
             white);

		C2D_DrawText(&vol2Text, C2D_WithColor,
             170, 113, 0.4f,
             0.4f, 0.4f,
             white);

		//Drawing volume sliders
		C2D_DrawLine(10, 130, black, 150, 130, black, 5, 0); //first jog wheel line
		C2D_DrawLine(170, 130, black, 310, 130, black, 5, 0); //second

		//slider knobs
		//C2D_DrawRectangle(10, 125, 0, 10, 10, knob_color, knob_color, knob_color, knob_color);
		//C2D_DrawRectangle(170, 125, 0, 10, 10, knob_color, knob_color, knob_color, knob_color);

		//C2D_TextParse(&vol1Percent, dynamicBuffer, volume1Text);
		//C2D_TextParse(&vol2Percent, dynamicBuffer, volume2Text);

		for (int i = 0; i < 2; i++) {
			Slider *slider = &volume[i];

    		bool insideSlider = (
        		touch.px >= slider->minX &&
        		touch.px <= slider->maxX &&
        		touch.py >= slider->y - 10 &&
        		touch.py <= slider->y + 10
    		);

    		if ((hidKeysHeld() & KEY_TOUCH) && insideSlider)
    		{
        		slider->value = (touch.px - slider->minX) /
                        (slider->maxX - slider->minX);
    		}
			audioSetVolume(&decks[i],slider->value);
    		float knobX = slider->minX +slider->value * (slider->maxX - slider->minX);

    		C2D_DrawRectangle(knobX - 5, slider->y - 5, 0, 10, 10,
                      knob_color, knob_color,
                      knob_color, knob_color);
		}

		snprintf(volume1Text, sizeof(volume1Text), "%.0f%%",
         volume[0].value * 100.0f);

		snprintf(volume2Text, sizeof(volume2Text), "%.0f%%",
         volume[1].value * 100.0f);

		C2D_TextParse(&vol1Percent, dynamicBuffer, volume1Text);
		C2D_TextParse(&vol2Percent, dynamicBuffer, volume2Text);


		C2D_DrawText(&vol1Percent, C2D_WithColor,
             10, 137, 0.5f, 0.5f, 0.5f, white);

		C2D_DrawText(&vol2Percent, C2D_WithColor,
             170, 137, 0.5f, 0.5f, 0.5f, white);

		//cue buttons: here are all my tries before the ai got to me

		// bool insideCue1 = (
		// 	touch.px >= cues[0].x &&
    	// 	touch.px < cues[0].x + cues[0].width &&
    	// 	touch.py >= cues[0].y &&
    	// 	touch.py < cues[0].y + cues[0].height
		// );
		
		// bool insideCue2 = (
		// 	touch.px >= cues[1].x &&
    	// 	touch.px < cues[1].x + cues[1].width &&
    	// 	touch.py >= cues[1].y &&
    	// 	touch.py < cues[1].y + cues[1].height
		// );


    	// if ((kDown & KEY_TOUCH) && insideCue1)
    	// {
        // 	audioPauseResume();
    	// }

		// if ((kDown & KEY_TOUCH) && insideCue1)
		// {
    	// 	activeCue = i;
		// }

    	// bool cue1Pressed = (hidKeysHeld() & KEY_TOUCH) && insideCue1;
		// bool cue2Pressed = (hidKeysHeld() & KEY_TOUCH) && insideCue2;
		// if (cuePressed)
		// {
    	// 	C2D_DrawRectangle(60, 210, 0, 40, 20,
        //               pressedOrange, pressedOrange,
        //               pressedOrange, pressedOrange);
		// }
		// else
		// {
    	// 	C2D_DrawRectangle(60, 210, 0, 40, 20,
        //               lightOrange, lightOrange,
        //               darkOrange, darkOrange);
		// }

		// C2D_DrawRectangle(220, 210, 0, 40, 20,
        //           lightOrange, lightOrange,
        //           darkOrange, darkOrange);

		// drawCue(&cues[0], cue1Pressed, insideCue1);
		// drawCue(&cues[1], cue2Pressed, insideCue2);

		//u32 kHeld = hidKeysHeld();

		for (int i = 0; i < 2; i++)
		{
    		bool insideCue = (
        		touch.px >= cues[i].x &&
        		touch.px < cues[i].x + cues[i].width &&
        		touch.py >= cues[i].y &&
        		touch.py < cues[i].y + cues[i].height
    		);

    		if ((kDown & KEY_TOUCH) && insideCue)
    		{
        	cueActive[i] = !cueActive[i];
    		}

    		drawCue(&cues[i], cueActive[i]);

		}

		C2D_DrawText(&cueText, C2D_WithColor,
             65, 210, 0.5f,
             0.6f, 0.6f,
             white);

		C2D_DrawText(&cueText, C2D_WithColor,
             225, 210, 0.5f,
             0.6f, 0.6f,
             white);

		//EQ text for deck 1 and deck 2
		drawEqLine(dynamicBuffer, 10, 160, EQ1HighNum, EQ1MidNum, EQ1LowNum, white);
		drawEqLine(dynamicBuffer, 170, 160, EQ2HighNum, EQ2MidNum, EQ2LowNum, white);


		// Circles require a state change (an expensive operation) within citro2d's internals, so draw them last.
		// Although it is possible to draw them in the middle of drawing non-circular objects
		// (sprites, images, triangles, rectangles, etc.) this is not recommended. They should either
		// be drawn before all non-circular objects, or afterwards.

		//crossfader: 100px track centered at x = 160, level with the cue buttons
		C2D_DrawLine(110, 220, faderLine, 210, 220, faderLine, 3, 0);

		//tick lines every 25px
		for (int x = 110; x <= 210; x += 25)
			C2D_DrawLine(x, 213, faderLine, x, 227, faderLine, 1, 0);

		//crossfader knob: 25px tall (1.25x the 20px cue button), with a center line
		
		//float faderX = 110 + crossfader.value * 100;

		bool insideFader = (
        		touch.px >= crossfader.minX &&
        		touch.px <= crossfader.maxX &&
        		touch.py >= crossfader.y - 10 &&
        		touch.py <= crossfader.y + 10
    		);

		if ((hidKeysHeld() & KEY_TOUCH) && insideFader)
    	{
        	crossfader.value = (touch.px - crossfader.minX) /
            (crossfader.maxX - crossfader.minX);
    	}

		float knob2 = crossfader.minX +crossfader.value * (crossfader.maxX - crossfader.minX);

		char fadeText[32];
		snprintf(fadeText, sizeof(fadeText), "Fade: %.2f", crossfader.value);
		drawFitText(dynamicBuffer, fadeText, 0, 130, 195, 0.5f, 80, white);

		applyCrossfader(decks, volume[0].value,
                volume[1].value, crossfader.value);

    	C2D_DrawRectangle(knob2 - 5, crossfader.y - 5, 0, 10, 10,
                      knob_color, knob_color,
                      knob_color, knob_color);


		C2D_DrawRectangle(knob2 - 6, 207.5f, 0, 12, 25, knob_color, knob_color, knob_color, knob_color);
		C2D_DrawLine(knob2, 210, black, knob2, 230, black, 2, 0);

		if (kDown & KEY_L)
		{
    		C2D_DrawCircleSolid(15, 15, 1, 5, white);
		}

		if (kDown & KEY_R)
		{
    		C2D_DrawCircleSolid(30, 15, 1, 5, black);
		}

		C3D_FrameEnd(0);
	}

	C2D_TextBufDelete(dynamicBuffer);
	C2D_TextBufDelete(textBuffer);

	// Deinit libs
	audioExit(decks);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
