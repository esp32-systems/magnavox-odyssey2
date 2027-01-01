// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      harness.c
//      Purpose :   Tests the 8048 core : results, flags and times that can be worked out from its manual.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Arithmetic is compared, for every pair of bytes, with what it should be worked out another way, each instruction's time and
//      length with Intel's table, and the rest is small programs. Exits 1 if any is wrong.
//

#include <stdio.h>
#include <string.h>
#include "cpu_module.h"

static uint8_t memory[0x1000],outside[256],pins[3],wrote[3];
static bool t0,t1;
#define CPU_READ8(a)            (memory[(a) & 0xFFF])
#define CPU_READX(a)            (outside[a])
#define CPU_WRITEX(a,d)         outside[a] = (d)
#define CPU_IN(p)               (pins[p])
#define CPU_OUT(p,d)            wrote[p] = (d)
#define CPU_T0()                (t0)
#define CPU_T1()                (t1)
#include "cpu_execute.h"

static int failures = 0,checks = 0;

static void _Check(bool ok,const char *what,int value) {
    checks++;
    if (!ok && failures++ < 20) printf("Wrong : %s (%X)\n",what,value);
}

/**
 * @brief      Put a program at 010 and run some of its instructions.
 *
 * @return     The machine cycles they took
 */
static int _Run(const uint8_t *code,int size,int instructions) {
    int cycles = 0;
    memcpy(memory + 0x10,code,size);
    cpu8048.pc = 0x10;
    while (instructions-- > 0) cycles += CPUExecute(1);
    return cycles;
}
#define RUN(n,...)  _Run((const uint8_t[]){ __VA_ARGS__ },sizeof((const uint8_t[]){ __VA_ARGS__ }),n)
#define FLAGS       (cpu8048.psw & (CPU_PSW_CY | CPU_PSW_AC))

static void _Arithmetic(void) {
    for (int a = 0;a < 256;a++) for (int b = 0;b < 256;b++) for (int carry = 0;carry < 2;carry++) {
        const int sum = a + b + carry,half = (a & 15) + (b & 15) + carry;
        cpu8048.psw = carry ? CPU_PSW_CY : 0;cpu8048.a = a;cpu8048.ram[3] = b;
        RUN(1,0x7B);                                                                // addc a,r3
        _Check(cpu8048.a == (sum & 0xFF) && FLAGS == ((sum > 255 ? CPU_PSW_CY : 0) | (half > 15 ? CPU_PSW_AC : 0)),"addc",a << 8 | b);
        cpu8048.psw = CPU_PSW_CY;cpu8048.a = a;
        RUN(1,0x03,b);                                                              // add a,#
        _Check(cpu8048.a == ((a + b) & 0xFF) && ((cpu8048.psw & CPU_PSW_CY) != 0) == (a + b > 255),"add",a << 8 | b);
        if ((a & 15) > 9 || a > 0x99 || (b & 15) > 9 || b > 0x99) continue;
        const int decimal = (a >> 4) * 10 + (a & 15) + (b >> 4) * 10 + (b & 15) + carry,shown = decimal % 100;
        cpu8048.psw = carry ? CPU_PSW_CY : 0;cpu8048.a = a;cpu8048.ram[3] = b;
        RUN(2,0x7B,0x57);                                                           // addc a,r3 : da a
        _Check(cpu8048.a == ((shown / 10) << 4 | shown % 10) && ((cpu8048.psw & CPU_PSW_CY) != 0) == (decimal > 99),"da",a << 8 | b);
    }
    for (int a = 0;a < 256;a++) {
        cpu8048.psw = CPU_PSW_CY;cpu8048.a = a;
        RUN(1,0xF7);_Check(cpu8048.a == ((a << 1 | 1) & 0xFF) && (cpu8048.psw & CPU_PSW_CY) == (a & 0x80),"rlc",a);
        cpu8048.psw = 0;cpu8048.a = a;
        RUN(1,0x67);_Check(cpu8048.a == a >> 1 && (cpu8048.psw >> 7) == (a & 1),"rrc",a);
        cpu8048.a = a;RUN(1,0xE7);_Check(cpu8048.a == ((a << 1 | a >> 7) & 0xFF),"rl",a);
        cpu8048.a = a;RUN(1,0x77);_Check(cpu8048.a == ((a >> 1 | a << 7) & 0xFF),"rr",a);
        cpu8048.a = a;RUN(1,0x47);_Check(cpu8048.a == ((a << 4 | a >> 4) & 0xFF),"swap",a);
        cpu8048.a = a;RUN(1,0x37);_Check(cpu8048.a == 255 - a,"cpl",a);
        for (int bit = 0;bit < 8;bit++) { cpu8048.a = a;RUN(1,0x12 | bit << 5,0x80);_Check((cpu8048.pc == 0x80) == ((a >> bit) & 1),"jb",a); }
    }
}

//
//      Each instruction's machine cycles, from Intel's table, and those that have two bytes. 0 : not one
//
static const char *const times[16] = {
    "1022210122202222","1122212111111111","1102212111111111","1120212102202222",
    "1112212111111111","1122212111111111","1110210111111111","1120212111111111",
    "2202212022202222","2222212122202222","1102210111111111","2222212022222222",
    "0000212111111111","1122210111111111","0002212122222222","1120212111111111"
};

static uint8_t _Read(uint16_t a) { return memory[a & 0xFFF]; }

