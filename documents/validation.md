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

As a G7000, after 360 fields, 132 of 133 were the same. Tutankham was 99.99%.

## Programs

All 133 started, on the Odyssey 2 and the G7000, and nearly all were in play after 1 was pressed. Among them were Atlantis, Demon Attack, Frogger, K.C. Munchkin, K.C.'s Krazy Chase, Killer Bees, Pick Axe Pete, Popeye, Q*bert, Quest for the Rings, Spider-Man, Super Cobra and UFO.

On the Odyssey 2, the European versions of Frogger, Red Baron and Tutankham have some of the picture missing or wrong, as in MAME. On the G7000 they are right.

## On Windows

It was run with Wine. Atlantis, K.C. Munchkin, Popeye and UFO, with keys pressed and a joystick moved, had the same picture as on Linux, dot for dot.

## On the board

Full speed : 59.8 fields a second as an Odyssey 2, and 49.7 as a G7000. Flat out, with K.C. Munchkin in, it did 162 fields a second, 2.7 times real speed, and as a G7000 323. K.C. Munchkin and the European Frogger were started there.
