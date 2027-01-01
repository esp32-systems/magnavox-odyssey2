// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_execute.h
//      Purpose :   Intel 8048 CPU emulation core.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      This is the emulator itself. It is included by ONE C file of the application, after defining how memory and
//      ports are read and written, so that they are compiled inline :
//
//          #define CPU_READ8(address)          ...     (the program : gives uint8_t, address is 12 bits)
//          #define CPU_READX(address)          ...     (MOVX : 8 bits)
//          #define CPU_WRITEX(address,data)    ...
//          #define CPU_IN(port)                ...     (the pins : CPU_BUS, CPU_P1 or CPU_P2)
//          #define CPU_OUT(port,data)          ...
//          #define CPU_T0()  CPU_T1()          ...     (gives bool)
//          #include "cpu_execute.h"
//
//      Time is in machine cycles, which are 15 of the crystal's. An instruction is one or two, and what it does outside is at its
//      end. The timer counts every 32, and the counter when T1 goes from 1 to 0, which it looks for in every cycle.
//
//      An interrupt is a call to 003 (the line), or 007 (the timer), and nothing else interrupts until RETR. JMP and CALL only go
//      to the first 2K in one, whatever SEL MB said.
//
//      With CPU_DEBUGGER defined CPUExecute() goes through the debugger (debugger/cpu_debugger.h), and the run loop is
//      CPUExecuteInstructions(), which stops before an instruction at a break address.
//

#pragma once

#include "cpu_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#if !defined(CPU_READ8) || !defined(CPU_READX) || !defined(CPU_WRITEX) || !defined(CPU_IN) || !defined(CPU_OUT) || !defined(CPU_T0) || \
    !defined(CPU_T1)
#error "Define the macros at the top before including cpu_execute.h"
#endif

#define TIMER_CYCLES        (32)
#define REG(n)              (cpu8048.ram[((cpu8048.psw & CPU_PSW_BS) ? 0x18 : 0) + (n)])
#define IND(n)              (cpu8048.ram[REG(n) & (CPU_RAM - 1)])

static int _cpuCycles;                                                              // Machine cycles run in this CPUExecute()

int CPUCyclesNow(void) { return _cpuCycles; }

static const uint8_t _times[256] = {                                                // Machine cycles
    1,1,2,2,2,1,1,1,2,2,2,1,2,2,2,2,1,1,2,2,2,1,2,1,1,1,1,1,1,1,1,1,
    1,1,1,2,2,1,2,1,1,1,1,1,1,1,1,1,1,1,2,1,2,1,2,1,1,2,2,1,2,2,2,2,
    1,1,1,2,2,1,2,1,1,1,1,1,1,1,1,1,1,1,2,2,2,1,2,1,1,1,1,1,1,1,1,1,
    1,1,1,1,2,1,1,1,1,1,1,1,1,1,1,1,1,1,2,1,2,1,2,1,1,1,1,1,1,1,1,1,
    2,2,1,2,2,1,2,1,2,2,2,1,2,2,2,2,2,2,2,2,2,1,2,1,2,2,2,1,2,2,2,2,
    1,1,1,2,2,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,1,2,1,2,2,2,2,2,2,2,2,
    1,1,1,1,2,1,2,1,1,1,1,1,1,1,1,1,1,1,2,2,2,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,2,2,1,2,1,2,2,2,2,2,2,2,2,1,1,2,1,2,1,2,1,1,1,1,1,1,1,1,1
};

// *******************************************************************************************
//
//                                     Memory and the stack
//
// *******************************************************************************************

/**
 * @brief      The next byte of the program. The PC goes up in its low 11 bits : only a jump changes A11.
 */
static inline uint8_t _Fetch(void) {
    const uint8_t b = CPU_READ8(cpu8048.pc);
    cpu8048.pc = (cpu8048.pc & 0x800) | ((cpu8048.pc + 1) & 0x7FF);
    return b;
}

static inline uint8_t _Program(uint16_t address) { return CPU_READ8(address); }

static inline uint16_t _Bank(void) { return (cpu8048.memoryBank && !cpu8048.inInterrupt) ? 0x800 : 0; }

