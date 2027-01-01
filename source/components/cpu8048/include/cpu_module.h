// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_module.h
//      Purpose :   Intel 8048 CPU emulation, interface.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The CPU is compiled into the application's machine : include cpu_execute.h in one C file, with the macros that say how
//      it gets at everything outside it. (From the Mindset's mcs48, with the interrupts' A11 and the external memory added.)
//

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "common_module.h"

#define CPU_RAM             (64)                                                    // Bytes in it

//
//      The CPU's state. It can be read or changed between calls to CPUExecute(), not during one.
//
typedef struct _CPU8048State {
    uint8_t a,psw;                                                                  // PSW : CY AC F0 BS 1 and the stack pointer
    uint16_t pc;                                                                    // 12 bits
    bool f1;
    bool memoryBank;                                                                // SEL MB1 : A11 for the next JMP or CALL
    uint8_t ram[CPU_RAM];                                                           // R0-R7 at 00, the stack at 08, the other R0-R7 at 18
    uint8_t latch[3];                                                               // What was written to BUS, P1 and P2
    uint8_t timer,prescale;                                                         // The count, and machine cycles towards the next
    bool timerRunning,counterRunning;                                               // STRT T, STRT CNT
    bool timerFlag;                                                                 // For JTF
    bool lastT1;
    bool intLine;                                                                   // Interrupt request (CPUSetINT)
    bool externalEnabled,timerEnabled,timerPending;
    bool inInterrupt;                                                               // Until RETR, and A11 is 0
    int32_t breakAddress[2];                                                        // Debugger : the breakpoint, step over (-1 none)
    bool breakHit;                                                                  // and a stop at one
    uint64_t totalCycles;                                                           // Machine cycles run since the reset
} CPU8048STATE;

extern CPU8048STATE cpu8048;

#define CPU_PSW_CY          (0x80)
#define CPU_PSW_AC          (0x40)
#define CPU_PSW_F0          (0x20)
#define CPU_PSW_BS          (0x10)                                                  // The registers at 18
enum { CPU_BUS,CPU_P1,CPU_P2 };                                                     // Its ports

void CPUSetINT(bool asserted);                                                      // The request line : taken when it can be

//
//      Disassembly (src/cpu_disassemble.c) : read8 reads memory.
//
int CPUDisassemble(uint16_t address,uint8_t (*read8)(uint16_t),char *buffer);       // Returns the length in bytes

//
//      These are in cpu_execute.h, which one C file of the application includes after defining how memory is read and written.
//
void CPUReset(void);                                                                // Its RAM is left as it was
int CPUExecute(int cycles);                                                         // Run for at least so many machine cycles : returns those run
int CPUCyclesNow(void);                                                             // In CPUExecute() : machine cycles so far
