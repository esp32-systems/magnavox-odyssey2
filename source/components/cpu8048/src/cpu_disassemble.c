// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_disassemble.c
//      Purpose :   Intel 8048 disassembler.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The names are Intel's, in lower case. In the table # is the byte that follows, @ at the end an address in this page,
//      & one of 11 bits, and ? isn't an instruction.
//

#include <stdio.h>
#include "cpu_module.h"

static const char *const opcodes[256] = {
    "nop","?","outl bus,a","add a,#","jmp &","en i","?","dec a",
    "ins a,bus","in a,p1","in a,p2","?","movd a,p4","movd a,p5","movd a,p6","movd a,p7",
    "inc @r0","inc @r1","jb0 @","addc a,#","call &","dis i","jtf @","inc a",
    "inc r0","inc r1","inc r2","inc r3","inc r4","inc r5","inc r6","inc r7",
    "xch a,@r0","xch a,@r1","?","mov a,#","jmp &","en tcnti","jnt0 @","clr a",
    "xch a,r0","xch a,r1","xch a,r2","xch a,r3","xch a,r4","xch a,r5","xch a,r6","xch a,r7",
    "xchd a,@r0","xchd a,@r1","jb1 @","?","call &","dis tcnti","jt0 @","cpl a",
    "?","outl p1,a","outl p2,a","?","movd p4,a","movd p5,a","movd p6,a","movd p7,a",
    "orl a,@r0","orl a,@r1","mov a,t","orl a,#","jmp &","strt cnt","jnt1 @","swap a",
    "orl a,r0","orl a,r1","orl a,r2","orl a,r3","orl a,r4","orl a,r5","orl a,r6","orl a,r7",
    "anl a,@r0","anl a,@r1","jb2 @","anl a,#","call &","strt t","jt1 @","da a",
    "anl a,r0","anl a,r1","anl a,r2","anl a,r3","anl a,r4","anl a,r5","anl a,r6","anl a,r7",
    "add a,@r0","add a,@r1","mov t,a","?","jmp &","stop tcnt","?","rrc a",
    "add a,r0","add a,r1","add a,r2","add a,r3","add a,r4","add a,r5","add a,r6","add a,r7",
    "addc a,@r0","addc a,@r1","jb3 @","?","call &","ent0 clk","jf1 @","rr a",
    "addc a,r0","addc a,r1","addc a,r2","addc a,r3","addc a,r4","addc a,r5","addc a,r6","addc a,r7",
    "movx a,@r0","movx a,@r1","?","ret","jmp &","clr f0","jni @","?",
    "orl bus,#","orl p1,#","orl p2,#","?","orld p4,a","orld p5,a","orld p6,a","orld p7,a",
    "movx @r0,a","movx @r1,a","jb4 @","retr","call &","cpl f0","jnz @","clr c",
    "anl bus,#","anl p1,#","anl p2,#","?","anld p4,a","anld p5,a","anld p6,a","anld p7,a",
    "mov @r0,a","mov @r1,a","?","movp a,@a","jmp &","clr f1","?","cpl c",
    "mov r0,a","mov r1,a","mov r2,a","mov r3,a","mov r4,a","mov r5,a","mov r6,a","mov r7,a",
    "mov @r0,#","mov @r1,#","jb5 @","jmpp @a","call &","cpl f1","jf0 @","?",
    "mov r0,#","mov r1,#","mov r2,#","mov r3,#","mov r4,#","mov r5,#","mov r6,#","mov r7,#",
    "?","?","?","?","jmp &","sel rb0","jz @","mov a,psw",
    "dec r0","dec r1","dec r2","dec r3","dec r4","dec r5","dec r6","dec r7",
    "xrl a,@r0","xrl a,@r1","jb6 @","xrl a,#","call &","sel rb1","?","mov psw,a",
    "xrl a,r0","xrl a,r1","xrl a,r2","xrl a,r3","xrl a,r4","xrl a,r5","xrl a,r6","xrl a,r7",
    "?","?","?","movp3 a,@a","jmp &","sel mb0","jnc @","rl a",
    "djnz r0,@","djnz r1,@","djnz r2,@","djnz r3,@","djnz r4,@","djnz r5,@","djnz r6,@","djnz r7,@",
    "mov a,@r0","mov a,@r1","jb7 @","?","call &","sel mb1","jc @","rlc a",
    "mov a,r0","mov a,r1","mov a,r2","mov a,r3","mov a,r4","mov a,r5","mov a,r6","mov a,r7"
};

/**
 * @brief      Disassemble an instruction.
 *
 * @param[in]  address  Where it is
 * @param      read8    Reads memory
 * @param      buffer   The text, 24 characters at most
 *
 * @return     Its length
 */
int CPUDisassemble(uint16_t address,uint8_t (*read8)(uint16_t),char *buffer) {
    const uint8_t op = read8(address),next = read8(address + 1);
    if (opcodes[op][0] == '?') { sprintf(buffer,"?? $%02X",op);return 1; }
    for (const char *p = opcodes[op];*p != '\0';p++) {
        if (*p == '#') { sprintf(buffer,"#$%02X",next);return 2; }
        if (*p == '@' && p[1] == '\0') { sprintf(buffer,"$%03X",((address + 1) & 0xF00) | next);return 2; }
        if (*p == '&') { sprintf(buffer,"$%03X",((op & 0xE0) << 3) | next);return 2; }
        *buffer++ = *p;*buffer = '\0';
    }
    return 1;
}