static inline void _PortWrite(int port,uint8_t data) { cpu8048.latch[port] = data;CPU_OUT(port,data); }

/**
 * @brief      A conditional jump, in the page that its second byte is in.
 */
static inline void _JumpIf(bool jump) {
    const uint16_t page = cpu8048.pc & 0xF00;
    const uint8_t low = _Fetch();
    if (jump) cpu8048.pc = page | low;
}

/**
 * @brief      Push the PC and the PSW's top four bits (CY AC F0 BS) onto the stack, as a
 *             CALL or an interrupt does. The stack is 8 pairs of bytes at 08-17 : the PC's
 *             low byte, then the PSW's top nibble with the PC's bits 11-8. SP (PSW bits
 *             2-0) counts the pairs, wrapping round after 8.
 */
static void _Push(void) {
    int sp = cpu8048.psw & 7;
    cpu8048.ram[0x08 + sp * 2] = cpu8048.pc & 0xFF;
    cpu8048.ram[0x09 + sp * 2] = (cpu8048.psw & 0xF0) | ((cpu8048.pc >> 8) & 0x0F);
    cpu8048.psw = (cpu8048.psw & ~7) | ((sp + 1) & 7);
}

/**
 * @brief      Pop the PC (RET), and with RETR the PSW's top nibble too.
 *
 * @param[in]  restore  true for RETR : CY AC F0 BS come back as well.
 */
static void _Pop(bool restore) {
    int sp = ((cpu8048.psw & 7) - 1) & 7;
    cpu8048.psw = (cpu8048.psw & ~7) | sp;
    uint8_t high = cpu8048.ram[0x09 + sp * 2];
    cpu8048.pc = cpu8048.ram[0x08 + sp * 2] | ((high & 0x0F) << 8);
    if (restore) cpu8048.psw = (high & 0xF0) | (cpu8048.psw & 0x0F);
}

// *******************************************************************************************
//
//                                          Arithmetic
//
// *******************************************************************************************

/**
 * @brief      ADD and ADDC : A = A + value (+ CY), setting CY (carry out of bit 7) and AC
 *             (carry out of bit 3).
 *
 * @param[in]  value     What is added
 * @param[in]  useCarry  true for ADDC
 */
static void _Add(uint8_t value,bool useCarry) {
    unsigned carry = (useCarry && (cpu8048.psw & CPU_PSW_CY)) ? 1 : 0;
    unsigned r = cpu8048.a + value + carry;
    cpu8048.psw &= ~(CPU_PSW_CY | CPU_PSW_AC);
    if (r > 0xFF) cpu8048.psw |= CPU_PSW_CY;
    if (((cpu8048.a & 0x0F) + (value & 0x0F) + carry) > 0x0F) cpu8048.psw |= CPU_PSW_AC;
    cpu8048.a = (uint8_t)r;
}

/**
 * @brief      DA A : make A packed BCD after adding two packed BCD bytes. CY is set if
 *             the result is over 99, and never cleared.
 */
static void _DecimalAdjust(void) {
    if ((cpu8048.a & 0x0F) > 9 || (cpu8048.psw & CPU_PSW_AC)) {                         // Low digit out of range.
        if (cpu8048.a + 6 > 0xFF) cpu8048.psw |= CPU_PSW_CY;
        cpu8048.a += 6;
    }
    if ((cpu8048.a >> 4) > 9 || (cpu8048.psw & CPU_PSW_CY)) {                           // High digit out of range.
        if (cpu8048.a + 0x60 > 0xFF) cpu8048.psw |= CPU_PSW_CY;
        cpu8048.a += 0x60;
        cpu8048.psw |= CPU_PSW_CY;
    }
}

// *******************************************************************************************
//
//                                  The timer, and interrupts
//
// *******************************************************************************************

static inline void _Count(void) {
    if (++cpu8048.timer != 0) return;
    cpu8048.timerFlag = true;
    if (cpu8048.timerEnabled) cpu8048.timerPending = true;
}

/**
 * @brief      Let time pass.
 */
