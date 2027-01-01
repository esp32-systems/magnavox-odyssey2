// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      o2_controls.c
//      Purpose :   The keyboard, and the joysticks.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The console has a keyboard of 48 keys, flat ones, and most are where a PC has them. A program reads a row of 8 at a time.
//
//          + and the numeric keypad's +, * and / are the sums' keys. Shift and = is + too, and Shift and 8 is the times key
//          Backspace is CLEAR, and Return ENTER
//
//      The joysticks go eight ways, and have a button :
//
//          First player        The arrows, and Ctrl
//          Second player       The numeric keypad's 8, 4, 6 and 2 (or 5), and its 0
//
//      A game for one player may want either joystick, and there is no rule about which. So the first player has both, until the menu says which one.
//
//      Gamepads (input.c), control.py and -hold can hold them as well.
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "o2_module.h"

#define MOST_HOLDS      (32)
#define ROW_KEYS        (8)
#define WAYS            (5)
#define NUMBER_ROW      (0)
#define ONE_KEY         (0x02)                                                      // The 1, in that row

static const uint8_t keyCodes[KEY_ROWS][ROW_KEYS] = {                               // In the order of the bits
    { KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7 },
    { KEY_8,KEY_9,0,0,KEY_SPACE,KEY_SLASH,KEY_L,KEY_P },
    { KEY_KPPLUS,KEY_W,KEY_E,KEY_R,KEY_T,KEY_U,KEY_I,KEY_O },
    { KEY_Q,KEY_S,KEY_D,KEY_F,KEY_G,KEY_H,KEY_J,KEY_K },
    { KEY_A,KEY_Z,KEY_X,KEY_C,KEY_V,KEY_B,KEY_M,KEY_DOT },
    { KEY_MINUS,KEY_KPASTERISK,KEY_KPSLASH,KEY_EQUAL,KEY_Y,KEY_N,KEY_BACKSPACE,KEY_ENTER }
};
static const char names[KEY_ROWS][ROW_KEYS+1] = {                                   // In -hold. _ is the space, c CLEAR and e ENTER
    "01234567","89~~_?LP","+WERTUIO","QSDFGHJK","AZXCVBM.","-*/=YNce"
};
static const uint8_t stickCodes[PLAYERS][WAYS][2] = {                               // Up, right, down, left and the button
    { { KEY_UP },{ KEY_RIGHT },{ KEY_DOWN },{ KEY_LEFT },{ KEY_LEFTCTRL,KEY_RIGHTCTRL } },
    { { KEY_KP8 },{ KEY_KP6 },{ KEY_KP2,KEY_KP5 },{ KEY_KP4 },{ KEY_KP0 } }
};
static const char ways[WAYS+1] = "URDLF";

typedef struct { int stick,row;uint8_t bits;int from,to; } HOLD;                    // stick is -1 for a key. Milliseconds

static HOLD holds[MOST_HOLDS];
static int holdCount = 0;
static uint8_t stick[STICKS],heldStick[STICKS],gamepad[PLAYERS];
static uint8_t keys[KEY_ROWS],heldKeys[KEY_ROWS];
static bool isOne[PLAYERS];                                                         // A gamepad presses the 1 key
static int first = FIRST_BOTH;

uint8_t KEEPINRAM(CONStick)(int n) { return stick[n]; }
uint8_t KEEPINRAM(CONKeys)(int row) { return keys[row]; }
void CONHoldStick(int n,uint8_t bits) { heldStick[n] = bits; }
void CONHoldKeys(int row,uint8_t bits) { heldKeys[row] = bits; }
void CONSetGamepad(int n,uint8_t bits,bool one) { gamepad[n] = bits;isOne[n] = one; }
void CONSetFirst(int which) { first = which; }
int CONGetFirst(void) { return first; }

bool CONAddHold(const char *spec) {
    char side,which;
    unsigned from,to;
    if (holdCount == MOST_HOLDS || sscanf(spec,"%c%c@%u-%u",&side,&which,&from,&to) != 4 || to <= from) return false;
    HOLD *h = &holds[holdCount];
    *h = (HOLD){ -1,-1,0,from,to };
    if (side == '1' || side == '2') {
        const char *w = strchr(ways,which & ~0x20);
        if (w == NULL) return false;
        h->stick = side - '1';h->bits = 1 << (w - ways);
    } else if (side == 'K' || side == 'k') {
        for (int row = 0;row < KEY_ROWS;row++) {
            const char *w = strchr(names[row],which);
            if (w != NULL) { h->row = row;h->bits = 1 << (w - names[row]); }
        }
        if (h->row < 0) return false;
    } else return false;
    holdCount++;
    return true;
}

static uint8_t _Player(int n) {
    uint8_t bits = gamepad[n];
    for (int i = 0;i < WAYS;i++) for (int j = 0;j < 2;j++) if (stickCodes[n][i][j] != 0 && KBDIsUSBKeyDown(stickCodes[n][i][j])) bits |= 1 << i;
    return bits;
}

/**
 * @brief      The keyboard. Shift makes two keys into others.
 */
static void _Keyboard(void) {
    const bool isShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    for (int row = 0;row < KEY_ROWS;row++) {
        keys[row] = heldKeys[row];
        for (int i = 0;i < ROW_KEYS;i++) if (keyCodes[row][i] != 0 && KBDIsUSBKeyDown(keyCodes[row][i])) keys[row] |= 1 << i;
    }
    if (isShift && (keys[5] & 0x08)) { keys[5] &= ~0x08;keys[2] |= 0x01; }
    if (isShift && (keys[1] & 0x01)) { keys[1] &= ~0x01;keys[5] |= 0x02; }
    if (KBDIsUSBKeyDown(KEY_KPMINUS)) keys[5] |= 0x01;
    if (KBDIsUSBKeyDown(KEY_KPENTER)) keys[5] |= 0x80;
    if (isOne[0] || isOne[1]) keys[NUMBER_ROW] |= ONE_KEY;
}

void CONUpdate(void) {
    const int now = (int)(MCHClock() * 1000 / MCHThis()->clock);
    const uint8_t one = _Player(0),two = _Player(1);
    stick[0] = (first == FIRST_STICK_2) ? two : (first == FIRST_BOTH) ? one | two : one;
    stick[1] = (first == FIRST_STICK_1) ? two : one;
    for (int i = 0;i < STICKS;i++) stick[i] |= heldStick[i];
    _Keyboard();
    for (const HOLD *h = holds;h < holds + holdCount;h++) {
        if (now < h->from || now >= h->to) continue;
        if (h->stick >= 0) stick[h->stick] |= h->bits; else keys[h->row] |= h->bits;
    }
}
