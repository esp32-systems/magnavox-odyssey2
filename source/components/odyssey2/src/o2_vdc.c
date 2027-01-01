// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      o2_vdc.c
//      Purpose :   The video chip, an Intel 8244 or 8245 : its picture, collisions and sound.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      00-0F   4 sprites : Y, X, colour. 8 x 8, of the shapes at 80-9F, one colour, and twice the size if bit 2 is on
//      10-3F   12 characters : Y, X, where its shape is, colour (1-3) and the top bit of where
//      40-7F   4 groups of 4 characters, which are 16 apart
//      80-9F   The sprites' shapes. Bit 0 is on the left
//      A0      Control : 0 interrupt each line, 1 X and Y follow the beam, 2 interrupt when the sound has all gone, 3 grid, 4 interrupt by
//      another chip,
//              5 sprites and characters, 6 dots where the grid's lines cross, 7 wide grid
//      A1      Status : 0 in the picture, 1 X and Y follow, 2 the sound has gone, 3 the picture has ended, 6 another chip, 7 characters on each
//      other.
//              Reading it clears them, and the interrupt
//      A2      Collisions. What is written says which things to look for, and what is read which those have touched
//      A3      Colours : 0-2 the grid's, 6 and it is bright, 3-5 the background's
//      A4, A5  Where the beam is, or was when bit 1 of A0 went off
//      A7-A9   24 bits of sound
//      AA      0-3 how loud, 4 noise, 5 fast, 7 on
//      C0-C8   The grid's horizontal lines, 9 in each of 8 rows, and D0-D8 the ninth row's
//      E0-E9   Its vertical ones
//
//      While the sprites and characters are on, 00-7F can't be read or written, and the grid's can't while it is.
//
//      Everything is drawn a line at a time, as it is when the beam gets there. If something changes the line is drawn that far first. What is in
//      each place is kept, so that collisions are found as it is done.
//
//      A character's shape starts where its pointer and Y say together, and it ends at the next multiple of 8. So they show a part if the
//      two don't match.
//

#include <string.h>
#include "common_module.h"
#include "o2_module.h"

#define GRID_X          (26)                                                        // Half pixels
#define GRID_Y          (24)
#define CELL_X          (32)                                                        // The grid's squares
#define CELL_Y          (24)
#define GRID_ROWS       (9)
#define THICK_X         (4)                                                         // and its lines
#define THICK_Y         (3)
#define GRID_BOTTOM     (GRID_Y + CELL_Y * 8 + THICK_Y)
#define OBJECT_X        (5)                                                         // Pixels, from the left to an X of 0
#define AMERICAN_TOP    (0x0E)                                                      // No character with a Y above this is seen
#define SPRITES         (4)
#define SINGLES         (12)
#define GROUPS          (4)

enum { CONTROL = 0xA0,STATUS,COLLISION,COLOUR,BEAM_Y,BEAM_X,SHIFT = 0xA7,SOUND = 0xAA };
enum { CTL_FOLLOW = 0x02,CTL_SOUND = 0x04,CTL_GRID = 0x08,CTL_OBJECTS = 0x20,CTL_DOTS = 0x40,CTL_FILL = 0x80 };
enum { STS_SOUND = 0x04,STS_ENDED = 0x08,STS_OVERLAP = 0x80 };
enum { HIT_VERTICAL = 0x10,HIT_HORIZONTAL = 0x20,HIT_CHARACTER = 0x80 };            // and bits 0-3 are sprites. 8-11 say that they are big

uint8_t vdcCharacters[CHARACTERS_SIZE];
static uint8_t reg[VDC_SIZE];
static uint8_t status,hits;                                                         // A1 and A2, as they are read
static uint8_t latchedX,latchedY;
static uint8_t bright;                                                              // 8, or 0
static int drawnLine,drawnX;                                                        // How far it has got
static MCHLINE job;                                                                 // The line that it is on,
static uint16_t what[SEEN_WIDTH];                                                   // what is in it,
static uint8_t whose[SEEN_WIDTH];                                                   // and which character was last there
static bool isSeen,isAll;
static uint8_t prescale,shifted,output;                                             // The sound : lines, bits gone since it was written, and the bit that is out
static bool isShiftDue,isWritten;

// *******************************************************************************************
//
//                                     Where the beam is
//
// *******************************************************************************************

/**
 * @brief      Is the beam going back, along or up ?
 */
bool KEEPINRAM(VDCIsBlank)(int time) {
    const MCHMODEL *m = MCHThis();
    const int line = time / m->line,x = time - line * m->line;
    if (line == VDC_LAST_LINE) return x >= VDC_BLANK - 1;
    if (line > VDC_LAST_LINE && line < m->lastBlank) return true;
    if (x >= VDC_BLANK) return x < m->line - 2;
    return line % m->lines == m->lastBlank % m->lines;                              // (In America it ends in the first line.)
}

