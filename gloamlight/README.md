# Gloamlight

A small, hand-made 2D action-platformer (metroidvania) written in C++17 with [raylib](https://www.raylib.com/).
It takes inspiration from games like *Hollow Knight*: a moody underground kingdom, tight melee combat,
abilities that open new paths, rest shrines, and losing your currency when you die until you go back for it.
Every character, area, sprite and sound here is original. All art is drawn in code with shapes, and all
audio is synthesized when the game starts, so the project has **no asset files**.

![Title](docs/title.png)

| | |
|---|---|
| ![Gloamroot Tunnels](docs/gloamroot.png) | ![The Mosswarden](docs/mosswarden.png) |
| ![The Lantern Spire](docs/spire.png) | |

## Play in your browser

The browser version is a single HTML file built with Emscripten. To rebuild it, configure the desktop build once
(so raylib is downloaded), then run `web/build_web.sh` with `emcc` on your PATH. The result is `web/out/gloamlight.html`.
Open it from a local web server, or publish it anywhere that serves static files.

## The story

You are a small wick-spirit kindled from the last ember of the Great Lantern. The Lantern used to light all of
Gloamdeep from the top of the Spire. Descend through the caverns, find the old gifts, defeat the
**Mosswarden** and climb the Lantern Spire to light it again.

## Building

You need CMake 3.16 or newer and a C++17 compiler. raylib 5.5 is downloaded automatically on the first configure
(this needs internet access once).

```bash
cd gloamlight
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Then run `build/gloamlight` (on Windows with Visual Studio, `build\Release\gloamlight.exe`).

**Linux** may need the X11/OpenGL development packages first:

```bash
sudo apt install build-essential cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libasound2-dev
```

**Windows**: open the folder in Visual Studio ("Open Folder" uses CMake directly), or use the commands above
from a Developer Command Prompt. **macOS**: install the Xcode command line tools and CMake (`brew install cmake`).

## Controls

| Action | Keyboard | Gamepad |
|---|---|---|
| Move / aim | Arrows or WASD | D-pad / left stick |
| Jump (hold for higher) | Space or Z | A |
| Slash (hold up/down to aim) | X or J | X |
| Dash *(once unlocked)* | C, K or Left Shift | RB or B |
| Ember: **tap** to cast a bolt, **hold** to heal | F or L | Y |
| Rest / read / trade | Up (when standing next to it) | D-pad up |
| Pause | Esc or P | Start |
| Fullscreen | F11 | |

## How to play

- **Slash enemies to fill your ember vessel** (the orb in the top-left). Each third of the vessel pays for one heal
  or one fire bolt. Hold the ember key while standing still to heal one flame of health.
- **Pogo**: slash downward in mid-air to bounce off enemies, crystals and even spikes.
- **Shards** drop from enemies and teal crystals. Spend them with *Oro the Lamplighter* in Warden's Gate.
- **Death**: you wake at the last shrine you rested at, and your shards stay behind with a purple *echo* where you
  fell. Touch it to get them back. Die again first, and they are gone.
- **Shrines** heal you fully and become your respawn point.
- Look for cracked pale stone. It breaks, and some of it hides secrets.

### Abilities

| Ability | Where | What it does |
|---|---|---|
| Gust Cloak | Shrine of Swiftness | Dash, on the ground and once per jump in the air |
| Moss Grip | The Weeping Shaft | Cling to and jump off walls |
| Moth Wings | Defeat the Mosswarden | Double jump |
| Heart Ember / Heartwick | Hidden, and from the shop | +1 maximum health |

## Project layout

```
gloamlight/
├── CMakeLists.txt        build script (fetches raylib)
├── src/main.cpp          the whole game: physics, combat, AI, boss, lighting, audio, UI
├── src/rooms.h           level data (generated)
├── web/                  browser build: page shell, build script, GLFW shims for older emscripten
├── tools/gen_rooms.py    level generator. Edit the rooms here, then run it again
└── docs/                 screenshots
```

To change the levels, edit `tools/gen_rooms.py` and run `python3 tools/gen_rooms.py src/rooms.h`.
The legend for the map characters is at the top of that script. Doors are digits: a `3` on the right edge of
one room leads to the room that has a `3` on its left edge.

### Developer flags

These are useful for testing levels without playing from the start:

```
--room N --tx X --ty Y   start in room N at tile (X, Y)
--all                    unlock every ability
--noenemies              remove regular enemies
--bosshp N               start the boss with N health
--script "R30 RJ12 A1"   scripted input: held keys (L R U D J A S F) + number of frames
--shot out.png --frames N   save a screenshot after N frames and quit (prints the player state)
```
