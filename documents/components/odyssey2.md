# components/odyssey2 : the console

`o2_machine.c` has the program's memory, the 8048's ports and the frame. The 8048 is built in it.

**Time is in half pixels**, as a machine cycle is exactly 20 of them in America and 18 in Europe. A line is 455 or 456, so it isn't a whole number of cycles, and the CPU runs a little over and makes it up.

**The program's memory** is four pages of 1K. `_MakeMap()` sets them when port 1, or a cartridge's latch, changes.

**A frame** is run a line at a time, to where the blank at its end starts. Then the video chip finishes the line, and its sound goes on.

`o2_run.c` keeps it in time : a frame at a time, by the clock, at the speed that was chosen.

## The video chip : `o2_vdc.c`

It draws on core 0, as programs read what has touched what. **If something in it is changed, the line is drawn that far first** : `_CatchUp()`. So a program can change things part of the way along. `what[]` has the kinds of thing that are in each place, and `_Hit()` looks at that as each is drawn.

A finished line is queued for `o2_video.c`, on core 1, which makes the display's lines. One that hasn't changed isn't drawn.

`_Shift()` is the sound : 24 bits that go round, one every 4 or 16 lines.

`o2_characters.c` has the characters for when there isn't the chip's own ROM.

## The sound : `o2_sound.c`

The video chip's level goes in a queue to core 1, with its time, when it changes.

## The keyboard and joysticks : `o2_controls.c`

Keys go by where they are on the PC's keyboard. Gamepads, `control.py` and `-hold` press the same switches.

## Cartridges : `o2_cartridge.c`

The file is checked before the old one is taken out. `../cartridges.md` has what can be in one.
