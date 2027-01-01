// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      o2_machine.c
//      Purpose :   The Odyssey 2 : its memory, ports and frames.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The program is 4K, and the CPU can't write to it :
//
//          000     The CPU's own ROM, 1K : the start, choosing a game, drawing, sound, the keyboard and the joysticks
//          400     The cartridge (o2_cartridge.c). C00 is the same as 800
//
//      MOVX gets at 256 bytes, and the CPU's ports say what is there :
//
//          P1  0, 1    The cartridge's bank
//              2       0 : the keyboard and joysticks can be read
//              3       0 : the video chip is there
//              4       0 : the 128 bytes of RAM are, in the first half
//              6       1 : reads are only from the RAM, and writes only to the video chip, so that it can be copied
//              7       0 : the background and grid are bright
//          P2  0-2     The row of the keyboard, out. 0 and 1 are the joysticks as well, which are read from the bus
//              4       0 : a key in that row is down
//              5-7     and which
//
//      T1 is 1 while the television's beam is going back. The video chip interrupts when the picture ends, and can when its sound has all
//      been played.
//
//      In America the clock is 7.15909MHz, which here is half a pixel. The CPU's crystal is 3/4 of it, and it does a machine cycle in 15 of those,
//      so that is 20 half pixels. In Europe it is 7.0938MHz and 18. They don't wait for each other.
//
//      The CPU runs to the end of each line's picture. The video chip draws when something in it is changed, as far as the beam has got, and then.
//

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "common_module.h"
#include "o2_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define PAGES           (4)
#define P1_NO_KEYS      (0x04)
#define P1_NO_VDC       (0x08)
#define P1_NO_RAM       (0x10)
#define P1_COPY         (0x40)
#define P1_DIM          (0x80)

static const MCHMODEL models[MODELS] = {
    { "Odyssey 2",ROM_BIOS,7159090,20,455,263,263,true },
    { "Videopac G7000",ROM_BIOS,7093790,18,456,313,312,false },
    { "Videopac C52",ROM_C52,7124800,18,456,313,312,false }
};
static const MCHROM romFiles[ROMS] = {
    { "o2bios.rom",ROM_MOST,false },{ "c52.rom",ROM_MOST,true },{ "charset_i8244.bin",CHARACTERS_SIZE,true }
};

static uint8_t roms[ROM_C52 + 1][ROM_MOST];
static bool hasROM[ROMS];
static uint8_t ram[RAM_SIZE];
static uint8_t *readPage[PAGES];
static uint8_t nothing[CART_PAGE];                                                  // Read where there is nothing
static int model = MODEL_ODYSSEY2;
static const MCHMODEL *this = &models[MODEL_ODYSSEY2];

static uint32_t resets = 0;
static int64_t frameStart = 0;                                                      // Ever
static int64_t before = 0;                                                          // and up to this CPUExecute()

int CPUCyclesNow(void);
int64_t MCHClock(void) { return frameStart; }
int64_t KEEPINRAM(MCHNow)(void) { return before + CPUCyclesNow() * this->cycle; }
const MCHMODEL *MCHModel(int n) { return &models[n]; }
const MCHMODEL *MCHThis(void) { return this; }
const MCHROM *MCHROMFile(int n) { return &romFiles[n]; }
int MCHGetModel(void) { return model; }
bool MCHHasROM(int n) { return hasROM[models[n].rom]; }
int MCHFrameTime(void) { return (int)((int64_t)this->line * this->lines * 1000000 / this->clock); }

static inline int _Time(void) { return (int)(MCHNow() - frameStart); }              // In the frame

// *******************************************************************************************
//
//                                      Memory and the ports
//
// *******************************************************************************************

/**
 * @brief      Work out what is where in the program.
 */
static void KEEPINRAM(_MakeMap)(void) {
    readPage[0] = roms[this->rom];
    for (int p = 1;p < PAGES;p++) {
        uint8_t *memory = CARPage(p,cpu8048.latch[CPU_P1]);
        readPage[p] = (memory != NULL) ? memory : nothing;
    }
}

uint8_t MCHPeek(uint16_t a) {
    if (a < PAGES * CART_PAGE) return readPage[a / CART_PAGE][a % CART_PAGE];
    if (a >= PEEK_RAM && a < PEEK_RAM + RAM_SIZE) return ram[a - PEEK_RAM];
    if (a >= PEEK_VDC && a < PEEK_VDC + VDC_SIZE) return VDCPeek(a - PEEK_VDC);
    return (a >= PEEK_CPU && a < PEEK_CPU + CPU_RAM) ? cpu8048.ram[a - PEEK_CPU] : 0xFF;
}

void MCHPoke(uint16_t a,uint8_t data) {
    if (a < PAGES * CART_PAGE) { if (readPage[a / CART_PAGE] != nothing) readPage[a / CART_PAGE][a % CART_PAGE] = data; }
    else if (a >= PEEK_RAM && a < PEEK_RAM + RAM_SIZE) ram[a - PEEK_RAM] = data;
    else if (a >= PEEK_VDC && a < PEEK_VDC + VDC_SIZE) VDCPoke(a - PEEK_VDC,data);
    else if (a >= PEEK_CPU && a < PEEK_CPU + CPU_RAM) cpu8048.ram[a - PEEK_CPU] = data;
}

