"""Writes Bytebeat.kicad_sym (project symbol library). Plain python3, from the hardware folder:
   python3 scripts/make_symbols.py
Pico2: KiCad's MCU_Module:RaspberryPi_Pico (same pinout), with GND / AGND typed power_in (the stock symbol has them as
power_out, which ERC flags against every GND symbol). As CVSpeak's make_symbols.py."""
import sys
sys.path.insert(0, 'scripts')
from lib import flat
from sx import Sym, dump, find, find1

s = '(kicad_symbol_lib (version 20241209) (generator "make_symbols.py") (generator_version "9.0")\n'
pico = flat('MCU_Module', 'RaspberryPi_Pico')
pico[1] = 'Pico2'
for u in find(pico, 'symbol'):
    u[1] = 'Pico2' + u[1][len('RaspberryPi_Pico'):]
    for p in find(u, 'pin'):
        if find1(p, 'name')[1] in ('GND', 'AGND'): p[1] = Sym('power_in')
for p in find(pico, 'property'):
    if p[1] == 'Value': p[2] = 'Pico 2'
    if p[1] == 'Description': p[2] = 'Raspberry Pi Pico 2 (RP2350), same pinout as the Pico'
s += '  ' + dump(pico, 1) + '\n)\n'
open('Bytebeat.kicad_sym', 'w').write(s)
print('wrote Bytebeat.kicad_sym')
