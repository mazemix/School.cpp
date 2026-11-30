#!/usr/bin/env python3
"""Generates src/rooms.h from simple rectangle-carving commands.
Legend: # rock  . air  = one-way platform  ^ spikes  x breakable wall  % crystal (no wall-cling)
        g boss gate  0-9 doors (paired between rooms)  P start  S shrine  L lore tablet  V vendor
        o shard rock  D dash  W wall-cling  H heart  E great lantern
        c crawler  f flyer  s spitter  h charger  B boss"""
import sys

class Room:
    def __init__(s, name, w, h, pal):
        s.name, s.w, s.h, s.pal = name, w, h, pal
        s.g = [['#'] * w for _ in range(h)]
    def rect(s, x0, y0, x1, y1, c='.'):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                s.g[y][x] = c
    def put(s, x, y, c):
        s.g[y][x] = c
    def rows(s):
        return [''.join(r) for r in s.g]

rooms = []

# 0 -------------------------------------------------------------- THE CRADLE
r = Room("THE CRADLE", 56, 18, 0)
r.rect(2, 2, 54, 13)
r.rect(2, 2, 7, 3, '#'); r.rect(2, 4, 3, 4, '#')
r.rect(44, 2, 54, 3, '#'); r.rect(49, 4, 54, 5, '#'); r.rect(53, 6, 54, 10, '#')
r.rect(18, 2, 24, 2, '#'); r.rect(20, 3, 22, 3, '#')
r.rect(55, 11, 55, 13, '0')
r.rect(20, 14, 23, 14); r.rect(20, 15, 23, 15, '^')
r.rect(33, 10, 36, 10, '='); r.rect(41, 7, 44, 7, '=')
r.put(42, 6, 'o')
r.put(5, 13, 'P'); r.put(11, 13, 'S'); r.put(15, 13, 'L'); r.put(31, 13, 'c'); r.put(47, 13, 'o')
rooms.append(r)

# 1 -------------------------------------------------------- GLOAMROOT TUNNELS
r = Room("GLOAMROOT TUNNELS", 90, 32, 1)
r.rect(1, 2, 74, 7); r.rect(75, 5, 88, 7)
r.rect(0, 5, 0, 7, '0'); r.rect(89, 5, 89, 7, '1')
r.rect(30, 8, 60, 28)                       # cavern
r.rect(61, 26, 88, 28); r.rect(89, 26, 89, 28, '2')
r.rect(40, 28, 43, 28, '^')
for y in (26, 20, 14): r.rect(32, y, 36, y, '=')
for y in (23, 17): r.rect(37, y, 41, y, '=')
r.rect(31, 11, 35, 11, '=')
for y in (26, 20, 14): r.rect(49, y, 53, y, '=')
for y in (23, 17, 11): r.rect(54, y, 58, y, '=')
r.rect(80, 5, 80, 7, 'x')                   # breakable wall to the alcove
r.rect(29, 26, 29, 28, 'x'); r.rect(21, 25, 28, 28)   # secret chamber
r.put(23, 28, 'H'); r.put(26, 28, 'o')
r.rect(1, 2, 5, 3, '#'); r.rect(12, 2, 16, 2, '#'); r.rect(45, 2, 52, 3, '#'); r.rect(47, 4, 50, 4, '#')
r.put(8, 7, 'L'); r.put(20, 7, 'c'); r.put(68, 4, 'f'); r.put(45, 12, 'f'); r.put(40, 19, 'f')
r.put(50, 28, 'c'); r.put(74, 28, 'c'); r.put(85, 28, 'o'); r.put(66, 7, 'c')
rooms.append(r)

# 2 ------------------------------------------------------ SHRINE OF SWIFTNESS
r = Room("SHRINE OF SWIFTNESS", 40, 18, 2)
r.rect(1, 3, 38, 13); r.rect(0, 11, 0, 13, '1')
r.rect(1, 3, 38, 3, '#'); r.rect(10, 4, 11, 6, '#'); r.rect(27, 4, 28, 6, '#')
r.rect(30, 12, 35, 13, '#'); r.rect(31, 11, 34, 11, '#')  # dais
r.rect(14, 9, 18, 9, '=')
r.put(32, 10, 'D'); r.put(20, 13, 'h'); r.put(24, 13, 'L'); r.put(5, 13, 'c')
rooms.append(r)

