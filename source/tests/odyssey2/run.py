#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Tests the console, with ROMs and cartridges of its own.
#       Date :      1st January 2027
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py
#
#       It needs none of Philips's code. It makes ROMs and cartridges that are 8048 programs, and characters, runs build/odyssey2 with each, and looks at
#       the memory, the picture and the sound that it leaves. The pictures are worked out here another way. Exits 1 if anything is wrong.
#
import os,random,struct,subprocess,sys,tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
PROGRAM = os.path.join(ROOT,"build/odyssey2")
COLOURS = [ "000000","790000","006D07","77670B","1A37BE","94309F","2AAABE","CECECE","676767","C75151","56C469","C6B86A","5C80F6","DC84E8","77E6EB","FFFFFF" ]
COLOURS = [ bytes.fromhex(c) for c in COLOURS ]
CONSOLES = { "odyssey2":(7159090,20,455,263),"g7000":(7093790,18,456,313),"c52":(7124800,18,456,313) }
RAM,VDC,CPU = 0x1000,0x1100,0x1200                                              # In the dump
WIDTH,TOP,HEIGHT = 360,2,240
SHAPES = bytes(random.Random(8244).randrange(256) for _ in range(512))          # The characters
wrong = checks = 0

def Check(what,ok,seen = ""):
    global wrong,checks
    checks += 1
    if not ok: wrong += 1;print("Wrong : {0} {1}".format(what,seen))

#
#       Pieces of 8048 program. P1 is B7 for the video chip, and AF for the RAM.
#
def OUTX(a,d):  return [ 0xB8,a,0x23,d,0x90 ]                                   # mov r0,# ; mov a,# ; movx @r0,a
def INX(a):     return [ 0xB8,a,0x80 ]                                          # mov r0,# ; movx a,@r0
def P1(d):      return [ 0x23,d,0x39 ]                                          # mov a,# ; outl p1,a
def KEEP(n):    return [ 0xAF,0x23,0xAF,0x39,0xB9,n,0xFF,0x91 ] + P1(0xB7)      # A to the RAM, through r7

def Program(code,start = 0x400):                                                # A jump to itself is on the end
    here = start + len(code)
    return code + [ (here >> 8 & 7) << 5 | 4,here & 255 ]

def ROM(code,outside = None,timer = None):                                      # The CPU's : a jump over the handlers, which are at 040 and 080
    rom = bytearray(0x400)
    rom[0:3] = [ 0x04,0x10,0 ];rom[3:5] = [ 0x04,0x40 ];rom[7:9] = [ 0x04,0x80 ]
    rom[0x10:0x12] = [ 0x84,0x00 ]                                              # jmp 400
    for where,handler in ((0x40,outside),(0x80,timer)):
        handler = handler or [ 0x93 ];rom[where:where + len(handler)] = bytes(handler)
    return bytes(rom)