static void _Times(void) {
    char buffer[32];
    for (int op = 0;op < 256;op++) {
        const int time = times[op >> 4][op & 15] - '0';
        memory[0x10] = op;memory[0x11] = 0;
        const int length = CPUDisassemble(0x10,_Read,buffer);
        if (time == 0) { _Check(buffer[0] == '?' && length == 1,"not an instruction",op);continue; }
        cpu8048.psw = 0;cpu8048.a = 0;cpu8048.ram[0] = cpu8048.ram[1] = 0x20;
        cpu8048.timerRunning = cpu8048.counterRunning = cpu8048.inInterrupt = false;
        _Check(RUN(1,op,0) == time,buffer,op);
        const bool isJump = (op & 15) == 4 || (op & 0x1F) == 0x12 || (op >= 0xE8 && op < 0xF0) || op == 0x83 || op == 0x93 || op == 0xB3 ||
                            ((op & 15) == 6 && op != 0);
        if (!isJump) _Check(cpu8048.pc == 0x10 + length,buffer,cpu8048.pc);
        CPUSetINT(false);CPUReset();
    }
}

static void _Programs(void) {
    CPUReset();
    _Check(wrote[CPU_P1] == 0xFF && cpu8048.pc == 0 && cpu8048.psw == 8,"reset",cpu8048.pc);
    RUN(1,0x74,0x20);                                                               // call 320
    _Check(cpu8048.pc == 0x320 && cpu8048.ram[8] == 0x12 && cpu8048.psw == 9,"call",cpu8048.pc);
    memory[0x320] = 0x83;CPUExecute(1);                                             // ret
    _Check(cpu8048.pc == 0x12 && cpu8048.psw == 8,"ret",cpu8048.pc);
    RUN(2,0xF5,0x04,0x20);                                                          // sel mb1 : jmp 020
    _Check(cpu8048.pc == 0x820,"sel mb1",cpu8048.pc);
    cpu8048.pc = 0x7FF;memory[0x7FF] = 0;CPUExecute(1);_Check(cpu8048.pc == 0,"the PC stays in its 2K",cpu8048.pc);
    RUN(4,0xD5,0xB8,0x55,0xC5,0xB8,0x20);                                           // sel rb1 : mov r0,#55 : sel rb0 : mov r0,#20
    _Check(cpu8048.ram[0x18] == 0x55 && cpu8048.ram[0] == 0x20,"register banks",cpu8048.ram[0x18]);
    RUN(4,0xB8,0x40 | 0x22,0xB0,0x77,0x23,0x0F,0x30);                               // mov r0,#62 : mov @r0,#77 : mov a,#0f : xchd
    _Check(cpu8048.ram[0x22] == 0x7F && cpu8048.a == 7,"64 bytes, and xchd",cpu8048.ram[0x22]);
    RUN(4,0xB9,0x99,0x23,0x42,0x91,0x81);outside[0x99]++;CPUSetINT(false);
    RUN(1,0x81);_Check(cpu8048.a == 0x43,"movx",cpu8048.a);
    RUN(3,0x23,0xF0,0x39,0x99,0x3F);_Check(wrote[CPU_P1] == 0x30,"anl p1",wrote[CPU_P1]);
    pins[CPU_P1] = 0x9F;RUN(1,0x09);_Check(cpu8048.a == 0x10,"in a,p1",cpu8048.a);
    memory[0x3FE] = 0x16;memory[0x3FF] = 0x44;cpu8048.timerFlag = true;cpu8048.pc = 0x3FE;CPUExecute(1);
    _Check(cpu8048.pc == 0x344 && !cpu8048.timerFlag,"jtf at the end of a page",cpu8048.pc);
    memory[0x380] = 0x66;RUN(2,0x23,0x80,0xE3);_Check(cpu8048.a == 0x66,"movp3",cpu8048.a);
}

static void _Interrupts8048(void) {
    CPUReset();memset(memory,0,sizeof(memory));                                     // (It runs on into NOPs.)
    memory[3] = 0x04;memory[4] = 0x40;memory[7] = 0x93;memory[0x40] = 0x93;
    CPUSetINT(true);RUN(2,0x05,0xF5);                                               // en i : sel mb1, which the interrupt is before
    _Check(cpu8048.pc == 4 + 0x3C && cpu8048.inInterrupt,"an interrupt, and its jmp",cpu8048.pc);
    CPUSetINT(false);CPUExecute(1);_Check(cpu8048.pc == 0x11 && !cpu8048.inInterrupt,"retr",cpu8048.pc);
    CPUExecute(1);CPUSetINT(true);CPUExecute(1);                                    // sel mb1, and then another
    _Check(cpu8048.pc == 0x40,"a jmp in one is in the first 2K",cpu8048.pc);
    CPUSetINT(false);CPUExecute(1);
    CPUReset();memory[0x40] = memory[7] = 0;
    RUN(4,0x23,0xFE,0x62,0x25,0x55);                                                // mov a,#fe : mov t,a : en tcnti : strt t
    int cycles = 0;
    while (!cpu8048.inInterrupt && cycles < 200) cycles += CPUExecute(1);
    _Check(cycles >= 64 && cycles <= 68 && cpu8048.timerFlag,"the timer's interrupt",cycles);
    CPUReset();t1 = true;
    RUN(4,0x23,0xFD,0x62,0x45,0x00);                                                // mov a,#fd : mov t,a : strt cnt : nop
    for (int i = 0;i < 3;i++) { _Check(!cpu8048.timerFlag,"counting T1",i);t1 = false;CPUExecute(1);t1 = true;CPUExecute(1); }
    _Check(cpu8048.timerFlag && cpu8048.timer == 0,"counted T1",cpu8048.timer);
}

int main(void) {
    CPUReset();
    _Arithmetic();_Times();_Programs();_Interrupts8048();
    printf("%d checks, %d wrong\n",checks,failures);
    return failures != 0;
}
