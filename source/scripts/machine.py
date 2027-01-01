#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Odyssey 2 in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import time
from control import *

NAME = "the Odyssey 2"
GREETING = "ODYSSEY2CONTROL"
ROMS = "magnavox-odyssey2"
HAS = "try sound network profile regs load"
REGISTERS = [ "A","PSW","PC","T","P1","P2" ]
FLAGS = ("PSW","CAFB----")
START_DIRECTORY = "/software/magnavox-odyssey2"
LOAD_AT = None

def Cartridge(link):
    where,title = [ bytes.fromhex(h).decode("latin-1") for h in (link.Command("CART") + " ").split(" ")[:2] ]
    print("{0} : {1}".format(where,title) if where else "There is none in")

#
#       The switches : the joystick, 1 or 2, then U R D L for the ways it goes and F for its button. K is the keyboard, with what is on the key :
#       K_ is the space, Kc CLEAR and Ke ENTER. Those joined with & go together, and :2 holds them for 2 seconds.
#
WAYS = "URDLF"
KEYS = [ "01234567","89~~_?LP","+WERTUIO","QSDFGHJK","AZXCVBM.","-*/=YNce" ]

def PressPads(link,text):
    names,_,seconds = text.partition(":")
    sticks,rows = [ 0 ] * 2,[ 0 ] * 6
    for name in names.split("&"):
        row = [ n for n in range(6) if name[:1] in ("K","k") and len(name) == 2 and name[1] != "~" and name[1] in KEYS[n] ]
        if row: rows[row[0]] |= 1 << KEYS[row[0]].index(name[1])
        elif len(name) == 2 and name[0] in "12" and name[1].upper() in WAYS: sticks[int(name[0]) - 1] |= 1 << WAYS.index(name[1].upper())
        else: raise ControlError("pad : 1 or 2 and one of U R D L F, or K and a key : 0-9 A-Z + - * / = . ?, _ for the space, c CLEAR, e ENTER")
    def Hold(s,r):
        for n in range(2): link.Command("PAD",n,"{0:X}".format(s[n]))
        for n in range(6): link.Command("KEYPAD",n,"{0:X}".format(r[n]))
    Hold(sticks,rows)
    end = time.time() + (float(seconds) if seconds else 0.15)
    while time.time() < end:
        time.sleep(min(5,max(0,end - time.time())))
        link.Command("STATUS")                                                  # (Or the board would think that it had gone.)
    Hold([ 0 ] * 2,[ 0 ] * 6)
    time.sleep(0.1)

CONSOLES = [ "odyssey2","g7000","c52" ]

@Command("console [odyssey2 | g7000 | c52]","which console it is, or change it, and restart","media",(0,1))
def Console(link,storage,words,args):
    if words and words[0].lower() not in CONSOLES: raise ControlError("console : " + ", ".join(CONSOLES))
    print(bytes.fromhex(link.Command("CONSOLE",*[ CONSOLES.index(w.lower()) for w in words ])).decode("latin-1"))

@Command("resetkey","press the console's RESET button","machine")
def ResetKeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("cart [name | -]","what cartridge is in, or change it, and restart","media",(0,1))
def Cart(link,storage,words,args):
    if words:
        link.Command("START",*([] if words[0] in ("-","none") else [ Name(words[0]) ]),timeout = 60)
        time.sleep(0.5)
    Cartridge(link)

@Command("start <file | ->","put in a cartridge that is on the storage (- takes it out), and restart","media",words = (1,1))
def StartCommand(link,storage,words,args):
    link.Command("START",*([ Name(words[0]) ] if words[0] != "-" else []),timeout = 60)
    time.sleep(0.5)
    Cartridge(link)

@Command("pad <switches> ...","press switches, one after another : 1U is the first joystick up (U R D L, and F its button), and K5 the keyboard's 5 (K_ the space, Kc CLEAR, Ke ENTER). Those joined with & go together, and 1U:2 is 2 seconds","input",words = (1,MANY))
def PadCommand(link,storage,words,args):
    for switches in words: PressPads(link,switches)

def SpeedName(n): return "Flat out" if n == 0 else "{0} times real speed".format(n / 100)  # (It is in hundredths here)

@Command("cores [seconds] [speed]","what each core is doing (default : 10 seconds, real speed)",words = (0,2))
def CoresCommand(link,storage,words,args):
    Measure(link,float(words[0]) if words else 10,int(float(words[1]) * 100) if len(words) > 1 else 100,True)

@Command("speed [n]","show or set the speed : 0.25 to 16 times, 0 flat out",words = (0,1))
def SpeedCommand(link,storage,words,args):
    n = int(link.Command("SPEED",*["{0:X}".format(int(float(w) * 100)) for w in words]),16)
    print(SpeedName(n))
