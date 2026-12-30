#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <3ds.h>
#include <math.h>
#include <citro2d.h>

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#include "audio.h"
#include "../deck.h"
#include "../dsp/dsp.h"

#define SAMPLERATE 44100 //regualar sample rate
#define SAMPLESPERBUF (SAMPLERATE / 30) //idk
#define BYTESPERSAMPLE 4 

// typedef struct wav_header {
//     // RIFF Header
//     char riff_header[4]; // Contains "RIFF"
//     int wav_size; // Size of the wav portion of the file, which follows the first 8 bytes. File size - 8
//     char wave_header[4]; // Contains "WAVE"
    
//     // Format Header
//     char fmt_header[4]; // Contains "fmt " (includes trailing space)
//     int fmt_chunk_size; // Should be 16 for PCM
//     short audio_format; // Should be 1 for PCM. 3 for IEEE Float
//     short num_channels;
//     int sample_rate;
//     int byte_rate; // Number of bytes per second. sample_rate * num_channels * Bytes Per Sample
//     short sample_alignment; // num_channels * Bytes Per Sample
//     short bit_depth; // Number of bits per sample
    
//     // Data
//     char data_header[4]; // Contains "data"
//     int data_bytes; // Number of bytes in data. Number of samples * num_channels * sample byte size
//     // uint8_t bytes[]; // Remainder of wave file is bytes
// } wav_header;

#define FRAMES 8192   // frames per buffer (~93 ms)
#define NUM_BUFFERS 3 // some stay queued while another refills, so there are no gaps

// static because the DSP keeps reading these after the functions return
static drwav wav;
static bool ndspReady = false;
static bool playing = false; // true while the wav file is open
static s16 *audioBuffer = NULL;
static ndspWaveBuf waveBufs[NUM_BUFFERS];
static float currentVolume = 1.0f;


int debugFrames = 0;
int debugPeak = 0;
int debugBuffers = 0;
// Stops playback and closes the song
void audioStop(Deck* deck)
{
    if (!deck->playing)
        return;
    ndspChnWaveBufClear(deck->channel);
    drwav_uninit(&deck->wav);
    deck->playing = false;
}

// Starts the test song from the beginning. Returns 0 on success.
int audioPlayTest(Deck *deck, const char *songName)
{
    if (!ndspReady)
    {
        if (R_FAILED(ndspInit()))
            return 1; // usually means sdmc:/3ds/dspfirm.cdc is missing
        ndspReady = true;
    }

    audioStop(deck);

    char filepath[512];

    snprintf(filepath, sizeof(filepath),
         "sdmc:/exampleMusic/%s", songName);

    if (!deck->audioBuffer)
    {
        deck->audioBuffer = linearAlloc(NUM_BUFFERS * FRAMES * BYTESPERSAMPLE);
    }

    if (!deck->audioBuffer)
    {
        return 3;
    }

    if (!drwav_init_file(&deck->wav, filepath, NULL))
    {
        return 2;
    }

    if (deck->wav.channels != 2)
    {
        drwav_uninit(&deck->wav);
        return 4;
    }

    deck->playing = true;

    debugFrames = (int)deck->wav.totalPCMFrameCount;
    debugPeak = deck->wav.sampleRate;

    debugBuffers = debugPeak > 0
        ? debugFrames / debugPeak
        : -1;

    ndspChnReset(deck->channel);
    ndspChnSetInterp(deck->channel, NDSP_INTERP_POLYPHASE);
    ndspChnSetRate(deck->channel, deck->wav.sampleRate);
    ndspChnSetFormat(deck->channel, NDSP_FORMAT_STEREO_PCM16);

    memset(deck->waveBufs, 0, sizeof(deck->waveBufs));
    for (int i = 0; i < NUM_BUFFERS; i++)
    {
        deck->waveBufs[i].data_pcm16 = deck->audioBuffer + i * FRAMES * 2;
        deck->waveBufs[i].status = NDSP_WBUF_DONE; // marks it as ready to fill
    }

    audioUpdate(deck);
    return 0;
}

// Refills finished buffers. Call once per frame from the main loop.
void audioUpdate(Deck *deck)
{
    if (!deck->playing)
        return;

    bool anyQueued = false;
    for (int i = 0; i < NUM_BUFFERS; i++)
    {
        ndspWaveBuf *buf = &deck->waveBufs[i];

        if (buf->status == NDSP_WBUF_DONE)
        {
            deck->position += (float)buf->nsamples / deck->wav.sampleRate;
            buf->nsamples = 0;
            // Overwrite old samples with new samples
            u32 frames = drwav_read_pcm_frames_s16(&deck->wav, FRAMES, buf->data_pcm16);

            //debugFrames = frames;
            // debugPeak = 0;

            // for (u32 j = 0; j < frames * wav.channels; j++)
            // {
            //     int amplitude = abs(buf->data_pcm16[j]);

            //     if (amplitude > debugPeak)
            //     {
            //         debugPeak = amplitude;
            //     }
            // }

            if (frames == 0)
                continue; // end of song, let the other buffers finish

            buf->nsamples = frames;

            // for (u32 i = 0; i < frames * 2; i++)
            // {
            //     buf->data_pcm16[i] *= 0.5f;
            // }
            //volumeChange(buf->data_pcm16, frames, currentVolume);
            applyEq(buf->data_pcm16, frames, deck);
            applyGain(buf->data_pcm16, frames * 2, deck->currentVolume);

            // Make new samples visible to DSP, then queue for playback again
            DSP_FlushDataCache(buf->data_pcm16, frames * BYTESPERSAMPLE);
            ndspChnWaveBufAdd(deck->channel, buf);
            //debugBuffers++;
        }
        anyQueued = true;
    }

    // End of song
    if (!anyQueued)
        audioStop(deck);
}

void audioSetVolume(Deck *deck, float volume)
{
    deck->currentVolume = fmaxf(0.0f, fminf(1.0f, volume));
}

void audioPauseResume(Deck *deck)
{
    if(deck->playing)
    {
        ndspChnSetPaused(deck->channel, !ndspChnIsPaused(deck->channel));
    }
}

// int volumeChange(int16_t *samples, int frames,int volume) {
//     if(playing)
//     {
//         applyGain(samples, frames * 2, volume);
//     }
//     return 0;
// }

void audioExit(Deck* decks)
{
    for (int i = 0; i < 2; i++)
    {
        audioStop(&decks[i]);
    }

    if (ndspReady)
    {
        ndspExit();
        ndspReady = false;
    }

    for (int i = 0; i < 2; i++)
    {
        if (decks[i].audioBuffer != NULL)
        {
            linearFree(decks[i].audioBuffer);
            decks[i].audioBuffer = NULL;
        }
    }
}
