// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, gamepads, and starting a cartridge
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Esc                Turn it off and on
//      Ctrl-F12                Turbo, on or off
//      Delete                  The console's RESET button
//
//      A gamepad is a joystick : the stick or the pad is its eight ways, and the bottom button or the shoulders its button. Start presses the 1 key,
//      which starts most games, and Select is the RESET button.
//

#include "odyssey2.h"
#include "o2_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define GAMEPADS        (2)
#define DEAD            (64)                                                        // A stick this near its middle is there

static volatile bool turboWanted = false,resetWanted = false,clearWanted = false;
static const char *problem = "";

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    const bool isDebuggers = DBGIsStopped();
    DBGKeyPressed(code);
    if (isDebuggers) return;
    #endif
    if (code == KEY_DELETE) clearWanted = true;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }
void INPRestart(void) { MCHReset(); }
const char *INPProblem(void) { return problem; }

bool INPStartFile(const char *name) {
    const char *p = CARInsert(name);
    problem = (p == NULL) ? "" : p;
    if (p != NULL) { LOG("%s : %s",name,p);return false; }
    if (name[0] != '\0') LOG("Cartridge : %s",CARTitle());
    INPRestart();
    return true;
}

static uint8_t _Gamepad(const HIDGAMEPAD *p) {
    const int x = (p->dx != 0) ? p->dx * 128 : p->lx,y = (p->dy != 0) ? p->dy * 128 : p->ly;
    return ((x > DEAD) ? STICK_RIGHT : (x < -DEAD) ? STICK_LEFT : 0) | ((y > DEAD) ? STICK_DOWN : (y < -DEAD) ? STICK_UP : 0) |
           ((p->buttons & (HIDPAD_A | HIDPAD_LB | HIDPAD_RB)) ? STICK_FIRE : 0);
}

void INPUpdate(void) {
    static bool wasSelect[GAMEPADS];
    for (int i = 0;i < GAMEPADS;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        const bool isThere = p != NULL && p->connected,isSelect = isThere && (p->buttons & HIDPAD_VIEW);
        CONSetGamepad(i,isThere ? _Gamepad(p) : 0,isThere && (p->buttons & HIDPAD_MENU));
        if (isSelect && !wasSelect[i]) clearWanted = true;
        wasSelect[i] = isSelect;
    }
    if (clearWanted) { clearWanted = false;MCHPressReset(); }
    if (turboWanted) { turboWanted = false;MCHSetSpeed(MCHGetSpeed() == 0 ? MCH_NORMAL : 0); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
