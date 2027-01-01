# Cartridges

A file is a copy of the cartridge's ROM, with nothing added : 2K, 4K, 8K or 16K.

The 8048's program is 4K, of which the first 1K is the console's. A cartridge has 2K at $400-$BFF, and $C00 is the same as $800. A bigger one has banks of 2K, which the 8048's port 1 chooses :

| | |
| --- | --- |
| 4K | Two banks, by bit 0 |
| 8K | Four, by bits 0 and 1 |
| 16K | Eight, by what was last written to $80-$FF outside, with bit 4 of port 1 at 0. If bit 0 is 1 it is the last |

It starts with the last bank. 16K was tried only with files made for the tests, as none was at hand.

3K and 6K ones aren't taken, nor those with a chip of their own, such as the chess module.

## Writing one

`development/hardware.md` has the memory and the ports. The console jumps to $400 when it starts, $402 for an interrupt and $404 for the timer's. Most have a jump to the console's own routine there, at $2C3 for SELECT GAME.