static uint8_t _BeamY(int time) {
    const MCHMODEL *m = MCHThis();
    int line = time / m->line;
    const int x = time - line * m->line;
    if (line == 0 && x < VDC_BLANK) line = m->lines;
    if (x >= m->line - 42) line++;
    return (line > 263) ? 263 & 0xFF : line;
}

static uint8_t _BeamX(int time) { return (time % MCHThis()->line) / 2; }

// *******************************************************************************************
//
//                                          Drawing
//
// *******************************************************************************************

/**
 * @brief      Some of the line is the grid. It is the first thing drawn, so it can't hit anything yet.
 */
static inline void _Grid(int x,int width,int from,int to,uint8_t bit,uint8_t colour) {
    if (x < from) { width -= from - x;x = from; }
    if (x + width > to) width = to - x;
    for (;width > 0;width--,x++) { what[x] |= bit;job.pixels[x] = colour; }
}

static void KEEPINRAM(_DrawGrid)(int line,int from,int to) {
    const uint8_t c = reg[COLOUR],control = reg[CONTROL];
    const uint8_t colour = ((c & 1) << 2) | (c & 2) | ((c >> 2) & 1) | ((c >> 3) & 8) | bright;
    const int row = (line - GRID_Y) / CELL_Y,bit = 1 << row;
    if ((line - GRID_Y) % CELL_Y < THICK_Y) {
        for (int i = 0;i < 9;i++)
            if ((row < 8) ? reg[0xC0 + i] & bit : reg[0xD0 + i] & 1) _Grid(GRID_X + i * CELL_X,CELL_X + THICK_X,from,to,HIT_HORIZONTAL,colour);
        if (control & CTL_DOTS) for (int i = 0;i < 10;i++) _Grid(GRID_X + i * CELL_X,THICK_X,from,to,HIT_HORIZONTAL,colour);
    }
    for (int i = 0;i < 10 && row < 8;i++)
        if (reg[0xE0 + i] & bit) _Grid(GRID_X + i * CELL_X,(control & CTL_FILL) ? CELL_X : THICK_X,from,to,HIT_VERTICAL,colour);
}

/**
 * @brief      Two things touch in a place : say so, if one of them is being looked for.
 */
static inline void _Hit(uint16_t one,uint16_t other) {
    if (reg[COLLISION] & one) hits |= other;
    if (reg[COLLISION] & other) hits |= one;
}

/**
 * @brief      A line of a character.
 *
 * @param[in]  r       Its registers
 * @param[in]  y       Its group's, or its own
 * @param[in]  x       Half pixels
 * @param[in]  number  Its first register's address : the chip draws the one with the highest on top
 */
static void KEEPINRAM(_DrawCharacter)(const uint8_t *r,int y,int x,int number,int line,int from,int to) {
    if (x >= to || x + 16 <= from) return;
    const uint8_t shape = vdcCharacters[(r[2] + ((r[3] & 1) << 8) + (y >> 1) + ((line - y) >> 1)) % CHARACTERS_SIZE];
    const uint8_t colour = 8 | ((r[3] >> 1) & 7);
    for (int i = 0;i < 16;i++,x++) {
        if (x < from || x >= to) continue;
        if (number < whose[x]) {                                                    // There is one here already.
            status |= STS_OVERLAP;
            if (what[x] & HIT_CHARACTER) continue;
        } else whose[x] = number;
        if (!(shape & (0x80 >> (i >> 1)))) continue;
        _Hit(HIT_CHARACTER,what[x]);
        what[x] |= HIT_CHARACTER;job.pixels[x] = colour;
    }
}

/**
 * @brief      Is any of a character on this line ? Its height is from its pointer and Y : for a group, the last one's pointer.
 */
static inline bool _IsOn(int y,uint8_t pointer,int line) {
    if (line < y || (MCHThis()->isAmerican && y < AMERICAN_TOP)) return false;
    const int left = 7 - (((y >> 1) + pointer) & 7);
    return line < y + ((left == 0) ? 8 : left) * 2;
}

static void KEEPINRAM(_DrawCharacters)(int line,int from,int to) {
    for (int i = GROUPS - 1;i >= 0;i--) {
        const uint8_t *r = reg + 0x40 + i * 16;
        if (!_IsOn(r[0],r[14],line)) continue;
        for (int j = 0;j < 4;j++) _DrawCharacter(r + j * 4,r[0],(r[1] + OBJECT_X + j * 16) * 2,0x40 + i * 16 + j * 4,line,from,to);
    }
    for (int i = SINGLES - 1;i >= 0;i--) {
        const uint8_t *r = reg + 0x10 + i * 4;
        if (_IsOn(r[0],r[2],line)) _DrawCharacter(r,r[0],(r[1] + OBJECT_X) * 2,0x10 + i * 4,line,from,to);
    }
}