static inline void _Advance(int cycles) {
    if (cpu8048.timerRunning) {
        _cpuCycles += cycles;
        cpu8048.prescale += cycles;
        if (cpu8048.prescale >= TIMER_CYCLES) { cpu8048.prescale -= TIMER_CYCLES;_Count(); }
    } else if (cpu8048.counterRunning) {
        for (;cycles > 0;cycles--) {
            _cpuCycles++;
            const bool isHigh = CPU_T1();
            if (cpu8048.lastT1 && !isHigh) _Count();
            cpu8048.lastT1 = isHigh;
        }
    } else _cpuCycles += cycles;
}

/**
 * @brief      Take an interrupt, if there is one and it can be.
 */
static inline void _Interrupts(void) {
    if (cpu8048.inInterrupt) return;
    const bool isExternal = cpu8048.intLine && cpu8048.externalEnabled;
    if (!isExternal && !cpu8048.timerPending) return;
    _Advance(2);
    _Push();
    if (!isExternal) cpu8048.timerPending = false;
    cpu8048.pc = isExternal ? 0x003 : 0x007;
    cpu8048.inInterrupt = true;
}

// *******************************************************************************************
//
//                                       The instructions
//
// *******************************************************************************************

/**
 * @brief      Do one, whose first byte has been fetched and its time taken.
 */
