# Sources

| Source | |
| --- | --- |
| "Odyssey 2 Technical Specs", version 1.1, by Daniel Boris | The ports, the video chip's registers, the keyboard, and what each character is |
| MAME : `odyssey2.cpp`, `i8244.cpp`, `bus/odyssey2` | The clocks, the lines and blanks, how characters are cut short, the order that things are drawn in, collisions, the sound's shifting, the colours, and 16K cartridges. Facts only : none of its code is used |

`hardware.md` has what they said.

## Code from the owner's other projects

| | |
| --- | --- |
| `cpu8048` | From `mindset`'s `mcs48`, which was written from Intel's manuals |
| `odyssey2` | The shape is `fairchild-channel-f`'s `channelf`. The machine and the video chip are new, and the characters were drawn for this |
| The others | From `fairchild-channel-f` |

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