static void KEEPINRAM(_DrawSprites)(int line,int from,int to) {
    for (int i = SPRITES - 1;i >= 0;i--) {
        const uint8_t *r = reg + i * 4;
        const bool isBig = (r[2] & 4) != 0;
        const int size = isBig ? 4 : 2,row = (line - r[0]) / size;                  // Half pixels across, and lines
        if (line < r[0] || row >= 8) continue;
        const uint8_t shape = reg[0x80 + i * 8 + row],colour = 8 | ((r[2] >> 3) & 7);
        const uint16_t bit = (isBig ? 0x101 : 1) << i;
        int x = (r[1] + OBJECT_X) * 2;
        const bool isMoved = (r[2] & 2) ? ((row ^ r[2]) & 1) == 0 : (r[2] & 1);     // Bit 1 moves every other row half a pixel, and bit 0 all
        if (isMoved) x += size / 2;
        for (int n = 0;n < 8 * size;n++,x++) {
            if (x < from || x >= to || !(shape & (1 << (n / size)))) continue;
            _Hit(bit & 0xFF,what[x] & 0xFF);
            what[x] |= bit;job.pixels[x] = colour;
        }
    }
}

/**
 * @brief      Things also touch when one is just to the left of another, for some of them.
 */
static void KEEPINRAM(_Edges)(int from,int to) {
    if (reg[COLLISION] == 0) return;
    for (int x = (from == 0) ? 1 : from;x < to;x++) {
        const uint16_t left = what[x - 1],here = what[x];
        if (left == 0 || here == 0) continue;
        if (here & HIT_CHARACTER) _Hit(HIT_CHARACTER,left & 0x3F);
        const uint8_t small = (here & 0x0F) & ~(here >> 8);
        if (small != 0) _Hit(small,left & (HIT_VERTICAL | HIT_HORIZONTAL));
    }
}

/**
 * @brief      Draw part of the line.
 */
static void KEEPINRAM(_Draw)(int to) {
    const int from = drawnX,line = drawnLine;
    if (to <= from) return;
    const uint8_t c = reg[COLOUR];
    memset(job.pixels + from,((c >> 1) & 4) | ((c >> 3) & 2) | ((c >> 5) & 1) | bright,to - from);
    if (from == 0) { memset(what,0,sizeof(what));memset(whose,0,sizeof(whose)); }
    if ((reg[CONTROL] & CTL_GRID) && line >= GRID_Y && line < GRID_BOTTOM) _DrawGrid(line,from,to);
    if (reg[CONTROL] & CTL_OBJECTS) { _DrawCharacters(line,from,to);_DrawSprites(line,from,to); }
    _Edges(from,to);
    drawnX = to;
}

static void KEEPINRAM(_EndLine)(void) {
    _Draw(SEEN_WIDTH);
    if (isSeen && drawnLine >= SEEN_TOP && drawnLine < SEEN_TOP + SEEN_HEIGHT) { job.row = drawnLine - SEEN_TOP;job.all = isAll;VIDLine(&job); }
    drawnLine++;drawnX = 0;
}

/**
 * @brief      Draw as far as the beam has got.
 */
static void KEEPINRAM(_CatchUp)(int time) {
    const int perLine = MCHThis()->line,line = time / perLine,x = time - line * perLine;
    while (drawnLine <= VDC_LAST_LINE && drawnLine < line) _EndLine();
    if (drawnLine <= VDC_LAST_LINE && drawnLine == line) _Draw((x < SEEN_WIDTH) ? x : SEEN_WIDTH);
}

void VDCStartFrame(bool draw,bool all) { drawnLine = drawnX = 0;isSeen = draw;isAll = all; }

void VDCSetBright(bool on,int time) { _CatchUp(time);bright = on ? 8 : 0; }

// *******************************************************************************************
//
//                                        Its registers
//
// *******************************************************************************************

/**
 * @brief      Some of them are in several places.
 */
static inline uint8_t _Address(uint8_t a) {
    if ((a & 0xC2) == 0x40) return a & ~0x0C;                                       // A group has one X and Y
    return ((a & 0xE0) == 0xA0) ? a & ~0x10 : a;
}

static inline bool _IsLocked(uint8_t a) {
    return (a < 0x80 && (reg[CONTROL] & CTL_OBJECTS)) || (a >= 0xC0 && (reg[CONTROL] & CTL_GRID));
}

