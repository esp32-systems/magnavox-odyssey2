# The hardware

| | Odyssey 2 | Videopac G7000 |
| --- | --- | --- |
| The 8048's crystal | 5.369MHz | 5.911MHz |
| Its machine cycles | 357,955 a second | 394,099 |
| The video chip | 8244 | 8245 |
| A line, half pixels | 455, 22.75 cycles | 456, 25.3 |
| A field | 263 lines, 59.8 a second | 313, 49.7 |

The C52 is the G7000 with a crystal a little faster, and another ROM.

## The program

4K. $000-$3FF is in the 8048, and $400 up is the cartridge (`../cartridges.md`).

## Port 1

| Bit | |
| --- | --- |
| 0, 1 | The cartridge's bank |
| 2 | 0 : the keyboard and joysticks can be read |
| 3 | 0 : MOVX gets at the video chip |
| 4 | 0 : MOVX gets at the 128 bytes of memory, at $00-$7F |
| 6 | 1 : reads are only from that memory, and writes only to the video chip |
| 7 | 0 : the background and grid are bright |

## Port 2, and the bus

Bits 0-2, out, are a row of the keyboard. Then bit 4 is 0 if a key in it is down, and 5-7 are which, the other way up.

| Row | Bits 0-7 |
| --- | --- |
| 0 | 0 1 2 3 4 5 6 7 |
| 1 | 8 9, two that aren't there, space ? L P |
| 2 | + W E R T U I O |
| 3 | Q S D F G H J K |
| 4 | A Z X C V B M . |
| 5 | - times divide = Y N CLEAR ENTER |

With row 0 or 1 chosen, INS A,BUS reads a joystick : up, right, down, left and the button, from bit 0. 0 is pushed.

T1 is 1 in the blank at the end of each line, and at the bottom. T0 is the Voice's.

## The video chip

| | |
| --- | --- |
| $00-$0F | 4 sprites : Y, X, how. Bits 3-5 of how are its colour, 2 makes it twice the size, 1 moves every other row by half a pixel, and 0 all of it |
| $10-$3F | 12 characters : Y, X, where its shape is (8 bits), then the ninth, and the colour in 1-3 |
| $40-$7F | 4 groups of 4 characters, 16 pixels apart. Each group has one X and Y |
| $80-$9F | The sprites' shapes, 8 bytes each. Bit 0 is on the left |
| $A0 | Control : 1 the beam's place is followed, 2 interrupt for the sound, 3 grid, 5 sprites and characters, 6 dots, 7 the grid's upright lines fill their squares |
| $A1 | Status : 0 in the picture, 1 as in $A0, 2 the sound has all gone, 3 the picture has ended, 7 characters have overlapped. Reading it ends the interrupt |
| $A2 | Collisions : write what to look for, and read what has touched it. 0-3 the sprites, 4 the grid's upright lines, 5 the others, 7 characters |
| $A3 | 0-2 the grid's colour, 3-5 the background's, 6 a bright grid |
| $A4, $A5 | The beam's Y and X |
| $A7-$A9 | 24 bits of sound. The lowest of $A9 is the first out |
| $AA | 0-3 how loud, 4 noise, 5 fast (a bit every 4 lines, not 16), 7 on |
| $C0-$C8, $D0-$D8 | The grid's level lines : a byte for each column, and the ninth row in $D0 |
| $E0-$E9 | The upright ones |

$00-$7F can't be reached while the sprites and characters are on, nor $C0 up while the grid is.

A line of a picture is drawn from the left. The background is first, then the grid, characters, and sprites, of which 0 is on top. A character starts at 64 of 8 rows, at its number and half its Y added together, and stops at the next whole 8. So most show 7 rows, each two lines high.

An interrupt comes at the end of the picture, line 242, and when 24 bits of sound have gone if that is on.
