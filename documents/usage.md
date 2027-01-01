# Using it

It is a Magnavox Odyssey 2, or a Philips Videopac : an 8048 that does 358,000 or 394,000 cycles a second, a picture of sprites, letters and a grid in 16 colours, one sound, a keyboard and two joysticks. It needs a ROM : `roms.md`.

## Playing

1. Put a cartridge in, with "Cartridge" in the menu (Ctrl-F11). **With none there is only a black picture**, as the console has nothing built in.
2. It says SELECT GAME. Press a number, usually **1**. Some have a letter, or ask something first.
3. To start again, press the console's RESET button, which is **Delete**.

European games may be wrong at the top of the picture, or stop part of the way, on the Odyssey 2. "Console" in the menu changes it to a Videopac.

## The joysticks

| | Player 1 | Player 2, on the numeric keypad |
| --- | --- | --- |
| Up, down, left, right | The arrow keys | 8, 2 or 5, 4, 6 |
| The button | Ctrl | 0 |

**Which joystick a game for one wants isn't the same in all of them.** So player 1 has both, to begin with. For two players, change "Player 1's joystick" in the menu to the first or the second, and player 2 has the other.

**Gamepads** are the joysticks too : the first is player 1, and the second player 2. The bottom button and the shoulders are the button. Start presses 1, and Select is RESET.

## The keyboard

It is as on the PC, but for these :

| | |
| --- | --- |
| Return | ENTER |
| Backspace | CLEAR |
| `/` | ? |
| `+` `-` `*` `/` on the numeric keypad | The keys for sums. Shift and `=` is + as well |

## On a PC

```
make -C source/odyssey2 emulator
build/odyssey2 -cart munchkin.bin
```

It needs a C compiler, CMake and SDL3. `build/odyssey2 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-console <name>` | `odyssey2`, `g7000` or `c52` |
| `-start <file>` | A cartridge on the storage |
| `-cart <file>` | The same, from anywhere on the PC. `-load` does it too |
| `-load <file>@<address>` | Any file, put in memory at that address, in hexadecimal |
| `-speed <n>` | Times real speed, 0.25 to 16. 0 is flat out |
| `-mute` | No sound |
| `-hold <switch>@<from>-<to>` | Hold a switch, from one time to another in milliseconds. `1U` is the first joystick up (`U R D L`, and `F` its button), and `K5` the 5 on the keyboard (`K_` is the space, `Kc` CLEAR and `Ke` ENTER) |
| `-debug` | Start in the debugger |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Cartridges

"Cartridge", in the menu, lists them. RETURN starts one. A letter goes to the next name that starts with it. ESC closes the list. They are plain copies of the ROM, `.bin` or `.rom`. A file in red isn't one, and it says why.

It looks in `/software/magnavox-odyssey2` first. The last one chosen here is in again the next time, until "Take it out".

## The emulator's own keys

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Delete | The console's RESET button |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Restart, as if it was turned off and on |

## The menu

Arrow keys move and change, and RETURN chooses. The console stops while it is open. What you choose is kept in `odyssey2.cfg`, which is in `/software/magnavox-odyssey2` on the board.

- **Console** : which it is. It turns off and on when this changes. The C52 is missed out if there is no ROM for it.
- **Speed** : of everything. It isn't kept.
- **Player 1's joystick** : both, the first or the second.

## The debugger

It shows the 8048's registers, its 64 bytes of memory, the program, and any memory. `LN` is the line of the picture that it is on, and `VC` the video chip's control register. Above the program's 4K, at 1000, are the 128 bytes outside it, at 1100 the video chip's registers, and at 1200 its own 64 (`development/hardware.md`).

| | |
| --- | --- |
| F1 | Restart |
| F2 | Go back to where it is |
| F5, Escape, Scroll Lock | Run |
| F7 | One instruction |
| F8 | The same, but all of a routine that it calls |
| F9 | A breakpoint, or none |
| 0-9, A-F | The program's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab | The picture, while it is held |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts cartridges, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