class Result:
    @property
    def picture(self):                                                          # Rows of half pixels
        rows = [ self.data[(y * 3 + 1) * 3840:(y * 3 + 2) * 3840] for y in range(HEIGHT) ]
        return [ [ row[i:i + 3] for i in range(570,570 + WIDTH * 15 // 2,15) for i in (i,i + 6) ] for row in rows ]

def Run(code,frames = 20,*options,cartridge = None,rom = None,console = "odyssey2",shapes = SHAPES):
    with tempfile.TemporaryDirectory() as work:
        roms = os.path.join(work,"systems/roms/magnavox-odyssey2")
        os.makedirs(roms)
        rom = rom or ROM(None)
        open(os.path.join(roms,"o2bios.rom"),"wb").write(rom);open(os.path.join(roms,"c52.rom"),"wb").write(rom[:-1] + b"\x52")
        if shapes: open(os.path.join(roms,"charset_i8244.bin"),"wb").write(shapes)
        dump,shot,sound,cart = [ os.path.join(work,n) for n in ("dump","shot","sound","c.bin") ]
        if cartridge is None: cartridge = bytes(Program(code)).ljust(0x800,b"\0");assert len(code) < 0x3F0,len(code)
        open(cart,"wb").write(cartridge)
        p = subprocess.run([ PROGRAM,"-storage",work,"-headless","-console",console,"-speed","0","-frames",str(frames),"-dump",dump,"-screenshot",shot,
                             "-samples",sound,"-start","/c.bin",*options ],stdin = subprocess.DEVNULL,stdout = subprocess.PIPE,stderr = subprocess.STDOUT,
                           timeout = 60,env = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy"))
        r = Result()
        r.log,r.code = p.stdout.decode(),p.returncode
        if p.returncode != 0: return r
        data = open(shot,"rb").read();data = data[data.index(b"255\n") + 4:]
        r.data = data
        r.memory = open(dump,"rb").read()
        r.sound = struct.unpack("<{0}h".format(os.path.getsize(sound) // 2),open(sound,"rb").read())[::2]
    return r

# *******************************************************************************************

def Expect(reg,bright = False,american = True):                                 # The picture, all of it and not by lines. Also what touched what
    lum,c = 8 if bright else 0,reg.get(0xA3,0)
    swap = lambda n: (n & 1) << 2 | n & 2 | n >> 2 & 1
    p = [ [ swap(c >> 3 & 7) | lum ] * WIDTH for _ in range(243) ]
    layers = {}
    def Dot(x,y,colour,layer,wide = 1):
        for i in range(x,x + wide):
            if 0 <= i < WIDTH and y < 243: p[y][i] = colour;layers.setdefault(layer,set()).add((i,y))
    control = reg.get(0xA0,0)
    if control & 8:
        colour = swap(c & 7) | (c >> 3 & 8) | lum
        for row in range(9):
            for i in range(10):
                x,y = 26 + 32 * i,24 + 24 * row
                if i < 9 and (reg.get(0xC0 + i,0) >> row & 1 if row < 8 else reg.get(0xD0 + i,0) & 1):
                    for j in range(3): Dot(x,y + j,colour,"across",36)
                if control & 0x40:
                    for j in range(3): Dot(x,y + j,colour,"across",4)
                if row < 8 and reg.get(0xE0 + i,0) >> row & 1:
                    for j in range(24): Dot(x,y + j,colour,"down",32 if control & 0x80 else 4)
    if control & 0x20:
        things = [ (reg.get(a,0),reg.get(a + 1,0),a + 2,a + 2) for a in range(0x10,0x40,4) ]
        things += [ (reg.get(a,0),reg.get(a + 1,0) + 16 * n,a + 2 + 4 * n,a + 14) for a in range(0x40,0x80,16) for n in range(4) ]
        for y,x,mine,last in things:                                            # (Those with higher numbers are on top.)
            if american and y < 14: continue
            at = reg.get(mine,0) + ((reg.get(mine + 1,0) & 1) << 8) + y // 2
            end = (reg.get(last,0) + y // 2) % 8;tall = (7 - end) or 8
            for row in range(tall):
                for i in range(8):
                    if SHAPES[(at + row) % 512] >> (7 - i) & 1:
                        for j in (0,1): Dot((x + 5 + i) * 2,y + row * 2 + j,8 | reg.get(mine + 1,0) >> 1 & 7,"letter",2)
        for n in (3,2,1,0):
            y,x,how = [ reg.get(n * 4 + i,0) for i in range(3) ]
            size = 2 if how & 4 else 1
            for row in range(8):
                moved = (row % 2 == (how & 1)) if how & 2 else how & 1
                for i in range(8):
                    if reg.get(0x80 + n * 8 + row,0) >> i & 1:
                        for j in range(2 * size): Dot((x + 5 + i * size) * 2 + moved * size,y + row * 2 * size + j,8 | how >> 3 & 7,n,2 * size)
    return p[TOP:TOP + HEIGHT],layers

def Same(what,r,reg,**how):
    want,seen = [ [ COLOURS[c] for c in row ] for row in Expect(reg,**how)[0] ],r.picture
    bad = [ (x,y + TOP) for y in range(HEIGHT) if want[y] != seen[y] for x in range(WIDTH) if want[y][x] != seen[y][x] ]
    Check("the picture : " + what,bad == [],"{0} half pixels, the first at {1}".format(len(bad),bad[:1]))

def Set(reg):                                                                   # The registers, with control last
    return P1(0xB7) + OUTX(0xA0,0) + [ b for a,d in reg.items() if a != 0xA0 for b in OUTX(a,d) ] + OUTX(0xA0,reg.get(0xA0,0))

def Pictures():
    r = random.Random(1)
    for bright in (False,True):
        for colour in range(0,128,9):
            reg = { 0xA3:colour,0xA0:0x48 }
            Same("colours {0:02X}".format(colour),Run(Set(reg) + P1(0x37 if bright else 0xB7)),reg,bright = bright)
    for control in (0x08,0x48,0x88,0xC8):
        reg = { a:r.randrange(256) for a in [ *range(0xC0,0xC9),*range(0xE0,0xEA) ] };reg.update({ a:r.randrange(2) for a in range(0xD0,0xD9) })
        reg.update({ 0xA3:0x6A,0xA0:control });Same("the grid, {0:02X}".format(control),Run(Set(reg)),reg)
    for n in range(6):                                                          # Characters, apart
        reg = { 0xA0:0x20 }
        for i in range(12):
            a = 0x10 + i * 4;y = 20 + 2 * r.randrange(6) + (i // 4) * 30
            reg.update({ a:y,a + 1:10 + i % 4 * 35 + r.randrange(8),a + 2:r.randrange(256),a + 3:r.randrange(16) })
        for i in range(4):
            a = 0x40 + i * 16;reg.update({ a:120 + 24 * i,a + 1:8 + 30 * (i % 2) })
            for j in range(4): reg.update({ a + 2 + j * 4:r.randrange(256),a + 3 + j * 4:r.randrange(16) })
        Same("characters, {0}".format(n),Run(Set(reg)),reg)
    low = { 0x10:0x0C,0x11:20,0x12:0x10,0x13:2,0x14:0x0E,0x15:40,0x16:0x10,0x17:4,0xA0:0x20 }
    Same("the top, in America",Run(Set(low)),low);Same("the top, in Europe",Run(Set(low),console = "g7000"),low,american = False)
    for how in range(8):
        reg = { 0xA0:0x20 }
        for n in range(4): reg.update({ n * 4:30 + n * 50,n * 4 + 1:20 + n * 25,n * 4 + 2:how | (n + 1) << 3 })
        reg.update({ a:r.randrange(256) for a in range(0x80,0xA0) })
        Same("sprites, {0}".format(how),Run(Set(reg)),reg)

def Collisions():
    solid = { 0x80 + i:0xFF for i in range(32) }
    places = { "sprites":{ 0:100,1:60,2:8,4:104,5:60,6:16 },"a big sprite and the grid":{ 0:50,1:40,2:12,0xE1:0xFF,0xE2:0xFF },
               "a letter and a sprite":{ 0x10:80,0x11:90,0x12:0x40,0x13:2,8:84,9:92,10:24 },"all of them":{
                   0:72,1:45,2:12,4:80,5:50,6:20,0x10:80,0x11:52,0x12:0x31,0x13:2,0xC2:0xFF,0xE2:0xFF } }
    bits = { 0:1,1:2,2:4,3:8,"down":16,"across":32,"letter":128 }
    for name,reg in places.items():
        reg = { **solid,**reg,0xA0:0x28 };layers = Expect(reg)[1]
        for look in (1,2,4,16,32,128,0xBF):
            want,pairs = 0,[ (a,b) for a in layers for b in layers if a != b and { a,b } != { "down","across" } ] # (The grid doesn't hit itself.)
            for a,b in pairs:
                if bits[a] & look and layers[a] & layers[b]: want |= bits[b]
            body = Set({ **reg,0xA2:look }) + INX(0xA1)
            if len(body) % 256 > 230: body += [ 0 ] * (256 - len(body) % 256)   # (A jump stays in its page.)
            for _ in range(3): here = len(body);body += INX(0xA1) + [ 0x37,0x72,here & 255 ]
            got = Run(body + INX(0xA2) + KEEP(0)).memory[RAM]
            near = 0
            for a,b in pairs:                                                   # (Also if one is just to the left of another)
                if bits[a] & look and any((x + d,y) in layers[b] for x,y in layers[a] for d in (-1,1)): near |= bits[b]
            Check("collisions : {0}, looking for {1:02X}".format(name,look),got & ~near == 0 and want & ~got == 0,(hex(got),hex(want),hex(near)))

def Memory():
    code = [ b for a,d in ((0,0x11),(0x7F,0x22),(0x80,0x33)) for b in P1(0xAF) + OUTX(a,d) ] + INX(0x80) + KEEP(1) + P1(0xB7) + OUTX(0x85,0x5A)
    code += INX(0x85) + KEEP(2) + P1(0xA7) + OUTX(0,0x66) + INX(0x00) + KEEP(3) + P1(0xB7) + OUTX(0xA0,0x20) + OUTX(0x10,0x44) + INX(0x10) + KEEP(4)
    code += OUTX(0xA0,0) + INX(0x10) + KEEP(5) + OUTX(0x1C,0x45) + INX(0x1C) + KEEP(6) + OUTX(0x4C,0x50) + INX(0x40) + KEEP(7)
    code += OUTX(0xB3,0x7F) + P1(0xFF) + INX(5) + KEEP(8)
    m = Run(code).memory
    Check("the RAM",(m[RAM],m[RAM + 0x7F],m[RAM + 1]) == (0x66,0x22,0xFF),m[RAM:RAM + 9].hex())
    Check("the video chip's",m[RAM + 2] == 0x5A and m[VDC + 0xA3] == 0x7F,m[RAM + 2])
    Check("locked when it is on",m[RAM + 4] == 0 and m[RAM + 5] == 0,m[RAM + 4:RAM + 6].hex())
    Check("an even Y, and a group's one Y",m[RAM + 6] == 0x44 and m[RAM + 7] == 0x50,m[RAM + 6:RAM + 8].hex())
    Check("nothing there",m[RAM + 8] == 0xFF,m[RAM + 8])
    copy = P1(0xAF) + OUTX(0x15,0x77) + P1(0xE7) + INX(0x15) + [ 0x90 ]         # P14, P13 at 0 and P16 at 1 : from the RAM, and to the chip
    m = Run(copy).memory;Check("copying to the video chip",m[VDC + 0x15] == 0x77 and m[RAM + 0x15] == 0x77,hex(m[VDC + 0x15]))
    for console in CONSOLES: Check(console + " : its own ROM",Run([],5,console = console).memory[0x3FF] == (0x52 if console == "c52" else 0))

def Cartridges():
    jump = [ 0x04,0x10 ]                                                        # To itself
    for size in (2,4,8,16):
        banks = size // 2
        cart = bytearray(b"".join(bytes([ n ]) * 0x400 + bytes([ 0x80 + n ]) * 0x400 for n in range(banks)))
        rom = bytearray(ROM(None))
        for n in (range(4) if size < 16 else range(8)):
            code = [ 0x23,0xFC | n,0x39 ] if size < 16 else P1(0xAF) + OUTX(0x80,n) + P1(0xFE)
            here = 0x10 + len(code);rom[0x10:0x12 + len(code)] = bytes(code + [ 0x04,here ])
            m = Run(None,5,cartridge = bytes(cart),rom = bytes(rom)).memory
            want = n % banks
            Check("{0}K, bank {1}".format(size,n),(m[0x400],m[0x7FF],m[0x800],m[0xC00]) == (want,want,0x80 + want,0x80 + want),m[0x400:0x1000:0x400].hex())
        rom[0x10:0x12] = bytes(jump);m = Run(None,5,cartridge = bytes(cart),rom = bytes(rom)).memory
        Check("{0}K, when it starts".format(size),m[0x400] == banks - 1,m[0x400])
    for what,data in [ ("too short",bytes(200)),("too long",bytes(0x5000)),("no cartridge was that size",bytes(0xC00)) ]:
        r = Run(None,5,cartridge = data);Check("a file : " + what,r.code == 1 and what in r.log,r.log[-200:])

def Controls():
    scan = []
    for row in range(6): scan += [ 0x23,0xFB,0x39,0x23,0xF8 | row,0x3A,0x0A ] + KEEP(row)
    for n in (0,1): scan += [ 0x23,0xFB,0x39,0x23,0xF8 | n,0x3A,0x08 ] + KEEP(8 + n)
    scan += [ 0x84,0x00 ]
    empty = Run(scan).memory[RAM:RAM + 10]
    Check("nothing pushed",empty == bytes([ 0xF8 | n for n in range(6) ] + [ 0 ] * 2 + [ 0xFF ] * 2),empty.hex())
    keys = [ "01234567","89~~_?LP","+WERTUIO","QSDFGHJK","AZXCVBM.","-*/=YNce" ]
    tests = [ ("K" + k,row,(7 - i) << 5 | 8 | row) for row in range(6) for i,k in enumerate(keys[row]) if k != "~" ]
    tests += [ (stick + way,7 + int(stick),0xFF & ~(1 << i)) for stick in "12" for i,way in enumerate("URDLF") ]
    with ThreadPoolExecutor(6) as pool: seen = list(pool.map(lambda t: Run(scan,20,"-hold",t[0] + "@50-900").memory[RAM:RAM + 10],tests))
    for (name,at,value),m in zip(tests,seen): Check("switch " + name,m == bytes(value if i == at else v for i,v in enumerate(empty)),m.hex())

def Times():
    count = [ 0xB8,0x20,0x10,0xF0,0x96,0x07,0x18,0x10 ]                         # mov r0,#20 : inc @r0 : mov a,@r0 : jnz : inc r0 : inc @r0. (at 400)
    for console,(clock,cycle,line,lines) in CONSOLES.items():
        handler = [ 0xB8,0x30,0x10,0xB8,0xA1,0x80,0x93 ]                        # Counts at 30, and reads the status
        m = Run(P1(0xB7) + [ 0x05 ],100,rom = ROM(None,outside = handler),console = console).memory
        Check(console + " : an interrupt a field",m[CPU + 0x30] in (100,101),m[CPU + 0x30])
        code = [ 0xB9,0x21,0xB8,0x20,0x10,0xF0,0x96,0x04,0x11,0x84,0x04 ]       # inc @r0 ; mov a,@r0 ; jnz 404 : 4, and 7 when it goes over
        m = Run(code,100,console = console).memory;n = m[CPU + 0x20] + 256 * m[CPU + 0x21]
        want = 101 * line * lines / cycle / (4 + 3 / 256) % 65536
        Check(console + " : how fast it is",abs(n - want) < 20,(n,want))
        ticks = [ 0x23,0x38,0x62,0x25,0x45 ]                                    # It counts 200 lines, and then interrupts : two a frame at most
        timer = [ 0x23,0x38,0x62,0xB8,0x31,0x10,0x93 ]
        m = Run(ticks,100,rom = ROM(None,timer = timer),console = console).memory
        falls = 243                                                             # (The blank after the last line of the picture goes into the long one.)
        Check(console + " : T1 falls once a line, and once in the long blank",abs(m[CPU + 0x31] - 101 * falls / 200) < 2.5,(m[CPU + 0x31],101 * falls / 200))
    m = Run([ 0x23,0x00,0x62,0x25,0x55 ],100,rom = ROM(None,timer = [ 0xB8,0x32,0x10,0x93 ])).memory
    Check("the timer",m[CPU + 0x32] == 101 * 455 * 263 // 20 // 8192,m[CPU + 0x32])
    beam = P1(0xB7) + OUTX(0xA0,2)                                              # Where the beam is, when the line is 100
    here = len(beam);beam += INX(0xA4) + [ 0xD3,100,0x96,here ] + OUTX(0xA0,0) + INX(0xA4) + KEEP(0)
    beam += INX(0xA4) + KEEP(1) + INX(0xA5) + KEEP(2) + INX(0xA5) + KEEP(3)
    m = Run(beam).memory[RAM:RAM + 4];Check("the beam, and holding where it was",m[0] in (100,101) and m[0] == m[1] and m[2] == m[3] and m[2] < 228,m.hex())
    split = P1(0xB7) + OUTX(0xA3,0x08) + OUTX(0xA0,2)                           # Another colour from line 100
    a = len(split);split += INX(0xA4) + [ 0xD3,100,0x96,a ] + OUTX(0xA3,0x20)
    b = len(split);split += INX(0xA4) + [ 0xD3,200,0x96,b ] + OUTX(0xA3,0x08) + [ 0x84,a ]
    p = Run(split).picture;lines = [ p[y][350] for y in range(HEIGHT) ]
    first,count = lines.index(COLOURS[1]) + TOP,lines.count(COLOURS[1])
    Check("a colour changed part of the way down",first in (100,101,102) and count in (99,100,101),(first,count))

def Edges(sound): return [ i for i in range(24001,len(sound)) if sound[i - 1] <= 0 < sound[i] ]

def Sounds():
    def Sound(bits,control,frames = 100,console = "odyssey2"):
        return Run(P1(0xB7) + [ b for i in range(3) for b in OUTX(0xA7 + i,bits >> (16 - 8 * i) & 255) ] + OUTX(0xAA,control),frames,console = console)
    for console,(clock,_,line,lines) in CONSOLES.items():
        for fast,step in ((0x20,4),(0,16)):
            r = Sound(0x555555,0x8F | fast,console = console);e = Edges(r.sound);f = 48000 * (len(e) - 1) / (e[-1] - e[0]);want = clock / line / step / 2
            Check("{0} : a tone, {1}".format(console,"fast" if fast else "slow"),abs(f / want - 1) < 0.01,(f,want))
    e = Edges(Sound(0xFFF000,0xAF).sound);f = 48000 * (len(e) - 1) / (e[-1] - e[0]);want = 7159090 / 455 / 4 / 24
    Check("24 bits go round",abs(f / want - 1) < 0.01,(f,want))
    size = [ (lambda s: max(s) - min(s))(Sound(0x0FF0FF,0x80 | v).sound[36000:]) for v in (0,5,10,15) ]
    Check("how loud",size[0] == 0 and all(abs(size[i] / size[3] - i / 3) < 0.04 for i in (1,2)),size)
    Check("off",max(Sound(0x555555,0x2F).sound[24000:]) == 0)
    s = Sound(0x123456,0xBF,300).sound;gaps = { b - a for a,b in zip(Edges(s),Edges(s)[1:]) };Check("noise",len(gaps) > 20,len(gaps))
    handler = [ 0xB8,0xA1,0x80,0x37,0x52,0x49,0xB8,0x33,0x10,0x93 ]             # Counts those with bit 2 of the status
    m = Run(P1(0xB7) + OUTX(0xA0,4) + OUTX(0xAA,0x20) + [ 0x05 ],100,rom = ROM(None,outside = handler)).memory
    Check("the sound's interrupts",abs(m[CPU + 0x33] - (101 * 263 / 96) % 256) < 3,(m[CPU + 0x33],101 * 263 / 96))

if __name__ == "__main__":
    with ThreadPoolExecutor(6) as pool: list(pool.map(lambda test: test(),(Pictures,Collisions,Memory,Cartridges,Controls,Times,Sounds)))
    print("{0} checks, {1} wrong".format(checks,wrong))
    sys.exit(wrong != 0)
