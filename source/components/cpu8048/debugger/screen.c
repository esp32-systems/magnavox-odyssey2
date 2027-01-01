// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   8048 debugger : the screen, as a grid of characters.
//      Date :      16th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (a 5 x 7 font in
//      6 x 8 cells), which platform.c shows. The rows and columns below are from 0, after a
//      blank row at the top and a blank column on the left (and there is a blank row at
//      the bottom, and a blank column on the right) :
//
//          Rows 0-17, columns 0-41     Disassembly from the code address : the address, the
//                                      bytes, then the instruction from column 15 (26
//                                      characters at most)
//          Rows 0-4, columns 43-69     A, PSW, PC ; T, P1, P2 ; R0 to R7 ; the flags, the
//                                      memory bank, and the interrupts : EI or DI, then ET
//                                      if the timer's is on, or IN when in one
//          Rows 7-8, columns 43-69     The cycles, the breakpoint ; the machine's line
//                                      (DBGSetMachine)
//          Rows 10-17, columns 43-69   Its 64 bytes of RAM, 8 to a row, with the registers
//                                      marked
//          Rows 19-26                  Memory from the data address : the address, 16
//                                      bytes each on its own, 16 characters
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "cpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (18)                                                        // Disassembly lines
#define CODE_WIDTH      (26)                                                        // Its text, at most
#define MEMORY_TOP      (19)                                                        // Memory rows
#define MEMORY_LINES    (8)
#define LEFT_MARGIN     (1)                                                         // A blank column each side,
#define TOP_MARGIN      (1)                                                         // and a blank row above and below.
#define REGISTERS       (43)                                                        // Where the registers start
#define PAD_LINES       (8)                                                         // Of its RAM, 8 bytes each

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];                                           // What is shown,
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];                                       // and where the screen is drawn first : only
static uint8_t workShift[GRID_HEIGHT];                                              // the changes are copied.
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };       

/**
 * @brief      Put text in the grid. (Not inlined : GCC's array bounds check, -O2, then
 *             wrongly thinks it runs past the end of the strings.)
 */
static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    row += TOP_MARGIN;
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      Put a hex number in the grid.
 */
static void _Hex(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*X",digits,(unsigned)value);
    _Text(col,row,buffer,colour,background);
}

/**
 * @brief      A register : its name, then its value.
 */
