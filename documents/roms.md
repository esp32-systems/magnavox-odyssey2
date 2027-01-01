# The ROMs

It is the console's own program, which cartridges use to draw, and to read the keyboard. It isn't in the repository, or built in.

## Where they go

**In `/systems/roms/magnavox-odyssey2` on the SD card.** Make the two directories, and put them there, with these names. **Only the first is needed.**

- If it is missing, or is the wrong size, the display says so. It starts by itself when it is there.
- Or send them from the PC to a board that is running, even one that is waiting : put them in `build/roms/magnavox-odyssey2`, then `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory, or the one that you are in, so it is `systems/roms/magnavox-odyssey2/` in that. If they aren't there, `roms/magnavox-odyssey2/` beside the program is looked in.

## What is needed

| File | Bytes | | SHA-256 |
| --- | --- | --- | --- |
| `o2bios.rom` | 1024 | The Odyssey 2's and the G7000's, from inside the 8048 | `cb0c5d9ed64f7c1d8870333451832638885b9aa3d7013f0c05fd2a20a5e5bfef` |
| `c52.rom` | 1024 | The C52's | `2ab1b2c7f4b28a74d0ecf3e073088fac19ce40866404420c70576e1862bb5502` |
| `charset_i8244.bin` | 512 | The characters, from inside the video chip | It wasn't here to look at. Its CRC is `b46a3f31` |

They have the same names in MAME. In the TOSEC collection the first is `Magnavox Odyssey2 BIOS (1978)(Philips)(EU-US).bin`, and the second `Philips C52 BIOS (19xx)(Philips)(FR).bin`.

**Without the third, the letters and figures are some that were drawn for this.** They are the same things, and the same size, so that games work, but they don't look quite the same.

## May they be published ?

Nothing was found that says so. They are Philips's and Intel's, so they aren't here.