static uint8_t KEEPINRAM(_ReadX)(uint8_t a) {
    const uint8_t p1 = cpu8048.latch[CPU_P1];
    uint8_t data = 0xFF;
    if (!(p1 & P1_NO_RAM) && a < RAM_SIZE) data &= ram[a];
    if (!(p1 & (P1_NO_VDC | P1_COPY))) data &= VDCRead(a,_Time());
    return data;
}

static void KEEPINRAM(_WriteX)(uint8_t a,uint8_t data) {
    const uint8_t p1 = cpu8048.latch[CPU_P1];
    if (!(p1 & P1_COPY)) {
        if (CARWrite(a,data,p1)) _MakeMap();
        if (!(p1 & P1_NO_RAM) && a < RAM_SIZE) ram[a] = data;
    }
    if (!(p1 & P1_NO_VDC)) VDCWrite(a,data,_Time());
}

static uint8_t KEEPINRAM(_In)(int port) {
    if (port == CPU_P1 || (cpu8048.latch[CPU_P1] & P1_NO_KEYS)) return 0xFF;
    const int row = cpu8048.latch[CPU_P2] & 7;
    if (port == CPU_BUS) return (row < STICKS) ? ~CONStick(row) : 0xFF;
    const uint8_t keys = (row < KEY_ROWS) ? CONKeys(row) : 0;
    if (keys == 0) return 0xFF;
    int key = 7;                                                                    // (Of several, the chip gives the last.)
    while (!(keys & (1 << key))) key--;
    return ((7 - key) << 5) | 0x0F;
}

static void KEEPINRAM(_Out)(int port,uint8_t data) {
    static uint8_t was = 0xFF;
    if (port != CPU_P1 || data == was) return;
    if ((data ^ was) & P1_DIM) VDCSetBright(!(data & P1_DIM),_Time());
    was = data;
    _MakeMap();
}

#define CPU_READ8(a)            (readPage[(a) / CART_PAGE][(a) % CART_PAGE])
#define CPU_READX(a)            _ReadX(a)
#define CPU_WRITEX(a,d)         _WriteX(a,d)
#define CPU_IN(p)               _In(p)
#define CPU_OUT(p,d)            _Out(p,d)
#define CPU_T0()                (true)                                              // The Voice's, and there isn't one
#define CPU_T1()                VDCIsBlank(_Time())
#include "cpu_execute.h"

void MCHGetDebugInfo(int n,char *buffer) {
    if (n != 0) return;
    const int time = (int)(before - frameStart);
    sprintf(buffer,"LN\t%d VC %02X",time / this->line,VDCPeek(0xA0));
}

// *******************************************************************************************
//
//                                     Starting, and reset
//
// *******************************************************************************************

bool MCHInitialise(void) {
    memset(nothing,0xFF,sizeof(nothing));
    memcpy(vdcCharacters,ownCharacters,CHARACTERS_SIZE);
    _MakeMap();
    return VIDInitialise();
}

void MCHSetROM(int n,const uint8_t *data) {
    if (data == NULL) return;
    memcpy((n == ROM_CHARACTERS) ? vdcCharacters : roms[n],data,romFiles[n].size);
    hasROM[n] = true;
}

bool MCHSetModel(int n) {
    if (!MCHHasROM(n)) return false;
    model = n;this = &models[n];
    return true;
}

/**
 * @brief      The console's RESET button : it resets the CPU, and nothing else.
 */
void MCHPressReset(void) {
    resets++;
    CPUReset();_MakeMap();
}

void MCHReset(void) {
    memset(ram,0,sizeof(ram));memset(cpu8048.ram,0,sizeof(cpu8048.ram));
    CARReset();VDCReset();
    MCHPressReset();
    CPUSetINT(false);
    VIDRedraw();
}

// *******************************************************************************************
//
//                                           A frame
//
// *******************************************************************************************

/**
 * @brief      Run the CPU to a time. It can take several goes, as the debugger may stop it.
 *
 * @return     false if it was reset on the way, or it is all being closed.
 */
static bool KEEPINRAM(_RunTo)(int64_t time) {
    const uint32_t was = resets;
    while (before < time) {
        const int ran = CPUExecute((int)((time - before + this->cycle - 1) / this->cycle));
        before += ran * this->cycle;_cpuCycles = 0;
        MCHGetStatistics()->cycles += ran;
        #ifdef CPU_DEBUGGER
        if (!COMAppRunning()) return false;                                         // (The debugger ran nothing.)
        #endif
        if (resets != was) return false;
    }
    return true;
}

void KEEPINRAM(MCHRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    CONUpdate();
    VDCStartFrame(draw,draw && VIDStart());
    for (int line = 0;line < this->lines;line++) {
        const int blank = line * this->line + VDC_BLANK;
        if (!_RunTo(frameStart + blank)) { frameStart = before;return; }
        VDCLineBlank(line,blank);
        if (draw && line == VDC_LAST_LINE) VIDEnd();
    }
    if (!_RunTo(frameStart + this->line * this->lines)) { frameStart = before;return; }
    frameStart += this->line * this->lines;
    AUDAdvance(frameStart);
}