# 3 ------------------------------------------------------------ FUNGAL DEPTHS
r = Room("FUNGAL DEPTHS", 84, 26, 3)
r.rect(1, 4, 82, 20); r.rect(0, 18, 0, 20, '2'); r.rect(83, 18, 83, 20, '3')
r.rect(1, 4, 15, 7, '#'); r.rect(16, 4, 20, 5, '#'); r.rect(34, 4, 38, 6, '#'); r.rect(60, 4, 66, 5, '#')
r.rect(20, 18, 26, 20, '#')                 # mound 1
r.rect(37, 19, 39, 20, '#'); r.rect(40, 17, 45, 20, '#')  # mound 2 with step
r.rect(58, 21, 66, 21); r.rect(58, 22, 66, 22, '^')         # dash pit
r.rect(30, 14, 34, 14, '='); r.rect(49, 12, 53, 12, '=')
r.put(51, 11, 'o')
r.put(6, 20, 'S'); r.put(23, 17, 's'); r.put(43, 16, 's'); r.put(14, 20, 'c'); r.put(50, 20, 'c')
r.put(34, 10, 'f'); r.put(70, 12, 'f'); r.put(73, 20, 'L'); r.put(78, 20, 'o'); r.put(55, 20, 'h')
rooms.append(r)

# 4 ------------------------------------------------------- THE WEEPING SHAFT
r = Room("THE WEEPING SHAFT", 28, 44, 4)
r.rect(1, 36, 26, 41); r.rect(0, 39, 0, 41, '3')
r.rect(10, 4, 14, 35)                       # shaft
r.rect(10, 3, 26, 8); r.rect(27, 6, 27, 8, '4')
r.rect(15, 3, 26, 4, '#')
r.rect(10, 29, 11, 29, '#'); r.rect(13, 23, 14, 23, '#'); r.rect(10, 17, 11, 17, '#'); r.rect(13, 11, 14, 11, '#')
r.rect(4, 39, 8, 39, '='); r.rect(10, 36, 14, 36, '=')   # ledges up into the shaft
r.put(21, 41, 'W'); r.put(2, 41, 'L'); r.put(12, 20, 'f'); r.put(12, 31, 'f'); r.put(22, 8, 'o')
rooms.append(r)

# 5 ----------------------------------------------------------- WARDEN'S GATE
r = Room("WARDEN'S GATE", 44, 18, 5)
r.rect(1, 4, 42, 13); r.rect(0, 11, 0, 13, '4'); r.rect(43, 11, 43, 13, '5')
r.rect(1, 4, 42, 4, '#'); r.rect(14, 5, 15, 7, '#'); r.rect(28, 5, 29, 7, '#')
r.put(7, 13, 'S'); r.put(19, 13, 'V'); r.put(34, 13, 'L')
rooms.append(r)

# 6 ------------------------------------------------------- MOSSWARDEN'S HALL
r = Room("MOSSWARDEN'S HALL", 44, 20, 6)
r.rect(1, 3, 42, 16); r.rect(0, 14, 0, 16, '5'); r.rect(43, 14, 43, 16, '6')
r.rect(2, 14, 2, 16, 'g'); r.rect(41, 14, 41, 16, 'g')
r.rect(1, 3, 3, 13, '#'); r.rect(40, 3, 42, 13, '#')
r.rect(8, 11, 12, 11, '='); r.rect(31, 11, 35, 11, '=')
r.put(30, 16, 'B')
rooms.append(r)

# 7 ---------------------------------------------------------- LANTERN SPIRE
r = Room("THE LANTERN SPIRE", 36, 42, 7)
r.rect(1, 3, 34, 39); r.rect(0, 37, 0, 39, '6')
r.rect(1, 3, 6, 35, '%'); r.rect(29, 3, 34, 35, '%')
r.rect(7, 3, 28, 3, '%')
plats = [(35, 9, 13), (30, 17, 21), (25, 23, 26), (20, 15, 19), (15, 8, 12), (10, 16, 22)]
for (y, a, b) in plats: r.rect(a, y, b, y, '=')
r.put(19, 9, 'E'); r.put(12, 27, 'f'); r.put(24, 16, 'f'); r.put(30, 39, 'o')
rooms.append(r)

out = ['// Generated by tools/gen_rooms.py -- edit that script, not this file.',
       '#pragma once', '#include <vector>', '#include <string>', '',
       'struct RoomDef { const char* name; int palette; std::vector<std::string> map; };', '',
       'static const std::vector<RoomDef> ROOM_DEFS = {']
for r in rooms:
    out.append('    { "%s", %d, {' % (r.name, r.pal))
    for row in r.rows():
        out.append('        "%s",' % row)
    out.append('    }},')
out.append('};')
open(sys.argv[1] if len(sys.argv) > 1 else 'rooms.h', 'w').write('\n'.join(out) + '\n')
if '--print' in sys.argv:
    for r in rooms:
        print(r.name); print('\n'.join(r.rows())); print()