uint8_t KEEPINRAM(VDCRead)(uint8_t a,int time) {
    const bool follows = (reg[CONTROL] & CTL_FOLLOW) != 0;
    uint8_t data;
    a = _Address(a);
    switch (a) {
        case STATUS: {
            const MCHMODEL *m = MCHThis();
            const int x = time % m->line;
            _CatchUp(time);
            data = status | (reg[CONTROL] & CTL_FOLLOW) | ((x >= 225 && x < m->line - 42 && time / m->line <= VDC_LAST_LINE) ? 1 : 0);
            status = 0;CPUSetINT(false);
            return data;
        }
        case COLLISION: _CatchUp(time);data = hits;hits = 0;return data;
        case BEAM_Y: return follows ? _BeamY(time) : latchedY;
        case BEAM_X: return follows ? _BeamX(time) : latchedX;
        case 0x02: case 0x06: case 0x0A: case 0x0E: case COLOUR: case SHIFT: case SHIFT + 1: case SHIFT + 2: return 0;
    }
    return _IsLocked(a) ? 0 : reg[a];
}

static void _SetLevel(int64_t now) {                                                // What the loudspeaker has
    static uint8_t was = 0;
    const uint8_t level = ((reg[SOUND] & 0x80) && output) ? reg[SOUND] & 15 : 0;
    if (level != was) { was = level;AUDWrite(level,now); }
}

void KEEPINRAM(VDCWrite)(uint8_t a,uint8_t data,int time) {
    a = _Address(a);
    if (_IsLocked(a) || a >= 0xF0) return;
    if (a < 0xA0 && (a & 0x83) == 0x03) { if (a < 0x10) return;data &= 0x0F; }
    if (a >= 0x10 && a < 0x80 && (a & 3) == 0) data &= 0xFE;                        // A character's Y is even
    if ((a & 0xF0) == 0xD0) data &= 1;
    if ((a <= CONTROL || a == COLLISION || a == COLOUR) && data != reg[a]) _CatchUp(time);
    switch (a) {
        case CONTROL:
            if ((reg[CONTROL] & CTL_FOLLOW) && !(data & CTL_FOLLOW)) { latchedX = _BeamX(time);latchedY = _BeamY(time); }
            break;
        case SHIFT: case SHIFT + 1: case SHIFT + 2: isWritten = true;break;
        case SOUND: reg[SOUND] = data;_SetLevel(MCHNow());return;
        case STATUS: case BEAM_Y: case BEAM_X: return;
    }
    reg[a] = data;
}

uint8_t VDCPeek(uint8_t a) {
    a = _Address(a);
    return (a == STATUS) ? status : (a == COLLISION) ? hits : reg[a];
}

void VDCPoke(uint8_t a,uint8_t data) { reg[_Address(a)] = data; }

// *******************************************************************************************
//
//                                     The end of a line
//
// *******************************************************************************************

/**
 * @brief      The sound goes on, by a bit every 4 lines or every 16. What comes out goes back in at the other end.
 */
static void KEEPINRAM(_Shift)(int64_t now) {
    const uint8_t control = reg[SOUND];
    if ((++prescale & ((control & 0x20) ? 3 : 15)) == 0) isShiftDue = true;
    if (isWritten) { isWritten = false;shifted = 0;return; }                        // (It waits a line.)
    if (!isShiftDue) return;
    isShiftDue = false;
    uint32_t bits = reg[SHIFT + 2] | (reg[SHIFT + 1] << 8) | (reg[SHIFT] << 16);
    uint32_t back = output = bits & 1;
    if (control & 0x10) {                                                           // Noise : the last 16 go round by themselves too
        back ^= (bits >> 5) & 1;
        bits = (bits & ~0x10000) | (back << 16);
    }
    bits = (bits >> 1) | (back << 23);
    reg[SHIFT + 2] = bits;reg[SHIFT + 1] = bits >> 8;reg[SHIFT] = bits >> 16;
    if (++shifted == 24) {
        shifted = 0;
        if (reg[CONTROL] & CTL_SOUND) { status |= STS_SOUND;CPUSetINT(true); }
    }
    _SetLevel(now);
}

/**
 * @brief      The blank at the end of a line has begun.
 */
void KEEPINRAM(VDCLineBlank)(int line,int time) {
    _CatchUp(time);
    _Shift(MCHClock() + time);
    if (line == VDC_LAST_LINE) { status |= STS_ENDED;CPUSetINT(true); }
}

void VDCReset(void) {
    memset(reg,0,sizeof(reg));
    status = hits = latchedX = latchedY = bright = prescale = shifted = output = 0;
    isShiftDue = isWritten = false;
    _SetLevel(MCHNow());
}
