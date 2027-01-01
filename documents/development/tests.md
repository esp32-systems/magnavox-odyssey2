# The tests

`make -C source/components/cpu8048/test` is the 8048's : `../components/cpu8048.md`.

`python3 source/tests/odyssey2/run.py` needs `build/odyssey2`, and nothing else. It takes about 7 seconds, and GitHub runs it too.

**It makes ROMs, cartridges and characters of its own**, which are small 8048 programs, and has nothing of Philips's. It draws what each picture should be another way, all at once and not by lines, and compares every half pixel. With them :

- The background, the grid in each of its forms, and the brightness.
- Characters and groups at places chosen by chance, where they are cut short, and the top in America.
- Sprites of each kind.
- Collisions, for each thing that can be looked for.
- The memory outside, the video chip's, copying from one to the other, and what is locked.
- Each size of cartridge, and each bank.
- Every key, and both joysticks.
- For each console : the interrupt at the end of the picture, how fast it is, and T1. Also the timer, the beam's place, and colours changed part of the way down.
- The sound's pitch, how loud it is, its noise and its interrupt.
- Files that aren't cartridges.

`python3 source/tests/mame/compare.py <cartridge, directory or none>` compares the pictures with MAME's. It needs MAME, and the real ROM.
