// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      o2_module.h
//      Purpose :   The Magnavox Odyssey 2, and the Philips Videopac.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The machine, and what goes with it. (The framework is the Fairchild Channel F emulator's.)
//

#pragma once

#ifndef RUNTIME
#include "sdkconfig.h"
#endif
#include <stdint.h>
#include <stdbool.h>
#include "cpu_module.h"

enum { MODEL_ODYSSEY2,MODEL_G7000,MODEL_C52,MODELS };
enum { ROM_BIOS,ROM_C52,ROM_CHARACTERS,ROMS };                                      // The 8048's, the French one's, and the video chip's

//
//      Time is in the video chip's half pixels : 455 or 456 in each of the television's lines.
//
typedef struct {
    const char *name;
    int rom;
    int clock;                                                                      // Half pixels a second
    int cycle;                                                                      // and in one of the CPU's machine cycles
    int line,lines;                                                                 // Half pixels in a line, and lines in a frame
    int lastBlank;                                                                  // The last line that the blank at the bottom is in
    bool isAmerican;                                                                // An 8244, and not an 8245
} MCHMODEL;

typedef struct {
    const char *file;
    int size;
    bool isOptional;
} MCHROM;

#define MCH_NORMAL      (100)                                                       // Speeds are percentages
#define MCH_MAX_SPEED   (1600)
#define MCH_MIN_SPEED   (25)
#define ROM_MOST        (0x0400)
#define ROM_DIRECTORY   "magnavox-odyssey2"
#define CHARACTERS_SIZE (0x0200)                                                    // 64, of 8 bytes
#define RAM_SIZE        (0x0080)                                                    // Outside the CPU
#define VDC_SIZE        (0x0100)                                                    // The video chip's registers

//
//      MCHPeek() has the program at 0000, and above it what the CPU can only get at in other ways.
//
#define PEEK_RAM        (0x1000)
#define PEEK_VDC        (0x1100)
#define PEEK_CPU        (0x1200)                                                    // The RAM in the CPU
#define PEEK_SIZE       (0x2000)

#define SEEN_TOP        (2)                                                         // The first line of the picture that is shown,
#define SEEN_HEIGHT     (240)                                                       // and how many
#define SEEN_WIDTH      (360)                                                       // Half pixels
typedef struct {
    uint8_t row;                                                                    // 0-239
    bool all;                                                                       // Draw it even if it is the same
    uint8_t pixels[SEEN_WIDTH];                                                     // Red 1, green 2, blue 4, bright 8
} MCHLINE;

typedef struct {
    uint64_t cycles,busy;                                                           // The CPU's machine cycles, and microseconds
    uint32_t frames,drawn;
} MCHSTATISTICS;

//      o2_machine.c
bool MCHInitialise(void);                                                           // false if there isn't enough memory
const MCHROM *MCHROMFile(int rom);
void MCHSetROM(int rom,const uint8_t *data);
bool MCHHasROM(int model);                                                          // All that it needs
bool MCHSetModel(int model);                                                        // Then reset it. false if it has no ROM
int MCHGetModel(void);
const MCHMODEL *MCHModel(int model);
const MCHMODEL *MCHThis(void);                                                      // The one that it is
void MCHReset(void);                                                                // Turn it off, and on
void MCHPressReset(void);                                                           // The console's RESET button
void MCHRunFrame(bool draw);
int64_t MCHClock(void);                                                             // The time since the start, at the frame's start
int64_t MCHNow(void);                                                               // and now
int MCHFrameTime(void);                                                             // Microseconds
uint8_t MCHPeek(uint16_t address);
void MCHPoke(uint16_t address,uint8_t data);                                        // Any of it, the ROM too
void MCHGetDebugInfo(int n,char *buffer);                                           // A name, a tab and a value
//      o2_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int percent);                                                      // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);
//      o2_vdc.c : the video chip, an 8244 or 8245. Times are since the frame began.
#define VDC_BLANK       (366)                                                       // Where the blank at the end of a line starts
#define VDC_LAST_LINE   (242)                                                       // Of the picture
extern uint8_t vdcCharacters[CHARACTERS_SIZE];
void VDCReset(void);
void VDCStartFrame(bool draw,bool all);
uint8_t VDCRead(uint8_t address,int time);
void VDCWrite(uint8_t address,uint8_t data,int time);
void VDCSetBright(bool on,int time);                                                // P17 : the background and the grid
bool VDCIsBlank(int time);                                                          // What T1 is
void VDCLineBlank(int line,int time);                                               // The machine calls this at each
uint8_t VDCPeek(uint8_t address);
void VDCPoke(uint8_t address,uint8_t data);
//      o2_characters.c
extern const uint8_t ownCharacters[CHARACTERS_SIZE];                                // For when there isn't the chip's own ROM
//      o2_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
bool VIDStart(void);                                                                // A frame : true if all of it is to be drawn
void VIDLine(const MCHLINE *l);
void VIDEnd(void);
//      o2_sound.c
bool AUDInitialise(int sampleRate);
void AUDWrite(uint8_t level,int64_t now);                                           // 0-15
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
void AUDSetOn(int on);                                                              // The menu's "Sound"
int AUDGetOn(void);
//      o2_cartridge.c
#define CART_MOST       (0x4000)
#define CART_TITLE      (33)
#define CART_PAGE       (0x0400)                                                    // The program is in 4 of these. The first is the console's
const char *CARCheck(int32_t size);                                                 // NULL, or what is wrong with a file
const char *CARInsert(const char *name);                                            // On the storage, "" for none. Then the machine is to be reset
const char *CARInsertData(const char *name,const uint8_t *data,int32_t size);       // Or one that has been read
uint8_t *CARPage(int page,uint8_t p1);                                              // What is in 1-3, with this in P1. NULL for nothing
bool CARWrite(uint8_t address,uint8_t data,uint8_t p1);                             // MOVX : true if it changes what is where
void CARReset(void);                                                                // Turned off, and on
bool CARIsIn(void);
const char *CARWhere(void);                                                         // Its file, or ""
const char *CARTitle(void);
//      o2_controls.c
#define STICKS          (2)
#define PLAYERS         (2)
#define KEY_ROWS        (6)
enum { STICK_UP = 1,STICK_RIGHT = 2,STICK_DOWN = 4,STICK_LEFT = 8,STICK_FIRE = 16 };
enum { FIRST_BOTH,FIRST_STICK_1,FIRST_STICK_2,FIRST_CHOICES };                      // Which the first player has
void CONUpdate(void);                                                               // Once a frame
uint8_t CONStick(int n);                                                            // A bit is 1 for what is pushed
uint8_t CONKeys(int row);                                                           // or down
void CONHoldStick(int n,uint8_t bits);                                              // From control.py
void CONHoldKeys(int row,uint8_t bits);
bool CONAddHold(const char *spec);                                                  // -hold 1U@1000-2000 : milliseconds. false if it isn't understood
void CONSetGamepad(int n,uint8_t bits,bool isOne);                                  // What a gamepad has, and if it presses the 1 key
void CONSetFirst(int which);
int CONGetFirst(void);