static void _Register(int col,int row,const char *name,uint32_t value,int digits) {
    _Text(col,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    _Hex(col + strlen(name) + 1,row,value,digits,DBG_DATA,DBG_BACKGROUND);
}

static uint64_t frameStart = 0;                                                     // The cycle count when this frame began

/**
 * @brief      The machine calls this when each frame begins.
 */
void DBGNewFrame(void) { frameStart = cpu8048.totalCycles; }

static void _Cycles(int col,int row) {                                              // Since then (a reset can put the count back)
    char buffer[12];
    const uint64_t now = cpu8048.totalCycles;
    snprintf(buffer,sizeof(buffer),"%u",(unsigned)(now < frameStart ? now : now - frameStart));
    _Text(col,row,buffer,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }

    char buffer[96];
    uint16_t a = dbg.codeAddress;                                                   // Disassembly
    for (int row = 0;row < CODE_LINES;row++) {
        bool isPC = (a == cpu8048.pc);
        _Hex(0,row,a,4,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,((int32_t)a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        int size = DBGDisassemble(a,buffer);
        buffer[CODE_WIDTH] = '\0';
        for (int i = 0;i < size;i++) _Hex(5 + i * 3,row,dbgPeek((uint16_t)(a + i)),2,DBG_DATA,DBG_BACKGROUND);
        _Text(15,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a = (uint16_t)(a + size);
    }

    const uint8_t psw = cpu8048.psw;
    const int bank = (psw & CPU_PSW_BS) ? 0x18 : 0;
    _Register(REGISTERS,0,"A",cpu8048.a,2);                                         // The registers
    _Register(REGISTERS + 8,0,"PSW",psw,2);
    _Register(REGISTERS + 16,0,"PC",cpu8048.pc,3);
    _Register(REGISTERS,1,"T",cpu8048.timer,2);
    _Register(REGISTERS + 8,1,"P1",cpu8048.latch[CPU_P1],2);
    _Register(REGISTERS + 16,1,"P2",cpu8048.latch[CPU_P2],2);
    _Text(REGISTERS,2,"R",DBG_ADDRESS,DBG_BACKGROUND);
    for (int i = 0;i < 8;i++) _Hex(REGISTERS + 3 + i * 3,2,cpu8048.ram[bank + i],2,DBG_DATA,DBG_BACKGROUND);
    snprintf(buffer,sizeof(buffer),"%s %s %s %s %s",(psw & CPU_PSW_CY) ? "CY" : "--",(psw & CPU_PSW_AC) ? "AC" : "--",
             (psw & CPU_PSW_F0) ? "F0" : "--",cpu8048.f1 ? "F1" : "--",cpu8048.memoryBank ? "MB1" : "MB0");
    _Text(REGISTERS,4,buffer,DBG_DATA,DBG_BACKGROUND);
    snprintf(buffer,sizeof(buffer),"%s %s",cpu8048.externalEnabled ? "EI" : "DI",cpu8048.inInterrupt ? "IN" : cpu8048.timerEnabled ? "ET" : "--");
    _Text(REGISTERS + 16,4,buffer,DBG_DATA,DBG_BACKGROUND);                         // (IN : in an interrupt)
    _Text(REGISTERS,7,"CY",DBG_ADDRESS,DBG_BACKGROUND);
    _Cycles(REGISTERS + 3,7);
    _Text(REGISTERS,8,"BP",DBG_ADDRESS,DBG_BACKGROUND);                              // The breakpoint, if there is one.
    if (dbg.breakpoint >= 0) _Hex(REGISTERS + 3,8,dbg.breakpoint,4,DBG_DATA,DBG_BACKGROUND);
    else _Text(REGISTERS + 3,8,"----",DBG_DATA,DBG_BACKGROUND);
    if (dbgInfo != NULL) {                                                          // The machine's (the ROM bank).
        buffer[0] = '\0';dbgInfo(0,buffer);
        char *value = strchr(buffer,'\t');                                          // Its name, a tab, and its value
        if (value != NULL) {
            *value++ = '\0';
            _Text(REGISTERS + 12,8,buffer,DBG_ADDRESS,DBG_BACKGROUND);
            _Text(REGISTERS + 15,8,value,DBG_DATA,DBG_BACKGROUND);
        }
    }
    for (int i = 0;i < PAD_LINES * 8;i++) {
        const int row = 10 + i / 8,column = REGISTERS + 3 + (i & 7) * 3;
        if ((i & 7) == 0) _Hex(REGISTERS,row,i,2,DBG_ADDRESS,DBG_BACKGROUND);
        _Hex(column,row,cpu8048.ram[i],2,(i >= bank && i < bank + 8) ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
    }

    a = dbg.dataAddress;                                                            // Memory : 16 bytes, then as text.
    for (int row = MEMORY_TOP;row < MEMORY_TOP + MEMORY_LINES;row++) {
        _Hex(0,row,a,4,DBG_ADDRESS,DBG_BACKGROUND);
        for (int i = 0;i < 16;i++) {
            uint8_t c = dbgPeek((uint16_t)(a + i));
            _Hex(6 + i * 3,row,c,2,DBG_DATA,DBG_BACKGROUND);                         // A byte, a space,
            char ch[2] = { (char)((c >= 0x20 && c < 0x7F) ? c : '.'),'\0' };
            _Text(54 + i,row,ch,DBG_DATA,DBG_BACKGROUND);                            // then the characters.
        }
        a = (uint16_t)(a + 16);
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