static inline void _CPUExecuteOpcode(uint8_t op) {
    switch (op) {
        // -------------------------------------------------------------------
        //      Accumulator : arithmetic and logic. "Rr" is a register, "@Ri"
        //      the RAM R0 / R1 points to, "#" a byte that follows.
        // -------------------------------------------------------------------
        case 0x03: _Add(_Fetch(),false);break;                                      // ADD A,#
        case 0x13: _Add(_Fetch(),true);break;                                       // ADDC A,#
        case 0x60: case 0x61: _Add(IND(op & 1),false);break;                        // ADD A,@Ri
        case 0x70: case 0x71: _Add(IND(op & 1),true);break;                         // ADDC A,@Ri
        case 0x68: case 0x69: case 0x6A: case 0x6B: case 0x6C: case 0x6D: case 0x6E: case 0x6F:
            _Add(REG(op & 7),false);break;                                          // ADD A,Rr
        case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F:
            _Add(REG(op & 7),true);break;                                           // ADDC A,Rr

        case 0x43: cpu8048.a |= _Fetch();break;                                     // ORL A,#
        case 0x40: case 0x41: cpu8048.a |= IND(op & 1);break;                       // ORL A,@Ri
        case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F:
            cpu8048.a |= REG(op & 7);break;                                         // ORL A,Rr
        case 0x53: cpu8048.a &= _Fetch();break;                                     // ANL A,#
        case 0x50: case 0x51: cpu8048.a &= IND(op & 1);break;                       // ANL A,@Ri
        case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
            cpu8048.a &= REG(op & 7);break;                                         // ANL A,Rr
        case 0xD3: cpu8048.a ^= _Fetch();break;                                     // XRL A,#
        case 0xD0: case 0xD1: cpu8048.a ^= IND(op & 1);break;                       // XRL A,@Ri
        case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF:
            cpu8048.a ^= REG(op & 7);break;                                         // XRL A,Rr

        case 0x17: cpu8048.a++;break;                                               // INC A
        case 0x07: cpu8048.a--;break;                                               // DEC A
        case 0x27: cpu8048.a = 0;break;                                             // CLR A
        case 0x37: cpu8048.a = ~cpu8048.a;break;                                    // CPL A
        case 0x47: cpu8048.a = (cpu8048.a << 4) | (cpu8048.a >> 4);break;           // SWAP A : the nibbles
        case 0x57: _DecimalAdjust();break;                                          // DA A
        case 0xE7: cpu8048.a = (cpu8048.a << 1) | (cpu8048.a >> 7);break;           // RL A
        case 0x77: cpu8048.a = (cpu8048.a >> 1) | (cpu8048.a << 7);break;           // RR A
        case 0xF7: {                                                                // RLC A : through CY
            uint8_t carry = (cpu8048.psw & CPU_PSW_CY) ? 1 : 0;
            cpu8048.psw = (cpu8048.psw & ~CPU_PSW_CY) | ((cpu8048.a & 0x80) ? CPU_PSW_CY : 0);
            cpu8048.a = (cpu8048.a << 1) | carry;
            break;
        }
        case 0x67: {                                                                // RRC A : through CY
            uint8_t carry = (cpu8048.psw & CPU_PSW_CY) ? 0x80 : 0;
            cpu8048.psw = (cpu8048.psw & ~CPU_PSW_CY) | ((cpu8048.a & 0x01) ? CPU_PSW_CY : 0);
            cpu8048.a = (cpu8048.a >> 1) | carry;
            break;
        }

        // -------------------------------------------------------------------
        //      Registers and RAM.
        // -------------------------------------------------------------------
        case 0x18: case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F:
            REG(op & 7)++;break;                                                    // INC Rr
        case 0x10: case 0x11: IND(op & 1)++;break;                                  // INC @Ri
        case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xCC: case 0xCD: case 0xCE: case 0xCF:
            REG(op & 7)--;break;                                                    // DEC Rr
        case 0x23: cpu8048.a = _Fetch();break;                                      // MOV A,#
        case 0xF8: case 0xF9: case 0xFA: case 0xFB: case 0xFC: case 0xFD: case 0xFE: case 0xFF:
            cpu8048.a = REG(op & 7);break;                                          // MOV A,Rr
        case 0xF0: case 0xF1: cpu8048.a = IND(op & 1);break;                        // MOV A,@Ri
        case 0xA8: case 0xA9: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
            REG(op & 7) = cpu8048.a;break;                                          // MOV Rr,A
        case 0xA0: case 0xA1: IND(op & 1) = cpu8048.a;break;                        // MOV @Ri,A
        case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
            REG(op & 7) = _Fetch();break;                                           // MOV Rr,#
        case 0xB0: case 0xB1: {                                                     // MOV @Ri,#
            uint8_t d = _Fetch();
            IND(op & 1) = d;
            break;
        }
        case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x2D: case 0x2E: case 0x2F: {
            uint8_t t = REG(op & 7);REG(op & 7) = cpu8048.a;cpu8048.a = t;          // XCH A,Rr
            break;
        }
        case 0x20: case 0x21: {                                                     // XCH A,@Ri
            uint8_t t = IND(op & 1);IND(op & 1) = cpu8048.a;cpu8048.a = t;
            break;
        }
        case 0x30: case 0x31: {                                                     // XCHD A,@Ri : the low nibbles only
            uint8_t m = IND(op & 1);
            IND(op & 1) = (m & 0xF0) | (cpu8048.a & 0x0F);
            cpu8048.a = (cpu8048.a & 0xF0) | (m & 0x0F);
            break;
        }
        case 0xC7: cpu8048.a = cpu8048.psw | 0x08;break;                            // MOV A,PSW (bit 3 reads 1)
        case 0xD7: cpu8048.psw = cpu8048.a | 0x08;break;                            // MOV PSW,A
        case 0xA3:                                                                  // MOVP A,@A : a byte of this page
            cpu8048.a = _Program((cpu8048.pc & 0xF00) | cpu8048.a);                 // of the program (the page of the next instruction).
            break;
        case 0xE3:                                                                  // MOVP3 A,@A : a byte of page 3
            cpu8048.a = _Program(0x300 | cpu8048.a);
            break;

        // -------------------------------------------------------------------
        //      Flags.
        // -------------------------------------------------------------------
        case 0x97: cpu8048.psw &= ~CPU_PSW_CY;break;                                // CLR C
        case 0xA7: cpu8048.psw ^= CPU_PSW_CY;break;                                 // CPL C
        case 0x85: cpu8048.psw &= ~CPU_PSW_F0;break;                                // CLR F0
        case 0x95: cpu8048.psw ^= CPU_PSW_F0;break;                                 // CPL F0
        case 0xA5: cpu8048.f1 = false;break;                                        // CLR F1
        case 0xB5: cpu8048.f1 = !cpu8048.f1;break;                                  // CPL F1
        case 0xC5: cpu8048.psw &= ~CPU_PSW_BS;break;                                // SEL RB0
        case 0xD5: cpu8048.psw |= CPU_PSW_BS;break;                                 // SEL RB1

        // -------------------------------------------------------------------
        //      Jumps and calls. JMP and CALL have address bits 10-8 in the
        //      opcode's top three bits, 7-0 in the next byte, and A11 from
        //      SEL MB0 / MB1.
        // -------------------------------------------------------------------
        case 0x04: case 0x24: case 0x44: case 0x64: case 0x84: case 0xA4: case 0xC4: case 0xE4: {
            uint8_t low = _Fetch();                                                 // JMP addr
            cpu8048.pc = _Bank() | ((op & 0xE0) << 3) | low;
            break;
        }
        case 0x14: case 0x34: case 0x54: case 0x74: case 0x94: case 0xB4: case 0xD4: case 0xF4: {
            uint8_t low = _Fetch();                                                 // CALL addr
            _Push();
            cpu8048.pc = _Bank() | ((op & 0xE0) << 3) | low;
            break;
        }
        case 0x83: _Pop(false);break;                                               // RET
        case 0x93:                                                                  // RETR : the PSW too, and the end of
            _Pop(true);                                                             // an interrupt.
            cpu8048.inInterrupt = false;
            break;
        case 0xB3: {                                                                // JMPP @A : to the byte at A in this
            uint16_t page = cpu8048.pc & 0xF00;                                     // page.
            cpu8048.pc = page | _Program(page | cpu8048.a);
            break;
        }
        case 0xE8: case 0xE9: case 0xEA: case 0xEB: case 0xEC: case 0xED: case 0xEE: case 0xEF:
            REG(op & 7)--;                                                          // DJNZ Rr,addr
            _JumpIf(REG(op & 7) != 0);
            break;
        case 0x12: case 0x32: case 0x52: case 0x72: case 0x92: case 0xB2: case 0xD2: case 0xF2:
            _JumpIf((cpu8048.a >> (op >> 5)) & 1);                                  // JBb : bit b of A set
            break;
        case 0xF6: _JumpIf((cpu8048.psw & CPU_PSW_CY) != 0);break;                  // JC
        case 0xE6: _JumpIf((cpu8048.psw & CPU_PSW_CY) == 0);break;                  // JNC
        case 0xC6: _JumpIf(cpu8048.a == 0);break;                                   // JZ
        case 0x96: _JumpIf(cpu8048.a != 0);break;                                   // JNZ
        case 0xB6: _JumpIf((cpu8048.psw & CPU_PSW_F0) != 0);break;                  // JF0
        case 0x76: _JumpIf(cpu8048.f1);break;                                       // JF1
        case 0x36: _JumpIf(CPU_T0());break;                                         // JT0
        case 0x26: _JumpIf(!CPU_T0());break;                                        // JNT0
        case 0x56: _JumpIf(CPU_T1());break;                                         // JT1
        case 0x46: _JumpIf(!CPU_T1());break;                                        // JNT1
        case 0x16: {                                                                // JTF : timer flag, which it clears
            bool flag = cpu8048.timerFlag;
            cpu8048.timerFlag = false;
            _JumpIf(flag);
            break;
        }
        case 0x86: _JumpIf(cpu8048.intLine);break;                                  // JNI : the line is low

        // -------------------------------------------------------------------
        //      The timer / counter, and the interrupts.
        // -------------------------------------------------------------------
        case 0x42: cpu8048.a = cpu8048.timer;break;                                 // MOV A,T
        case 0x62: cpu8048.timer = cpu8048.a;break;                                 // MOV T,A
        case 0x55:                                                                  // STRT T : count every 32 cycles
            cpu8048.timerRunning = true;cpu8048.counterRunning = false;
            cpu8048.prescale = 0;
            break;
        case 0x45:                                                                  // STRT CNT : count T1's falls
            cpu8048.counterRunning = true;cpu8048.timerRunning = false;
            cpu8048.lastT1 = CPU_T1();
            break;
        case 0x65: cpu8048.timerRunning = cpu8048.counterRunning = false;break;     // STOP TCNT
        case 0x25: cpu8048.timerEnabled = true;break;                               // EN TCNTI
        case 0x35:                                                                  // DIS TCNTI : and forget one waiting
            cpu8048.timerEnabled = false;
            cpu8048.timerPending = false;
            break;
        case 0x05: cpu8048.externalEnabled = true;break;                            // EN I
        case 0x15: cpu8048.externalEnabled = false;break;                           // DIS I

        // -------------------------------------------------------------------
        //      Ports, and the memory outside.
        // -------------------------------------------------------------------
        case 0x08: cpu8048.a = CPU_IN(CPU_BUS);break;                               // INS A,BUS
        case 0x09: case 0x0A:                                                       // IN A,P1 / P2 : a pin is 0 if either pulls it down
            cpu8048.a = CPU_IN(op & 3) & cpu8048.latch[op & 3];break;
        case 0x02: _PortWrite(CPU_BUS,cpu8048.a);break;                             // OUTL BUS,A
        case 0x39: case 0x3A: _PortWrite(op & 3,cpu8048.a);break;                   // OUTL P1 / P2,A
        case 0x88: case 0x89: case 0x8A:                                            // ORL BUS / P1 / P2,#
            _PortWrite(op & 3,cpu8048.latch[op & 3] | _Fetch());break;
        case 0x98: case 0x99: case 0x9A:                                            // ANL BUS / P1 / P2,#
            _PortWrite(op & 3,cpu8048.latch[op & 3] & _Fetch());break;
        case 0x80: case 0x81: cpu8048.a = CPU_READX(REG(op & 1));break;             // MOVX A,@Ri
        case 0x90: case 0x91: CPU_WRITEX(REG(op & 1),cpu8048.a);break;              // MOVX @Ri,A
        case 0x0C: case 0x0D: case 0x0E: case 0x0F:                                 // MOVD A,P4-P7 : there is no 8243 to answer
            cpu8048.a = 0x0F;break;
        case 0xE5: cpu8048.memoryBank = false;break;                                // SEL MB0
        case 0xF5: cpu8048.memoryBank = true;break;                                 // SEL MB1

        default: break;                                                             // NOP, ENT0 CLK, MOVD, and those that aren't instructions
    }
}

