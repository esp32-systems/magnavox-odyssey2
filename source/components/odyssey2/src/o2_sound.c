// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      o2_sound.c
//      Purpose :   The Odyssey 2's sound.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The video chip (o2_vdc.c) makes it, from a bit at a time of 24 that go round. The bit is a level, 0 or as loud as the chip is set to. Here
//      each change of it is put in a queue with its time, and the sound's own task does it that much later. Times are in half pixels.
//
//      What comes out is never below 0, so it is moved to the middle slowly, as the television's capacitor does.
//      (The queue is from mz-700's mz_sound.c.)
//

#include <stdlib.h>
#include "common_module.h"
#include "o2_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (4096)                                                      // A power of 2
#define BEHIND_MS       (36)                                                        // More than a frame and a block
#define MOST_MS         (120)                                                       // Any more, and miss some out
#define LEVEL           (20000.0f / 15)
#define SETTLE          (0.002f)                                                    // How much of the way to the middle in a sample

typedef struct { uint32_t time;uint8_t level; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static uint32_t machineTime = 0;                                                    // How far the machine has got
static uint32_t playTime = 0;                                                       // How far the sound has
static float playPart = 0.0f;                                                       // and part of one
static int rate = 48000;
static volatile bool isOn = true;
static uint8_t level = 0;                                                           // 0-15
static float middle = 0.0f;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

void AUDSetOn(int on) { isOn = on != 0; }
int AUDGetOn(void) { return isOn; }

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    rate = sampleRate;
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(uint8_t to,int64_t now) {
    if (events == NULL || in - GET(out) >= EVENTS) return;                          // (Full : it is running flat out.)
    events[in % EVENTS] = (EVENT){ (uint32_t)now,to };
    SET(in,in + 1);
}

void KEEPINRAM(AUDAdvance)(int64_t now) { SET(machineTime,(uint32_t)now); }

static inline void _Do(const EVENT *e) { level = e->level; }

/**
 * @brief      Some time of it : its level, added up.
 */
static inline float _Run(uint32_t time) { return (float)time * level * LEVEL; }

static float KEEPINRAM(_Sample)(uint32_t until) {
    float sum = 0.0f;
    const uint32_t from = playTime;
    while (out != GET(in)) {
        const EVENT *e = &events[out % EVENTS];
        if ((int32_t)(e->time - until) > 0) break;
        if ((int32_t)(e->time - playTime) > 0) { sum += _Run(e->time - playTime);playTime = e->time; }
        _Do(e);
        SET(out,out + 1);
    }
    if (until != playTime) sum += _Run(until - playTime);
    playTime = until;
    return (until == from) ? 0.0f : sum / (until - from);
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = 0.0f;
    const int clock = MCHThis()->clock;
    const uint32_t now = GET(machineTime);
    const float usual = (float)clock * BEHIND_MS / 1000;
    int32_t behind = (int32_t)(now - playTime);
    if (behind > clock / 1000 * MOST_MS || behind < 0 || average == 0.0f) {     // Faster than real, or restarted
        playTime = now - (uint32_t)usual;
        while (out != GET(in) && (int32_t)(events[out % EVENTS].time - playTime) <= 0) { _Do(&events[out % EVENTS]);SET(out,out + 1); }
        behind = usual;average = usual;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - usual) * (0.015f / (usual / 2));
    change = (change > 0.015f) ? 0.015f : (change < -0.015f) ? -0.015f : change;
    const float step = (float)clock / rate * (1.0f + change);
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t clocks = playPart;
        playPart -= clocks;
        const bool isRunning = (int32_t)(now - playTime) > (int32_t)clocks;         // (Stopped, or slower than real : the same goes on.)
        const float y = isRunning ? _Sample(playTime + clocks) : _Run(clocks) / clocks;
        middle += (y - middle) * SETTLE;
        const int16_t v = isOn ? y - middle : 0;
        *stereo++ = v;*stereo++ = v;
    }
}
