# What was tried

1st January 2027, on the PC unless it says otherwise. No real one was there to compare it with.

## The tests

The 8048's own (`make -C source/components/cpu8048/test`) : 286,187 checks, none wrong. The console's (`python3 source/tests/odyssey2/run.py`) : 194, none wrong. `development/tests.md` says what they are.

## Against MAME

133 cartridges were run in both, with the same characters, and the pictures compared. It was as an Odyssey 2.

| | The same, pixel for pixel | |
| --- | --- | --- |
| After 360 fields, before any key | 131 of 133 | The other two, Killer Bees and Tutankham, were 99.99% |
| After 700, with 1 pressed, and a joystick moved | 77 of 133 | In the others what is moving, or chosen by chance, wasn't the same |

@@PAL@@

## Programs

All 133 started, on the Odyssey 2 and the G7000, and nearly all were in play after 1 was pressed. Among them were Atlantis, Demon Attack, Frogger, K.C. Munchkin, K.C.'s Krazy Chase, Killer Bees, Pick Axe Pete, Popeye, Q*bert, Quest for the Rings, Spider-Man, Super Cobra and UFO.

On the Odyssey 2, the European versions of Frogger, Red Baron and Tutankham have some of the picture missing or wrong, as in MAME. On the G7000 they are right.

## On Windows

@@WINE@@

## On the board

@@BOARD@@