/**
 * @brief      Reset : its RAM stays as it was.
 */
void CPUReset(void) {
    cpu8048.a = 0;cpu8048.pc = 0;cpu8048.psw = 0x08;
    cpu8048.f1 = cpu8048.memoryBank = cpu8048.inInterrupt = false;
    cpu8048.timerRunning = cpu8048.counterRunning = cpu8048.timerFlag = cpu8048.timerPending = false;
    cpu8048.externalEnabled = cpu8048.timerEnabled = false;
    cpu8048.timer = cpu8048.prescale = 0;
    cpu8048.totalCycles = 0;
    _PortWrite(CPU_BUS,0xFF);_PortWrite(CPU_P1,0xFF);_PortWrite(CPU_P2,0xFF);
}

/**
 * @brief      Run instructions.
 *
 * @param      cycles  At least this many machine cycles
 *
 * @return     Those run (one more at most, to the end of an instruction, or 3 with an interrupt) : fewer at a break address
 */
#ifdef CPU_DEBUGGER
int KEEPINRAM(CPUExecuteInstructions)(int cycles) {
#else
int KEEPINRAM(CPUExecute)(int cycles) {
#endif
    _cpuCycles = 0;
    while (_cpuCycles < cycles) {
        _Interrupts();
        #ifdef CPU_DEBUGGER
        if ((int32_t)cpu8048.pc == cpu8048.breakAddress[0] || (int32_t)cpu8048.pc == cpu8048.breakAddress[1]) {
            cpu8048.breakHit = true;                                                // A break address : stop before it.
            break;
        }
        #endif
        const uint8_t op = _Fetch();
        _Advance(_times[op]);
        _CPUExecuteOpcode(op);
    }
    cpu8048.totalCycles += _cpuCycles;
    return _cpuCycles;
}

#ifdef CPU_DEBUGGER
/**
 * @brief      CPUExecute(), through the debugger.
 */
int CPUExecute(int cycles) { return DBGExecute(cycles); }
#endif
