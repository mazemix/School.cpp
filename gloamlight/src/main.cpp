// =====================================================================================
//  GLOAMLIGHT  -  a small hand-made metroidvania
//
//  You are a wick-spirit kindled from the last ember of the Great Lantern.
//  Descend through Gloamdeep, gain new abilities, defeat the Mosswarden and
//  climb the Lantern Spire to rekindle the light.
//
//  Single-file C++17 + raylib. All art is drawn with primitives and every sound
//  is synthesized at startup, so there are no asset files.
// =====================================================================================
#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <string>
#include <set>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <functional>
#include "rooms.h"
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

// ------------------------------------------------------------------ constants
static const int   SW = 1280, SH = 720;          // internal render resolution
static const float TS = 32.0f;                   // tile size in world units
static const float ZOOM = 1.25f;

static const float GRAVITY    = 2100.0f;
static const float MAX_FALL   = 820.0f;
static const float RUN_SPEED  = 280.0f;
static const float JUMP_VEL   = 700.0f;
static const float DJUMP_VEL  = 640.0f;
static const float DASH_SPEED = 880.0f;
static const float DASH_TIME  = 0.17f;
static const float DASH_CD    = 0.40f;
static const float EMBER_COST = 33.0f;
static const float EMBER_MAX  = 99.0f;

// ------------------------------------------------------------------ small helpers
static unsigned int rngState = 0x1234567u;
static float frand() { rngState = rngState * 1664525u + 1013904223u; return (rngState >> 8) / 16777216.0f; }
static float frand(float a, float b) { return a + (b - a) * frand(); }
static unsigned hash2(int x, int y, int s = 0) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float approach(float v, float target, float step) {
    if (v < target) return fminf(v + step, target);
    return fmaxf(v - step, target);
}
static float sgn(float v) { return v < 0 ? -1.0f : 1.0f; }
static Color alpha(Color c, float a) { c.a = (unsigned char)clampf(c.a * a, 0, 255); return c; }
static Color lerpC(Color a, Color b, float t) {
    t = clampf(t, 0, 1);
    return Color{ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                  (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
}
static void tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) std::swap(b, c);      // raylib wants counter-clockwise order
    DrawTriangle(a, b, c, col);
}
static void quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) { tri(a, b, c, col); tri(a, c, d, col); }
static float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

static void textC(const std::string& s, float cx, float y, float size, Color c, float spacing = -1) {
    if (spacing < 0) spacing = size / 10.0f;
    Font f = GetFontDefault();
    // draw line by line so each line is centred
    size_t start = 0; float yy = y;
    while (true) {
        size_t nl = s.find('\n', start);
        std::string line = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        Vector2 m = MeasureTextEx(f, line.c_str(), size, spacing);
        DrawTextEx(f, line.c_str(), Vector2{ floorf(cx - m.x / 2), floorf(yy) }, size, spacing, c);
        yy += size * 1.35f;
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
}
static void textL(const std::string& s, float x, float y, float size, Color c) {
    DrawTextEx(GetFontDefault(), s.c_str(), Vector2{ floorf(x), floorf(y) }, size, size / 10.0f, c);
}

// ------------------------------------------------------------------ palettes
struct Palette { Color bgTop, bgBot, farC, midC, rock, edge, moss, glow, ambient; };
static const Palette PALS[8] = {
    {{16,22,38,255},{30,42,62,255},{24,32,50,255},{14,20,34,255},{20,24,36,255},{64,76,100,255},{70,130,120,255},{120,220,210,255},{92,100,138,255}},
    {{10,22,26,255},{22,44,46,255},{18,36,40,255},{10,24,28,255},{16,24,26,255},{54,84,78,255},{80,150,100,255},{140,240,170,255},{72,96,100,255}},
    {{18,24,44,255},{42,54,88,255},{30,38,64,255},{18,24,44,255},{24,28,44,255},{92,106,144,255},{110,130,190,255},{170,200,255,255},{104,112,152,255}},
    {{20,12,30,255},{46,26,54,255},{36,22,46,255},{22,12,30,255},{26,18,32,255},{88,62,100,255},{160,90,170,255},{240,140,230,255},{88,72,108,255}},
    {{8,14,26,255},{18,32,54,255},{14,24,42,255},{8,16,30,255},{14,20,32,255},{52,72,104,255},{60,110,150,255},{110,190,255,255},{62,76,108,255}},
    {{24,20,22,255},{52,42,38,255},{38,30,30,255},{24,20,22,255},{30,26,28,255},{104,88,78,255},{110,130,80,255},{255,200,120,255},{104,92,96,255}},
    {{14,20,14,255},{36,48,32,255},{24,34,22,255},{14,20,12,255},{22,26,20,255},{72,92,62,255},{100,150,70,255},{190,240,120,255},{84,92,82,255}},
    {{30,26,40,255},{72,58,62,255},{52,44,58,255},{30,26,38,255},{32,30,44,255},{124,112,152,255},{200,170,120,255},{255,220,150,255},{124,112,132,255}},
};

static const char* LORE[8] = {
    "Before the long dark, the Great Lantern burned atop the Spire\nand all of Gloamdeep was warm.\n\nLittle wick, you were kindled from its final ember.\nDescend. Climb. Rekindle it.",
    "The roots remember the light.\n\nStrike the pale, cracked stone\nwhere cold air whistles through.",
    "Here the swift ones trained, quicker than falling water.\n\nTake their gift, and cross what cannot be leapt.",
    "Beyond lies the Weeping Shaft.\nIts walls are slick with sorrow.\n\nOnly those who cling may climb.",
    "Many fell here.\nThose who held fast to the walls did not.",
    "The Mosswarden guards the stair.\n\nOnce it tended the Lantern.\nNow it tends only the dark.",
    "", "",
};

// ------------------------------------------------------------------ audio
static bool audioOk = false;
struct Sfx { Sound slash, hit, jump, land, hurt, dash, pickup, bolt, heal, roar, shard, brk, death, slam, clang; };
static Sfx sfx;
static Sound music;

static Sound synth(float dur, const std::function<float(float, float)>& f, float vol) {
    const int sr = 22050;
    int n = (int)(dur * sr);
    std::vector<short> buf(n);
    for (int i = 0; i < n; i++) {
        float t = (float)i / sr;
        float v = clampf(f(t, t / dur) * vol, -1, 1);
        buf[i] = (short)(v * 32767);
    }
    Wave w; w.frameCount = (unsigned)n; w.sampleRate = sr; w.sampleSize = 16; w.channels = 1; w.data = buf.data();
    return LoadSoundFromWave(w);
}
static float noise() { return frand() * 2 - 1; }
static float sweep(float t, float dur, float f0, float f1) { return 2 * PI * (f0 * t + (f1 - f0) * t * t / (2 * dur)); }

static void buildAudio() {
    InitAudioDevice();
    audioOk = IsAudioDeviceReady();
    if (!audioOk) return;
    float lp = 0;
    sfx.slash = synth(0.13f, [&](float, float p) { float n = noise(); float v = n - lp * 0.6f; lp = n; return v * powf(1 - p, 3); }, 0.30f);
    sfx.hit   = synth(0.16f, [](float t, float p) { return sinf(sweep(t, 0.16f, 190, 55)) * powf(1 - p, 2) + noise() * 0.5f * powf(1 - p, 5); }, 0.55f);
    sfx.jump  = synth(0.09f, [](float t, float p) { return sinf(sweep(t, 0.09f, 280, 520)) * (1 - p); }, 0.16f);
    lp = 0;
    sfx.land  = synth(0.08f, [&](float, float p) { lp = lp * 0.8f + noise() * 0.2f; return lp * 3 * powf(1 - p, 3); }, 0.35f);
    sfx.hurt  = synth(0.38f, [](float t, float p) { float sq = sinf(sweep(t, 0.38f, 420, 110)) > 0 ? 1.f : -1.f; return (sq * 0.5f + noise() * 0.4f) * powf(1 - p, 2); }, 0.30f);
    lp = 0;
    sfx.dash  = synth(0.22f, [&](float, float p) { lp = lp * 0.6f + noise() * 0.4f; return lp * 2.2f * sinf(PI * p); }, 0.30f);
    sfx.pickup = synth(0.75f, [](float t, float) {
        const float notes[4] = { 523.25f, 659.25f, 783.99f, 1046.5f };
        float v = 0;
        for (int i = 0; i < 4; i++) { float lt = t - i * 0.11f; if (lt > 0) v += sinf(2 * PI * notes[i] * lt) * expf(-lt * 5); }
        return v * 0.5f; }, 0.45f);
    sfx.bolt  = synth(0.32f, [](float t, float p) { return (sinf(sweep(t, 0.32f, 900, 180)) * 0.6f + noise() * 0.4f) * (1 - p); }, 0.30f);
    sfx.heal  = synth(0.55f, [](float t, float p) { return (sinf(2 * PI * 660 * t) + sinf(2 * PI * 990 * t) * 0.6f) * sinf(PI * p) * (0.7f + 0.3f * sinf(t * 60)); }, 0.18f);
    lp = 0;
    sfx.roar  = synth(1.5f, [&](float t, float p) {
        float ph = fmodf(t * (70 + 8 * sinf(t * 18)), 1.0f) * 2 - 1;
        lp = lp * 0.9f + noise() * 0.1f;
        return (ph * 0.6f + lp * 3) * smooth01(p * 8) * powf(1 - p, 1.5f); }, 0.45f);
    sfx.shard = synth(0.07f, [](float t, float p) { return sinf(sweep(t, 0.07f, 1500, 1900)) * (1 - p); }, 0.12f);
    lp = 0;
    sfx.brk   = synth(0.45f, [&](float t, float p) { lp = lp * 0.7f + noise() * 0.3f; return (lp * 2.5f + sinf(2 * PI * 60 * t) * 0.6f) * powf(1 - p, 2); }, 0.5f);
    sfx.death = synth(1.3f, [](float t, float p) { return (sinf(sweep(t, 1.3f, 220, 40)) * 0.7f + noise() * 0.2f) * (1 - p); }, 0.4f);
    lp = 0;
    sfx.slam  = synth(0.6f, [&](float t, float p) { lp = lp * 0.93f + noise() * 0.07f; return (lp * 6 + sinf(2 * PI * 45 * t)) * powf(1 - p, 2); }, 0.55f);
    sfx.clang = synth(0.18f, [](float t, float p) { return (sinf(2 * PI * 1250 * t) + sinf(2 * PI * 1870 * t) * 0.5f) * powf(1 - p, 3); }, 0.12f);

    // ambient pad: four slow chords that cross-fade and loop seamlessly
    const float LEN = 32.0f;
    const float chords[4][4] = { {110.0f, 130.81f, 164.81f, 220.0f}, {87.31f, 130.81f, 174.61f, 220.0f},
                                 {65.41f, 130.81f, 164.81f, 196.0f}, {98.0f, 123.47f, 146.83f, 196.0f} };
    float wl = 0;
    music = synth(LEN, [&](float t, float) {
        float v = 0;
        for (int k = 0; k < 4; k++) {
            float local = fmodf(t - 8.0f * k + LEN, LEN);
            if (local >= 10.0f) continue;
            float w = smooth01(local / 2.0f) * (1 - smooth01((local - 8.0f) / 2.0f));
            for (int i = 0; i < 4; i++) {
                float f = chords[k][i];
                v += w * (sinf(2 * PI * f * t) + 0.25f * sinf(2 * PI * f * 2.003f * t)) * (0.08f + 0.02f * sinf(t * 0.7f + i));
            }
        }
        // sparse water-drop bells
        const float drops[6][2] = { {2.0f, 880}, {6.5f, 1318.5f}, {13.0f, 987.8f}, {19.5f, 1174.7f}, {24.0f, 880}, {29.0f, 1318.5f} };
        for (auto& d : drops) { float lt = t - d[0]; if (lt > 0 && lt < 3) v += sinf(2 * PI * d[1] * lt) * expf(-lt * 2.2f) * 0.07f; }
        wl = wl * 0.995f + noise() * 0.005f;
        v += wl * 1.5f * (0.6f + 0.4f * sinf(t * 2 * PI / LEN * 3));
        return v; }, 0.55f);
}
static void play(Sound& s, float pitchVar = 0.0f, float vol = 1.0f) {
    if (!audioOk) return;
    SetSoundPitch(s, 1.0f + frand(-pitchVar, pitchVar));
    SetSoundVolume(s, vol);
    PlaySound(s);
}

// ------------------------------------------------------------------ input
struct Input {
    bool left, right, up, down;
    bool jumpP, jumpH, atkP, dashP, focusP, focusH, upP, pauseP, confirmP, backP, downP;
};
// --script "R30 RJ12 R40" : held keys (L R U D J=jump A=attack S=dash F=focus) + frame count
static std::vector<std::pair<std::string, int>> script;
static size_t scriptIdx = 0; static int scriptFrame = 0; static std::string scriptPrev;
static bool scriptActive() { return !script.empty(); }
static Input scriptInput() {
    Input in{};
    std::string cur = scriptIdx < script.size() ? script[scriptIdx].first : "";
    auto held = [&](char c) { return cur.find(c) != std::string::npos; };
    auto pressed = [&](char c) { return held(c) && scriptPrev.find(c) == std::string::npos; };
    in.left = held('L'); in.right = held('R'); in.up = held('U'); in.down = held('D');
    in.upP = pressed('U'); in.downP = pressed('D');
    in.jumpP = pressed('J'); in.jumpH = held('J'); in.atkP = pressed('A'); in.dashP = pressed('S');
    in.focusP = pressed('F'); in.focusH = held('F'); in.confirmP = in.jumpP; in.backP = in.atkP;
    scriptPrev = cur;
    if (scriptIdx < script.size() && ++scriptFrame >= script[scriptIdx].second) { scriptIdx++; scriptFrame = 0; }
    return in;
}
static bool padDown(int b) { return IsGamepadAvailable(0) && IsGamepadButtonDown(0, b); }
static bool padPressed(int b) { return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, b); }
static Input readInput() {
    Input in{};
    float ax = IsGamepadAvailable(0) ? GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X) : 0;
    float ay = IsGamepadAvailable(0) ? GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y) : 0;
    in.left  = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A) || padDown(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || ax < -0.4f;
    in.right = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D) || padDown(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || ax > 0.4f;
    in.up    = IsKeyDown(KEY_UP) || IsKeyDown(KEY_W) || padDown(GAMEPAD_BUTTON_LEFT_FACE_UP) || ay < -0.5f;
    in.down  = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S) || padDown(GAMEPAD_BUTTON_LEFT_FACE_DOWN) || ay > 0.5f;
    in.upP   = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
    in.downP = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    in.jumpP = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_Z) || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    in.jumpH = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_Z) || padDown(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    in.atkP  = IsKeyPressed(KEY_X) || IsKeyPressed(KEY_J) || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    in.dashP = IsKeyPressed(KEY_C) || IsKeyPressed(KEY_K) || IsKeyPressed(KEY_LEFT_SHIFT) ||
               padPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    in.focusP = IsKeyPressed(KEY_F) || IsKeyPressed(KEY_L) || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
    in.focusH = IsKeyDown(KEY_F) || IsKeyDown(KEY_L) || padDown(GAMEPAD_BUTTON_RIGHT_FACE_UP);
    in.pauseP = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || padPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
    in.confirmP = IsKeyPressed(KEY_ENTER) || in.jumpP;
    in.backP = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || in.atkP || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    return in;
}

// ------------------------------------------------------------------ game types
enum PickKind { PK_DASH, PK_WALL, PK_DOUBLE, PK_HEART };
enum ObjType  { O_SHRINE, O_LORE, O_VENDOR, O_ROCK, O_PICKUP, O_LANTERN };
enum EType    { E_CRAWLER, E_FLYER, E_SPITTER, E_CHARGER, E_BOSS };
enum PType    { P_GLOB, P_BOLT, P_WAVE, P_ROCK };
enum Scene    { SC_TITLE, SC_PLAY, SC_PAUSE, SC_SHOP, SC_MSG, SC_ENDING };

struct Player {
    Vector2 pos{ 0, 0 }, vel{ 0, 0 };
    float w = 20, h = 34;
    bool onGround = false;
    int facing = 1;
    float coyote = 0, jumpBuf = 0, dropT = 0;
    bool jumpCut = false;
    int airJumps = 0;
    bool canDash = true; float dashT = 0, dashCd = 0; int dashDir = 1;
    bool wallSlide = false; int wallDir = 0; float wallLock = 0;
    float atkT = 0, atkCd = 0; int atkDir = 0; int swing = 0; bool pogoDone = false;
    float recoilT = 0; int recoilDir = 0;
    float invuln = 0, knockT = 0;
    int hp = 5, maxHp = 5; float ember = 0; int shards = 0; int dmg = 1;
    bool hasDash = false, hasWall = false, hasDouble = false;
    float focusHold = 0; bool focusDown = false, focusing = false; float healProg = 0;
    float anim = 0, squash = 1, runPhase = 0;
    Vector2 safePos{ 0, 0 };
};

struct Enemy {
    EType type; Vector2 pos, vel{ 0, 0 }; float w, h; int hp, maxHp;
    int dir = -1; float t = 0; int state = 0; float flash = 0; bool alive = true;
    Vector2 home; int lastSwing = -1; float anim = 0; bool onGround = false; int wallHit = 0;
    float knock = 0; float aux = 0;
};

struct Proj {
    PType type; Vector2 pos, vel; float r; bool friendly; int dmg; float life; float delay = 0; bool alive = true;
    std::vector<int> hitList;
};

struct Particle { Vector2 pos, vel; float life, maxLife, size; Color col; float grav, drag; bool glow; };
struct Coin     { Vector2 pos, vel; float t; int value; bool alive; };
struct Obj      { ObjType type; float x, y; int tx, ty; int sub; int hp; bool active; float flash; int lastSwing; };
struct Light    { Vector2 p; float r; Color c; };
struct Decor    { Vector2 p; float s; int kind; unsigned seed; };
struct BgShape  { float x, y, w, h, layer; int kind; };

struct RoomRT {
    int W = 0, H = 0;
    std::vector<std::string> t;
    std::map<int, std::pair<int, int>> crack;   // tile index -> (hits, lastSwing)
};

struct World {
    std::set<long long> flags;
    bool bossDefeated = false, boughtHeart = false, boughtBlade = false;
    int respawnRoom = 0; Vector2 respawnPos{ 0, 0 };
    bool hasEcho = false; int echoRoom = 0; Vector2 echoPos{ 0, 0 }; int echoShards = 0;
    std::set<int> visited;
    float playTime = 0; int deaths = 0;
};

// ------------------------------------------------------------------ globals
static Player P;
static RoomRT R;
static World Wd;
static int curRoom = 0;
static const Palette* pal = &PALS[0];
static std::vector<Enemy> enemies;
static std::vector<Proj> projs;
static std::vector<Particle> parts;
static std::vector<Coin> coins;
static std::vector<Obj> objs;
static std::vector<Light> lights;
static std::vector<Decor> decor;
static std::vector<BgShape> bgShapes;
static Camera2D cam;
static Vector2 camMin, camMax;
static Vector2 startPos;

static Scene scene = SC_TITLE;
static float hitstop = 0, shake = 0, slowmo = 0, hurtFlash = 0;
static bool gatesClosed = false, bossStarted = false;
static float roomTitleT = 0, bossTitleT = 0, toastT = 0;
static std::string roomTitle, toastText;
static float fade = 1.0f;
static int transState = 0, transKind = 0, transRoom = 0; static char transDoor = 0; static float transT = 0;
static bool playerDead = false; static float deadT = 0, hazardT = 0;
static std::string msgTitle, msgBody; static float msgT = 0;
static int shopSel = 0, pauseSel = 0;
static float endT = 0, titleT = 0, sceneTime = 0;
static bool quitRequested = false;
static bool dbgNoEnemies = false;
static int dbgBossHp = 0;

static long long flagKey(int room, int tx, int ty, int kind) { return (((long long)room * 1000 + ty) * 1000 + tx) * 10 + kind; }
static bool hasFlag(long long k) { return Wd.flags.count(k) > 0; }

// ------------------------------------------------------------------ tiles
static char tileAt(int tx, int ty) {
    if (ty < 0 || ty >= R.H) return '#';
    if (tx < 0 || tx >= R.W) {
        char c = R.t[ty][tx < 0 ? 0 : R.W - 1];
        return (c >= '0' && c <= '9') ? '.' : '#';
    }
    char c = R.t[ty][tx];
    return (c >= '0' && c <= '9') ? '.' : c;
}
static bool isSolid(char c) { return c == '#' || c == 'x' || c == '%' || (c == 'g' && gatesClosed); }
static bool clingable(char c) { return c == '#' || c == 'x'; }
static int tfloor(float v) { return (int)floorf(v / TS); }

static void moveBody(Vector2& pos, Vector2& vel, float w, float h, float dt, bool useOneWay,
                     bool& onGround, int& wallHit, bool& hitCeil) {
    wallHit = 0; hitCeil = false;
    pos.x += vel.x * dt;
    int y0 = tfloor(pos.y), y1 = tfloor(pos.y + h - 0.01f);
    if (vel.x > 0) {
        int tx = tfloor(pos.x + w - 0.01f);
        for (int y = y0; y <= y1; y++) if (isSolid(tileAt(tx, y))) { pos.x = tx * TS - w; vel.x = 0; wallHit = 1; break; }
    } else if (vel.x < 0) {
        int tx = tfloor(pos.x);
        for (int y = y0; y <= y1; y++) if (isSolid(tileAt(tx, y))) { pos.x = (tx + 1) * TS; vel.x = 0; wallHit = -1; break; }
    }
    float prevBottom = pos.y + h;
    pos.y += vel.y * dt;
    onGround = false;
    int x0 = tfloor(pos.x), x1 = tfloor(pos.x + w - 0.01f);
    if (vel.y >= 0) {
        int ty = tfloor(pos.y + h + (vel.y == 0 ? 0.01f : -0.01f));   // resting bodies still probe the ground
        for (int x = x0; x <= x1; x++) {
            char c = tileAt(x, ty);
            if (isSolid(c) || (c == '=' && useOneWay && prevBottom <= ty * TS + 1.0f)) {
                pos.y = ty * TS - h; vel.y = 0; onGround = true; break;
            }
        }
    } else if (vel.y < 0) {
        int ty = tfloor(pos.y);
        for (int x = x0; x <= x1; x++) if (isSolid(tileAt(x, ty))) { pos.y = (ty + 1) * TS; vel.y = 0; hitCeil = true; break; }
    }
}

// ------------------------------------------------------------------ effects
static void addParticle(Vector2 p, Vector2 v, float life, float size, Color c, float grav = 0, float drag = 2, bool glow = false) {
    if (parts.size() > 2500) return;
    parts.push_back(Particle{ p, v, life, life, size, c, grav, drag, glow });
}
static void burst(Vector2 p, int n, Color c, float speed, float life, float size, float grav = 0, bool glow = false) {
    for (int i = 0; i < n; i++) {
        float a = frand(0, 2 * PI), s = frand(0.3f, 1.0f) * speed;
        addParticle(p, Vector2{ cosf(a) * s, sinf(a) * s }, life * frand(0.6f, 1.2f), size * frand(0.6f, 1.3f), c, grav, 3, glow);
    }
}
static void addShake(float s) { shake = fmaxf(shake, s); }
static void spawnCoins(Vector2 p, int total) {
    while (total > 0) {
        int v = total >= 5 ? 5 : 1;
        total -= v;
        coins.push_back(Coin{ p, Vector2{ frand(-180, 180), frand(-520, -260) }, 0, v, true });
    }
}
static void toast(const std::string& s) { toastText = s; toastT = 2.5f; }

static Vector2 pCenter() { return Vector2{ P.pos.x + P.w / 2, P.pos.y + P.h / 2 }; }
static Rectangle pRect() { return Rectangle{ P.pos.x, P.pos.y, P.w, P.h }; }
static Rectangle eRect(const Enemy& e) { return Rectangle{ e.pos.x, e.pos.y, e.w, e.h }; }

// ------------------------------------------------------------------ room loading
static void addEnemy(EType t, int tx, int ty) {
    Enemy e{};
    e.type = t;
    switch (t) {
        case E_CRAWLER: e.w = 30; e.h = 20; e.hp = 3; break;
        case E_FLYER:   e.w = 26; e.h = 24; e.hp = 3; break;
        case E_SPITTER: e.w = 30; e.h = 30; e.hp = 4; break;
        case E_CHARGER: e.w = 40; e.h = 30; e.hp = 6; break;
        case E_BOSS:    e.w = 70; e.h = 86; e.hp = 36; break;
    }
    e.maxHp = e.hp;
    if (t == E_BOSS && dbgBossHp > 0) e.hp = dbgBossHp;
    e.pos = Vector2{ tx * TS + TS / 2 - e.w / 2, (ty + 1) * TS - e.h };
    if (t == E_FLYER) e.pos.y = ty * TS + TS / 2 - e.h / 2;
    e.home = e.pos;
    e.dir = (hash2(tx, ty) & 1) ? 1 : -1;
    e.t = frand(0, 1.5f);
    enemies.push_back(e);
}

static void buildScenery() {
    decor.clear(); bgShapes.clear();
    rngState = 777u + curRoom * 9973u;
    for (int y = 1; y < R.H; y++)
        for (int x = 0; x < R.W; x++) {
            char c = R.t[y][x];
            unsigned h = hash2(x, y, curRoom);
            if (c == '#' && !isSolid(tileAt(x, y - 1)) && tileAt(x, y - 1) != '^' && tileAt(x, y - 1) != '=') {
                if (h % 9 == 0) decor.push_back(Decor{ Vector2{ x * TS + 6 + (h >> 8) % 20, (float)y * TS }, 0.7f + ((h >> 12) % 10) / 15.0f, 0, h });
                else if (h % 7 == 0) decor.push_back(Decor{ Vector2{ x * TS + (h >> 8) % 28, (float)y * TS }, 1.0f, 2, h });
            }
            if (c == '#' && y + 1 < R.H && !isSolid(tileAt(x, y + 1)) && h % 5 == 0)
                decor.push_back(Decor{ Vector2{ x * TS + 4 + (h >> 8) % 24, (float)(y + 1) * TS }, 12.0f + (h >> 10) % 50, 1, h });
        }
    // parallax background shapes
    float roomW = R.W * TS;
    for (int layer = 0; layer < 2; layer++) {
        float f = layer == 0 ? 0.25f : 0.5f;
        float x0 = camMin.x * f - SW, x1 = camMax.x * f + SW;
        float step = layer == 0 ? 90.0f : 140.0f;
        for (float x = x0; x < x1; x += step * frand(0.6f, 1.4f)) {
            int k = (int)(frand() * 3.0f);
            BgShape s;
            s.layer = f; s.x = x; s.kind = k;
            if (k == 0) { s.w = frand(30, 90); s.h = frand(120, 320); s.y = -SH * 0.75f; }
            else if (k == 1) { s.w = frand(40, 110); s.h = frand(150, 380); s.y = SH * 0.75f; }
            else { s.w = frand(14, 30); s.h = frand(80, 220); s.y = SH * 0.6f; }
            bgShapes.push_back(s);
        }
    }
    (void)roomW;
}

static void loadRoom(int idx) {
    curRoom = idx;
    const RoomDef& d = ROOM_DEFS[idx];
    {
        // derive the working palette: misty, brighter backgrounds and darker foreground rock
        static Palette cur;
        auto sc = [](Color c, float k) { return Color{ (unsigned char)clampf(c.r * k, 0, 255), (unsigned char)clampf(c.g * k, 0, 255), (unsigned char)clampf(c.b * k, 0, 255), 255 }; };
        cur = PALS[d.palette];
        cur.bgTop = sc(cur.bgTop, 1.7f); cur.bgBot = sc(cur.bgBot, 1.9f);
        cur.farC = sc(cur.farC, 1.55f); cur.midC = sc(cur.midC, 1.25f);
        cur.rock = sc(cur.rock, 0.55f); cur.edge = sc(cur.edge, 1.25f);
        cur.ambient = sc(cur.ambient, 1.55f);
        pal = &cur;
    }
    R = RoomRT();
    R.H = (int)d.map.size();
    for (auto& row : d.map) R.W = std::max(R.W, (int)row.size());
    R.t = d.map;
    for (auto& row : R.t) while ((int)row.size() < R.W) row += '#';
    enemies.clear(); projs.clear(); coins.clear(); objs.clear(); parts.clear();
    gatesClosed = false; bossStarted = false;

    for (int y = 0; y < R.H; y++)
        for (int x = 0; x < R.W; x++) {
            char& c = R.t[y][x];
            float bx = x * TS + TS / 2, by = (y + 1) * TS;
            auto obj = [&](ObjType t, int sub, int hp) { objs.push_back(Obj{ t, bx, by, x, y, sub, hp, true, 0, -1 }); };
            switch (c) {
                case 'P': startPos = Vector2{ bx - P.w / 2, by - P.h }; c = '.'; break;
                case 'S': obj(O_SHRINE, 0, 0); c = '.'; break;
                case 'L': obj(O_LORE, idx, 0); c = '.'; break;
                case 'V': obj(O_VENDOR, 0, 0); c = '.'; break;
                case 'E': obj(O_LANTERN, 0, 0); c = '.'; break;
                case 'o': if (!hasFlag(flagKey(idx, x, y, 1))) obj(O_ROCK, 0, 4); c = '.'; break;
                case 'D': if (!P.hasDash) obj(O_PICKUP, PK_DASH, 0); c = '.'; break;
                case 'W': if (!P.hasWall) obj(O_PICKUP, PK_WALL, 0); c = '.'; break;
                case 'H': if (!hasFlag(flagKey(idx, x, y, 2))) obj(O_PICKUP, PK_HEART, 0); c = '.'; break;
                case 'c': addEnemy(E_CRAWLER, x, y); c = '.'; break;
                case 'f': addEnemy(E_FLYER, x, y); c = '.'; break;
                case 's': addEnemy(E_SPITTER, x, y); c = '.'; break;
                case 'h': addEnemy(E_CHARGER, x, y); c = '.'; break;
                case 'B':
                    if (!Wd.bossDefeated) addEnemy(E_BOSS, x, y);
                    else if (!P.hasDouble) objs.push_back(Obj{ O_PICKUP, bx - 8 * TS, by - TS, x, y, PK_DOUBLE, 0, true, 0, -1 });
                    c = '.'; break;
                case 'x': if (hasFlag(flagKey(idx, x, y, 3))) c = '.'; break;
                default: break;
            }
        }
    if (dbgNoEnemies) enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return e.type != E_BOSS; }), enemies.end());
    float vw = SW / ZOOM, vh = SH / ZOOM;
    camMin = Vector2{ vw / 2, vh / 2 };
    camMax = Vector2{ R.W * TS - vw / 2, R.H * TS - vh / 2 };
    if (camMax.x < camMin.x) camMin.x = camMax.x = R.W * TS / 2;
    if (camMax.y < camMin.y) camMin.y = camMax.y = R.H * TS / 2;
    buildScenery();
    if (!Wd.visited.count(idx)) { Wd.visited.insert(idx); roomTitle = d.name; roomTitleT = 4.0f; }
}

static void snapCamera() {
    cam.target = Vector2{ clampf(P.pos.x + P.w / 2, camMin.x, camMax.x), clampf(P.pos.y, camMin.y, camMax.y) };
}

static void newGame() {
    P = Player();
    Wd = World();
    loadRoom(0);
    P.pos = startPos; P.safePos = startPos;
    Wd.respawnRoom = 0; Wd.respawnPos = startPos;
    snapCamera();
    playerDead = false; hazardT = 0; deadT = 0;
    transState = 2; transT = 0; fade = 1;
    scene = SC_PLAY;
}

// ------------------------------------------------------------------ combat helpers
static Rectangle attackBox() {
    Vector2 c = pCenter();
    if (P.atkDir == 1) return Rectangle{ c.x - 34, c.y - 68, 68, 58 };
    if (P.atkDir == 2) return Rectangle{ c.x - 34, c.y + 2, 68, 64 };
    return Rectangle{ P.facing > 0 ? c.x : c.x - 64, c.y - 30, 64, 54 };
}

static void hurtPlayer(int dmg, float srcX);
static void bossDie(Enemy& e);

static Color enemyColor(EType t) {
    switch (t) {
        case E_CRAWLER: return Color{ 120, 90, 160, 255 };
        case E_FLYER:   return Color{ 170, 150, 210, 255 };
        case E_SPITTER: return Color{ 140, 190, 80, 255 };
        case E_CHARGER: return Color{ 180, 90, 70, 255 };
        default:        return Color{ 140, 200, 100, 255 };
    }
}

static void killEnemy(Enemy& e) {
    e.alive = false;
    Vector2 c{ e.pos.x + e.w / 2, e.pos.y + e.h / 2 };
    burst(c, 26, enemyColor(e.type), 320, 0.7f, 4, 600);
    burst(c, 12, Color{ 255, 240, 220, 255 }, 200, 0.4f, 3, 0, true);
    int drop = e.type == E_CRAWLER ? 3 : e.type == E_FLYER ? 4 : e.type == E_SPITTER ? 5 : e.type == E_CHARGER ? 8 : 0;
    spawnCoins(c, drop);
    play(sfx.brk, 0.1f, 0.6f);
    if (e.type == E_BOSS) bossDie(e);
}

static void damageEnemy(Enemy& e, int dmg, Vector2 kdir, bool fromBlade) {
    if (!e.alive) return;
    if (e.type == E_BOSS && e.state <= 1) return;   // invulnerable during intro
    e.hp -= dmg; e.flash = 0.12f;
    hitstop = fmaxf(hitstop, 0.05f);
    if (fromBlade) P.ember = fminf(EMBER_MAX, P.ember + 11);
    Vector2 c{ e.pos.x + e.w / 2, e.pos.y + e.h / 2 };
    burst(c, 10, Color{ 240, 245, 255, 255 }, 380, 0.25f, 3, 0, true);
    burst(c, 6, enemyColor(e.type), 260, 0.5f, 3, 500);
    if (e.type != E_BOSS && e.type != E_SPITTER) {
        e.knock = 0.18f;
        if (e.type == E_FLYER) e.vel = Vector2Scale(kdir, 320);
        else { e.vel.x = kdir.x * 280; if (kdir.y < -0.5f) e.vel.y = -250; }
    }
    play(sfx.hit, 0.12f, 0.8f);
    addShake(0.12f);
    if (e.hp <= 0) killEnemy(e);
}

static void spawnProj(PType t, Vector2 p, Vector2 v, bool friendly, int dmg, float r, float life, float delay = 0) {
    Proj pr; pr.type = t; pr.pos = p; pr.vel = v; pr.friendly = friendly; pr.dmg = dmg; pr.r = r; pr.life = life; pr.delay = delay;
    projs.push_back(pr);
}

static void breakWallGroup(int sx, int sy) {
    std::vector<std::pair<int, int>> stack{ { sx, sy } };
    while (!stack.empty()) {
        auto [x, y] = stack.back(); stack.pop_back();
        if (x < 0 || y < 0 || x >= R.W || y >= R.H || R.t[y][x] != 'x') continue;
        R.t[y][x] = '.';
        Wd.flags.insert(flagKey(curRoom, x, y, 3));
        burst(Vector2{ x * TS + TS / 2, y * TS + TS / 2 }, 14, pal->edge, 300, 0.9f, 5, 900);
        stack.push_back({ x + 1, y }); stack.push_back({ x - 1, y }); stack.push_back({ x, y + 1 }); stack.push_back({ x, y - 1 });
    }
    play(sfx.brk); addShake(0.35f);
}

static void hitRock(Obj& o, bool viaBlade) {
    o.hp--; o.flash = 0.12f;
    spawnCoins(Vector2{ o.x, o.y - 20 }, 4 + (viaBlade ? 1 : 0));
    burst(Vector2{ o.x, o.y - 16 }, 8, Color{ 140, 230, 220, 255 }, 240, 0.5f, 3, 700, true);
    play(sfx.clang, 0.1f);
    if (o.hp <= 0) { o.active = false; Wd.flags.insert(flagKey(curRoom, o.tx, o.ty, 1)); play(sfx.brk, 0.1f, 0.6f); }
}

static void doPogo() {
    P.vel.y = -560; P.jumpCut = false; P.canDash = true; P.airJumps = P.hasDouble ? 1 : 0; P.pogoDone = true; P.dashT = 0;
}

static void playerAttackHits() {
    if (P.atkT <= 0.1f) return;     // active window is the first 0.1s of the 0.2s swing
    Rectangle hb = attackBox();
    bool hit = false, pogo = false, recoil = false;
    Vector2 kdir = P.atkDir == 1 ? Vector2{ 0, -1 } : P.atkDir == 2 ? Vector2{ 0, 1 } : Vector2{ (float)P.facing, 0 };
    for (auto& e : enemies) {
        if (!e.alive || e.lastSwing == P.swing) continue;
        if (CheckCollisionRecs(hb, eRect(e))) {
            e.lastSwing = P.swing;
            damageEnemy(e, P.dmg, kdir, true);
            hit = recoil = true; if (P.atkDir == 2) pogo = true;
        }
    }
    for (auto& o : objs) {
        if (o.type != O_ROCK || !o.active || o.lastSwing == P.swing) continue;
        if (CheckCollisionRecs(hb, Rectangle{ o.x - 14, o.y - 30, 28, 30 })) {
            o.lastSwing = P.swing; hitRock(o, true); hit = recoil = true; if (P.atkDir == 2) pogo = true;
        }
    }
    bool clang = false;
    for (int y = tfloor(hb.y); y <= tfloor(hb.y + hb.height); y++)
        for (int x = tfloor(hb.x); x <= tfloor(hb.x + hb.width); x++) {
            char c = tileAt(x, y);
            if (c == 'x') {
                int key = y * R.W + x;
                auto& cr = R.crack[key];
                if (cr.second == P.swing) continue;
                cr.second = P.swing; cr.first++;
                burst(Vector2{ x * TS + TS / 2, y * TS + TS / 2 }, 6, pal->edge, 220, 0.5f, 4, 800);
                play(sfx.clang, 0.15f, 0.8f); addShake(0.1f);
                hit = true;
                if (cr.first >= 3) breakWallGroup(x, y);
            } else if (c == '^' && P.atkDir == 2) {
                pogo = true; clang = true;
            }
        }
    if (clang && !P.pogoDone) { play(sfx.clang, 0.1f); burst(Vector2{ hb.x + hb.width / 2, hb.y + hb.height - 10 }, 6, WHITE, 200, 0.2f, 2, 0, true); }
    (void)hit;
    if (recoil && P.atkDir == 0) { P.recoilT = 0.08f; P.recoilDir = -P.facing; }
    if (pogo && !P.pogoDone) doPogo();
}

static void castBolt() {
    P.ember -= EMBER_COST;
    Vector2 c = pCenter();
    spawnProj(P_BOLT, Vector2{ c.x + P.facing * 14, c.y - 2 }, Vector2{ P.facing * 820.0f, 0 }, true, 3, 14, 1.3f);
    P.recoilT = 0.1f; P.recoilDir = -P.facing;
    play(sfx.bolt, 0.05f);
    burst(Vector2{ c.x + P.facing * 18, c.y }, 14, Color{ 255, 170, 80, 255 }, 260, 0.35f, 4, 0, true);
}

// ------------------------------------------------------------------ player
static bool canCling(int dir) {
    float x = dir > 0 ? P.pos.x + P.w + 2 : P.pos.x - 2;
    int tx = tfloor(x);
    return clingable(tileAt(tx, tfloor(P.pos.y + 6))) && clingable(tileAt(tx, tfloor(P.pos.y + P.h - 6)));
}
static bool standingOnOneWay() {
    int ty = tfloor(P.pos.y + P.h + 1);
    bool any = false;
    for (int x = tfloor(P.pos.x); x <= tfloor(P.pos.x + P.w - 0.01f); x++) {
        char c = tileAt(x, ty);
        if (isSolid(c)) return false;
        if (c == '=') any = true;
    }
    return any;
}

static void playerDie() {
    playerDead = true; deadT = 0;
    Vector2 c = pCenter();
    burst(c, 40, Color{ 255, 190, 110, 255 }, 380, 1.2f, 4, 0, true);
    burst(c, 30, Color{ 30, 26, 40, 255 }, 300, 1.0f, 5, 400);
    play(sfx.death);
    addShake(0.6f);
    // leave an echo holding the shards
    Wd.hasEcho = P.shards > 0;
    Wd.echoRoom = curRoom;
    Vector2 ep = hazardT > 0 ? P.safePos : P.pos;
    Wd.echoPos = Vector2{ ep.x + P.w / 2, ep.y + P.h / 2 - 10 };
    Wd.echoShards = P.shards;
    P.shards = 0;
    Wd.deaths++;
}

static void hurtPlayer(int dmg, float srcX) {
    if (P.invuln > 0 || playerDead || hazardT > 0) return;
    P.hp -= dmg;
    P.invuln = 1.3f; P.knockT = 0.16f;
    P.vel = Vector2{ (P.pos.x + P.w / 2 < srcX ? -1.0f : 1.0f) * 300, -420 };
    P.dashT = 0; P.focusing = false; P.healProg = 0; P.focusDown = false;
    hitstop = fmaxf(hitstop, 0.14f);
    addShake(0.45f);
    hurtFlash = 0.5f;
    play(sfx.hurt);
    burst(pCenter(), 18, Color{ 20, 16, 28, 255 }, 340, 0.6f, 4, 300);
    if (P.hp <= 0) { P.hp = 0; playerDie(); }
}

static void hazardHit() {
    if (hazardT > 0 || playerDead) return;
    P.hp -= 1;
    hurtFlash = 0.5f; addShake(0.4f); play(sfx.hurt);
    burst(pCenter(), 18, Color{ 20, 16, 28, 255 }, 300, 0.6f, 4, 300);
    if (P.hp <= 0) { P.hp = 0; hazardT = 0.01f; playerDie(); hazardT = 0; return; }
    hazardT = 0.55f;
    P.vel = Vector2{ 0, 0 };
    P.dashT = 0; P.focusing = false;
}

static void updatePlayer(float dt, const Input& in) {
    Player& p = P;
    p.anim += dt;
    p.invuln = fmaxf(0, p.invuln - dt);
    p.atkCd -= dt; p.atkT -= dt; p.dashCd -= dt; p.wallLock -= dt; p.recoilT -= dt; p.knockT -= dt;
    p.coyote -= dt; p.jumpBuf -= dt; p.dropT -= dt;
    p.squash += (1 - p.squash) * fminf(1, dt * 12);

    int mx = (in.right ? 1 : 0) - (in.left ? 1 : 0);
    if (in.jumpP) p.jumpBuf = 0.13f;

    // ---- focus (hold) / ember bolt (tap)
    if (in.focusP) { p.focusDown = true; p.focusHold = 0; }
    if (p.focusDown) {
        if (in.focusH) {
            p.focusHold += dt;
            bool canFocus = p.onGround && p.ember >= EMBER_COST && p.hp < p.maxHp && p.dashT <= 0 && p.knockT <= 0;
            if (p.focusHold > 0.22f && canFocus) p.focusing = true;
            else if (!canFocus) { p.focusing = false; p.healProg = 0; }
            if (p.focusing) {
                p.healProg += dt;
                Vector2 c = pCenter();
                float a = frand(0, 2 * PI);
                Vector2 from{ c.x + cosf(a) * 46, c.y + sinf(a) * 46 };
                addParticle(from, Vector2Scale(Vector2Subtract(c, from), 2.6f), 0.35f, 2.5f, Color{ 255, 220, 160, 255 }, 0, 0, true);
                if (p.healProg >= 0.9f) {
                    p.hp++; p.ember -= EMBER_COST; p.healProg = 0;
                    burst(c, 24, Color{ 255, 230, 170, 255 }, 260, 0.6f, 3, 0, true);
                    play(sfx.heal);
                }
            }
        } else {
            if (p.focusHold < 0.22f && p.ember >= EMBER_COST && p.knockT <= 0 && p.dashT <= 0) castBolt();
            p.focusDown = false; p.focusing = false; p.healProg = 0;
        }
    }
    if (p.focusing) { mx = 0; p.jumpBuf = 0; }

    // ---- drop through one-way platforms
    if (in.down && p.jumpBuf > 0 && p.onGround && standingOnOneWay()) { p.dropT = 0.22f; p.jumpBuf = 0; p.onGround = false; }

    // ---- jumping
    if (p.onGround) { p.coyote = 0.1f; p.airJumps = p.hasDouble ? 1 : 0; p.canDash = true; }
    if (p.jumpBuf > 0 && p.knockT <= 0) {
        bool touchL = canCling(-1), touchR = canCling(1);
        if (p.coyote > 0) {
            p.vel.y = -JUMP_VEL; p.coyote = 0; p.jumpBuf = 0; p.jumpCut = true; p.squash = 1.25f; p.dashT = 0;
            play(sfx.jump, 0.08f);
            for (int i = 0; i < 6; i++) addParticle(Vector2{ p.pos.x + p.w / 2, p.pos.y + p.h }, Vector2{ frand(-90, 90), frand(-60, -10) }, 0.35f, 3, alpha(pal->edge, 0.8f), 0, 4);
        } else if (p.hasWall && !p.onGround && (p.wallSlide || touchL || touchR)) {
            int wd = p.wallSlide ? p.wallDir : (touchR ? 1 : -1);
            p.vel.y = -JUMP_VEL * 0.95f; p.vel.x = -wd * 250.0f; p.wallLock = 0.09f; p.facing = -wd;
            p.jumpBuf = 0; p.jumpCut = true; p.wallSlide = false; p.dashT = 0; p.squash = 1.2f;
            play(sfx.jump, 0.08f);
            for (int i = 0; i < 6; i++) addParticle(Vector2{ wd > 0 ? p.pos.x + p.w : p.pos.x, p.pos.y + p.h / 2 }, Vector2{ -wd * frand(20, 120), frand(-80, 80) }, 0.35f, 3, alpha(pal->moss, 0.9f), 0, 4);
        } else if (p.airJumps > 0) {
            p.airJumps--; p.vel.y = -DJUMP_VEL; p.jumpBuf = 0; p.jumpCut = true; p.dashT = 0; p.squash = 1.25f;
            play(sfx.jump, 0.05f, 1.0f);
            Vector2 c = pCenter();
            for (int i = 0; i < 16; i++) {
                float side = i % 2 ? 1.0f : -1.0f;
                addParticle(Vector2{ c.x + side * 6, c.y }, Vector2{ side * frand(80, 220), frand(40, 200) }, 0.45f, 3, Color{ 255, 230, 180, 255 }, 0, 4, true);
            }
        }
    }

    // ---- dash
    if (in.dashP && p.hasDash && p.canDash && p.dashCd <= 0 && !p.focusing && p.knockT <= 0) {
        p.dashDir = p.wallSlide ? -p.wallDir : (mx != 0 ? mx : p.facing);
        p.facing = p.dashDir; p.dashT = DASH_TIME; p.dashCd = DASH_CD;
        if (!p.onGround) p.canDash = false;
        p.wallSlide = false;
        play(sfx.dash, 0.05f);
    }

    if (p.dashT > 0) {
        p.dashT -= dt;
        p.vel.x = p.dashDir * DASH_SPEED; p.vel.y = 0;
        addParticle(Vector2{ p.pos.x + p.w / 2 + frand(-6, 6), p.pos.y + frand(4, p.h - 4) }, Vector2{ -p.dashDir * frand(40, 160), frand(-20, 20) }, 0.35f, 4, Color{ 30, 26, 44, 220 }, 0, 3);
        addParticle(Vector2{ p.pos.x + p.w / 2, p.pos.y + frand(4, p.h - 4) }, Vector2{ -p.dashDir * frand(60, 200), 0 }, 0.25f, 2, Color{ 200, 230, 255, 255 }, 0, 3, true);
        if (p.dashT <= 0) p.vel.x = p.dashDir * RUN_SPEED;
    } else {
        if (p.knockT > 0 || p.wallLock > 0) { /* keep momentum */ }
        else {
            float target = mx * RUN_SPEED;
            p.vel.x = approach(p.vel.x, target, (p.onGround ? 3400.0f : 3800.0f) * dt);
            if (p.recoilT > 0) p.vel.x = p.recoilDir * 240.0f;
        }
        if (mx != 0 && p.atkT <= 0.05f && p.knockT <= 0 && p.wallLock <= 0) p.facing = mx;
        p.vel.y += GRAVITY * dt;
        if (!in.jumpH && p.vel.y < 0 && p.jumpCut) { p.vel.y *= 0.45f; p.jumpCut = false; }
        if (p.vel.y >= 0) p.jumpCut = false;
        p.wallSlide = false;
        if (p.hasWall && !p.onGround && p.vel.y > 0 && mx != 0 && p.wallLock <= 0 && canCling(mx)) {
            p.wallSlide = true; p.wallDir = mx; p.facing = -mx;
            if (p.vel.y > 120) p.vel.y = 120;
            p.canDash = true; p.airJumps = p.hasDouble ? 1 : 0;
            if (frand() < 0.3f) addParticle(Vector2{ mx > 0 ? p.pos.x + p.w : p.pos.x, p.pos.y + p.h - 4 }, Vector2{ -mx * 20.0f, -30 }, 0.3f, 2, alpha(pal->moss, 0.8f), 0, 2);
        }
        if (p.vel.y > MAX_FALL) p.vel.y = MAX_FALL;
    }

    // ---- attack
    if (in.atkP && p.atkCd <= 0 && !p.focusing && p.knockT <= 0) {
        if (in.up) p.atkDir = 1;
        else if (in.down && !p.onGround) p.atkDir = 2;
        else p.atkDir = 0;
        if (p.wallSlide && p.atkDir == 0) p.facing = -p.wallDir;
        p.atkT = 0.2f; p.atkCd = 0.34f; p.swing++; p.pogoDone = false;
        play(sfx.slash, 0.15f);
    }

    // ---- integrate
    bool wasGround = p.onGround;
    float fallSpeed = p.vel.y;
    int wallHit = 0; bool ceil = false;
    for (int s = 0; s < 2; s++) moveBody(p.pos, p.vel, p.w, p.h, dt / 2, p.dropT <= 0, p.onGround, wallHit, ceil);
    if (p.onGround && !wasGround) {
        p.squash = 0.78f;
        if (fallSpeed > 500) {
            play(sfx.land, 0.1f);
            for (int i = 0; i < 8; i++) addParticle(Vector2{ p.pos.x + p.w / 2, p.pos.y + p.h }, Vector2{ frand(-140, 140), frand(-70, -10) }, 0.4f, 3, alpha(pal->edge, 0.8f), 0, 4);
        }
    }
    if (p.onGround && fabsf(p.vel.x) > 10) p.runPhase += dt * 14;

    playerAttackHits();

    // ---- spikes
    for (int y = tfloor(p.pos.y); y <= tfloor(p.pos.y + p.h - 0.01f); y++)
        for (int x = tfloor(p.pos.x + 3); x <= tfloor(p.pos.x + p.w - 3); x++)
            if (tileAt(x, y) == '^' && CheckCollisionRecs(Rectangle{ p.pos.x + 3, p.pos.y, p.w - 6, p.h }, Rectangle{ x * TS + 2, y * TS + 14, TS - 4, TS - 14 }))
                hazardHit();

    // ---- remember a safe spot for hazard respawn
    if (p.onGround && hazardT <= 0) {
        bool safe = true;
        int fy = tfloor(p.pos.y + p.h + 1);
        for (int x = tfloor(p.pos.x) - 1; x <= tfloor(p.pos.x + p.w) + 1; x++) {
            char below = tileAt(x, fy), at = tileAt(x, fy - 1);
            if (below == '^' || at == '^' || (!isSolid(below) && below != '=')) safe = false;
        }
        if (safe) p.safePos = p.pos;
    }
}

// ------------------------------------------------------------------ enemies
static bool groundAhead(const Enemy& e) {
    float fx = e.dir > 0 ? e.pos.x + e.w + 2 : e.pos.x - 2;
    int tx = tfloor(fx);
    char feet = tileAt(tx, tfloor(e.pos.y + e.h + 2));
    char body = tileAt(tx, tfloor(e.pos.y + e.h - 4));
    return !isSolid(body) && (isSolid(feet) || feet == '=') && body != '^';
}

static void bossSpawnRocks(int n) {
    for (int i = 0; i < n; i++) {
        float x = frand(5 * TS, (R.W - 5) * TS);
        if (i == 0) x = clampf(P.pos.x + P.w / 2, 5 * TS, (R.W - 5) * TS);
        spawnProj(P_ROCK, Vector2{ x, 3 * TS + 14 }, Vector2{ 0, 0 }, false, 1, 15, 4.0f, 0.7f + i * 0.18f);
    }
}

static void updateBoss(Enemy& e, float dt) {
    Vector2 pc = pCenter();
    float ecx = e.pos.x + e.w / 2;
    float dx = pc.x - ecx;
    bool phase2 = e.hp <= e.maxHp / 2;
    float sm = phase2 ? 1.3f : 1.0f;
    e.t += dt;
    auto go = [&](int s) { e.state = s; e.t = 0; };
    switch (e.state) {
        case 0: // dormant until the player walks in
            if (P.pos.x > 7 * TS && !playerDead) {
                bossStarted = true; gatesClosed = true; bossTitleT = 4.0f;
                go(1); play(sfx.roar); addShake(0.8f);
            }
            break;
        case 1: if (e.t > 1.6f) go(2); if (e.t < 1.2f) addShake(0.25f); break;
        case 2: // idle -> choose
            e.vel.x = approach(e.vel.x, 0, 2000 * dt);
            e.dir = dx > 0 ? 1 : -1;
            if (e.t > 0.55f / sm) {
                float r = frand();
                if (fabsf(dx) < 140) go(r < 0.65f ? 10 : 4);
                else if (r < 0.42f) go(4);
                else if (r < 0.84f) go(7);
                else go(3);
            }
            break;
        case 3: // walk
            e.dir = dx > 0 ? 1 : -1;
            e.vel.x = e.dir * 150 * sm;
            if (fabsf(dx) < 120) go(10);
            else if (e.t > 1.0f) go(2);
            break;
        case 4: // leap crouch
            e.vel.x = 0;
            if (e.t > 0.42f / sm) {
                e.vel.y = -980;
                float air = 2 * 980 / GRAVITY;
                e.vel.x = clampf(dx / air, -540, 540);
                go(5);
            }
            break;
        case 5: // airborne
            if (e.onGround && e.t > 0.1f) {
                e.vel.x = 0;
                addShake(0.55f); play(sfx.slam);
                float gy = e.pos.y + e.h;
                spawnProj(P_WAVE, Vector2{ e.pos.x - 6, gy }, Vector2{ -420 * sm, 0 }, false, 1, 14, 3.0f);
                spawnProj(P_WAVE, Vector2{ e.pos.x + e.w + 6, gy }, Vector2{ 420 * sm, 0 }, false, 1, 14, 3.0f);
                for (int i = 0; i < 20; i++) addParticle(Vector2{ ecx + frand(-40, 40), gy }, Vector2{ frand(-260, 260), frand(-260, -40) }, 0.7f, 5, pal->edge, 900, 2);
                if (phase2) bossSpawnRocks(4);
                go(6);
            }
            break;
        case 6: if (e.t > 0.5f / sm) go(2); break;
        case 7: // charge windup
            e.dir = dx > 0 ? 1 : -1; e.vel.x = 0;
            if (frand() < 0.5f) addParticle(Vector2{ ecx - e.dir * 30, e.pos.y + e.h }, Vector2{ -e.dir * frand(60, 200), frand(-120, -20) }, 0.4f, 3, pal->edge, 600, 1);
            if (e.t > 0.6f / sm) go(8);
            break;
        case 8: // charging
            e.vel.x = e.dir * 560 * sm;
            if (frand() < 0.6f) addParticle(Vector2{ ecx, e.pos.y + e.h }, Vector2{ -e.dir * frand(100, 300), frand(-160, -30) }, 0.5f, 4, pal->edge, 800, 1);
            if (e.wallHit != 0 || e.t > 2.2f) {
                e.vel.x = -e.dir * 200; e.vel.y = -300;
                addShake(0.6f); play(sfx.slam);
                if (phase2) bossSpawnRocks(5);
                go(9);
            }
            break;
        case 9: e.vel.x = approach(e.vel.x, 0, 900 * dt); if (e.t > 1.0f / sm) go(2); break;
        case 10: // swipe windup
            e.dir = dx > 0 ? 1 : -1; e.vel.x = 0;
            if (e.t > 0.42f / sm) { go(11); play(sfx.slash, 0.05f, 1.0f); }
            break;
        case 11: { // swipe active
            Rectangle sw{ e.dir > 0 ? e.pos.x + e.w - 10 : e.pos.x - 100, e.pos.y + 10, 110, 70 };
            if (e.t < 0.16f && CheckCollisionRecs(sw, pRect())) hurtPlayer(1, ecx);
            if (e.t > 0.45f / sm) go(2);
            break;
        }
    }
    if (e.state >= 1) {
        e.vel.y += GRAVITY * dt;
        if (e.vel.y > MAX_FALL * 1.4f) e.vel.y = MAX_FALL * 1.4f;
        bool ceil = false;
        moveBody(e.pos, e.vel, e.w, e.h, dt, true, e.onGround, e.wallHit, ceil);
    }
}

static void bossDie(Enemy& e) {
    Wd.bossDefeated = true;
    gatesClosed = false;
    slowmo = 1.2f;
    addShake(1.0f);
    play(sfx.roar, 0, 0.8f);
    Vector2 c{ e.pos.x + e.w / 2, e.pos.y + e.h / 2 };
    burst(c, 80, Color{ 190, 240, 120, 255 }, 520, 1.6f, 5, 0, true);
    burst(c, 60, Color{ 60, 72, 50, 255 }, 420, 1.4f, 6, 700);
    spawnCoins(c, 90);
    for (auto& p : projs) if (!p.friendly) { p.alive = false; burst(p.pos, 6, pal->edge, 120, 0.4f, 3, 300); }
    objs.push_back(Obj{ O_PICKUP, R.W * TS / 2, 16 * TS + TS, R.W / 2, 16, PK_DOUBLE, 0, true, 0, -1 });
    toast("The Mosswarden falls. Its light returns to you.");
}

static void updateEnemies(float dt) {
    Vector2 pc = pCenter();
    for (auto& e : enemies) {
        if (!e.alive) continue;
        e.flash = fmaxf(0, e.flash - dt);
        e.anim += dt;
        float ecx = e.pos.x + e.w / 2, ecy = e.pos.y + e.h / 2;
        float dx = pc.x - ecx, dy = pc.y - ecy, dist = sqrtf(dx * dx + dy * dy);
        bool ceil = false;
        switch (e.type) {
            case E_CRAWLER: {
                if (e.knock > 0) { e.knock -= dt; e.vel.x = approach(e.vel.x, 0, 1400 * dt); }
                else e.vel.x = e.dir * 55.0f;
                e.vel.y = fminf(e.vel.y + GRAVITY * dt, MAX_FALL);
                moveBody(e.pos, e.vel, e.w, e.h, dt, true, e.onGround, e.wallHit, ceil);
                if (e.knock <= 0 && e.onGround && !groundAhead(e)) e.dir = -e.dir;
                break;
            }
            case E_FLYER: {
                if (e.knock > 0) { e.knock -= dt; e.vel = Vector2Scale(e.vel, 1 - 4 * dt); }
                else if (dist < 380 || e.state == 1) {
                    e.state = 1;
                    if (dist > 1) e.vel = Vector2Add(e.vel, Vector2Scale(Vector2{ dx / dist, dy / dist }, 520 * dt));
                    float sp = Vector2Length(e.vel);
                    if (sp > 165) e.vel = Vector2Scale(e.vel, 165 / sp);
                    if (dist > 700) e.state = 0;
                } else {
                    e.vel.x = (e.home.x - e.pos.x) * 1.2f;
                    e.vel.y = (e.home.y - e.pos.y) * 1.2f + sinf(e.anim * 2.4f) * 40;
                }
                e.dir = dx > 0 ? 1 : -1;
                bool og; moveBody(e.pos, e.vel, e.w, e.h, dt, false, og, e.wallHit, ceil);
                break;
            }
            case E_SPITTER: {
                e.t += dt;
                e.dir = dx > 0 ? 1 : -1;
                if (e.state == 0 && e.t > 2.2f && dist < 560) { e.state = 1; e.t = 0; }
                if (e.state == 1 && e.t > 0.45f) {
                    float T = 0.9f;
                    Vector2 mouth{ ecx, e.pos.y + 4 };
                    float vx = clampf((pc.x - mouth.x) / T, -420, 420);
                    float vy = (pc.y - mouth.y) / T - 0.5f * 900 * T;
                    spawnProj(P_GLOB, mouth, Vector2{ vx, vy }, false, 1, 8, 3.0f);
                    play(sfx.bolt, 0.2f, 0.35f);
                    e.state = 0; e.t = 0;
                }
                e.vel.x = 0; e.vel.y = fminf(e.vel.y + GRAVITY * dt, MAX_FALL);
                moveBody(e.pos, e.vel, e.w, e.h, dt, true, e.onGround, e.wallHit, ceil);
                break;
            }
            case E_CHARGER: {
                e.t += dt;
                if (e.knock > 0) { e.knock -= dt; e.vel.x = approach(e.vel.x, 0, 1400 * dt); }
                else if (e.state == 0) {
                    e.vel.x = e.dir * 50.0f;
                    if (e.onGround && !groundAhead(e)) e.dir = -e.dir;
                    if (fabsf(dy) < 60 && fabsf(dx) < 380 && !playerDead) { e.state = 1; e.t = 0; e.dir = dx > 0 ? 1 : -1; }
                } else if (e.state == 1) {
                    e.vel.x = 0;
                    if (e.t > 0.45f) { e.state = 2; e.t = 0; }
                } else if (e.state == 2) {
                    e.vel.x = e.dir * 400.0f;
                    if (frand() < 0.5f) addParticle(Vector2{ ecx, e.pos.y + e.h }, Vector2{ -e.dir * frand(60, 200), frand(-100, -20) }, 0.4f, 3, pal->edge, 600, 1);
                    if (e.wallHit != 0 || !groundAhead(e) || e.t > 1.5f) { e.state = 3; e.t = 0; e.vel.x = 0; }
                } else if (e.state == 3) {
                    e.vel.x = 0;
                    if (e.t > 0.7f) { e.state = 0; e.t = 0; }
                }
                e.vel.y = fminf(e.vel.y + GRAVITY * dt, MAX_FALL);
                moveBody(e.pos, e.vel, e.w, e.h, dt, true, e.onGround, e.wallHit, ceil);
                break;
            }
            case E_BOSS: updateBoss(e, dt); break;
        }
        // contact damage
        if (e.alive && !playerDead && !(e.type == E_BOSS && e.state == 0)) {
            Rectangle r = eRect(e);
            r.x += 4; r.y += 4; r.width -= 8; r.height -= 6;
            if (CheckCollisionRecs(r, pRect())) hurtPlayer(1, ecx);
        }
    }
}

// ------------------------------------------------------------------ projectiles, coins, particles
static void updateProjs(float dt) {
    for (auto& p : projs) {
        if (!p.alive) continue;
        if (p.delay > 0) {
            p.delay -= dt;
            if (frand() < 0.4f) addParticle(Vector2{ p.pos.x + frand(-14, 14), p.pos.y - 10 }, Vector2{ 0, frand(40, 120) }, 0.5f, 2.5f, pal->edge, 300, 0);
            continue;
        }
        p.life -= dt;
        if (p.life <= 0) { p.alive = false; continue; }
        switch (p.type) {
            case P_GLOB: p.vel.y += 900 * dt; break;
            case P_ROCK: p.vel.y = fminf(p.vel.y + 1400 * dt, 900); break;
            default: break;
        }
        p.pos = Vector2Add(p.pos, Vector2Scale(p.vel, dt));
        if (p.type == P_WAVE) {
            float ahead = p.pos.x + sgn(p.vel.x) * 12;
            if (isSolid(tileAt(tfloor(ahead), tfloor(p.pos.y - 10))) || !isSolid(tileAt(tfloor(p.pos.x), tfloor(p.pos.y + 4)))) { p.alive = false; continue; }
            if (frand() < 0.5f) addParticle(Vector2{ p.pos.x, p.pos.y }, Vector2{ frand(-40, 40), frand(-200, -60) }, 0.4f, 3, Color{ 190, 240, 140, 255 }, 400, 1, true);
            if (!playerDead && CheckCollisionRecs(Rectangle{ p.pos.x - 12, p.pos.y - 36, 24, 36 }, pRect())) hurtPlayer(1, p.pos.x - p.vel.x);
            continue;
        }
        if (p.type == P_BOLT && frand() < 0.9f)
            addParticle(p.pos, Vector2{ -p.vel.x * 0.1f + frand(-30, 30), frand(-40, 40) }, 0.3f, 4, Color{ 255, 150, 60, 255 }, 0, 3, true);
        if (isSolid(tileAt(tfloor(p.pos.x), tfloor(p.pos.y)))) {
            p.alive = false;
            Color c = p.type == P_BOLT ? Color{ 255, 170, 80, 255 } : p.type == P_GLOB ? Color{ 150, 200, 80, 255 } : pal->edge;
            burst(p.pos, 12, c, 220, 0.5f, 3, p.type == P_BOLT ? 0 : 700, p.type == P_BOLT);
            if (p.type == P_ROCK) { play(sfx.clang, 0.2f, 0.5f); addShake(0.12f); }
            if (p.type == P_BOLT) {
                int tx = tfloor(p.pos.x), ty = tfloor(p.pos.y);
                if (tileAt(tx, ty) == 'x') breakWallGroup(tx, ty);
            }
            continue;
        }
        if (p.friendly) {
            for (int i = 0; i < (int)enemies.size(); i++) {
                Enemy& e = enemies[i];
                if (!e.alive || std::find(p.hitList.begin(), p.hitList.end(), i) != p.hitList.end()) continue;
                if (CheckCollisionCircleRec(p.pos, p.r, eRect(e))) {
                    p.hitList.push_back(i);
                    damageEnemy(e, p.dmg, Vector2{ sgn(p.vel.x), 0 }, false);
                }
            }
            for (auto& o : objs)
                if (o.type == O_ROCK && o.active && CheckCollisionCircleRec(p.pos, p.r, Rectangle{ o.x - 14, o.y - 30, 28, 30 })) { hitRock(o, false); p.alive = false; }
        } else if (!playerDead && CheckCollisionCircleRec(p.pos, p.r * 0.8f, pRect())) {
            hurtPlayer(p.dmg, p.pos.x - p.vel.x * 0.01f);
            p.alive = false;
            burst(p.pos, 10, Color{ 150, 200, 80, 255 }, 200, 0.4f, 3, 600);
        }
    }
    projs.erase(std::remove_if(projs.begin(), projs.end(), [](const Proj& p) { return !p.alive; }), projs.end());
}

static void updateCoins(float dt) {
    Vector2 pc = pCenter();
    for (auto& c : coins) {
        c.t += dt;
        Vector2 d = Vector2Subtract(pc, c.pos);
        float dist = Vector2Length(d);
        if (c.t > 0.35f && dist < 110 && !playerDead) {
            c.vel = Vector2Add(c.vel, Vector2Scale(d, 18 * dt));
            c.pos = Vector2Add(c.pos, Vector2Scale(c.vel, dt));
        } else {
            c.vel.y += 1500 * dt;
            c.vel.x = approach(c.vel.x, 0, 120 * dt);
            Vector2 pos{ c.pos.x - 4, c.pos.y - 4 };
            bool og; int wh; bool ce;
            float vy = c.vel.y;
            moveBody(pos, c.vel, 8, 8, dt, true, og, wh, ce);
            if (og && vy > 150) c.vel.y = -vy * 0.4f;
            if (wh) c.vel.x = -c.vel.x * 0.5f;
            c.pos = Vector2{ pos.x + 4, pos.y + 4 };
        }
        if (c.t > 0.25f && dist < 24 && !playerDead) {
            c.alive = false; P.shards += c.value;
            play(sfx.shard, 0.15f);
            burst(c.pos, 4, Color{ 160, 240, 230, 255 }, 120, 0.25f, 2, 0, true);
        }
        if (c.t > 40) c.alive = false;
    }
    coins.erase(std::remove_if(coins.begin(), coins.end(), [](const Coin& c) { return !c.alive; }), coins.end());
}

static void updateParticles(float dt) {
    for (auto& p : parts) {
        p.life -= dt;
        p.vel.y += p.grav * dt;
        p.vel = Vector2Scale(p.vel, fmaxf(0, 1 - p.drag * dt));
        p.pos = Vector2Add(p.pos, Vector2Scale(p.vel, dt));
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
}

// ------------------------------------------------------------------ objects / interaction
static Obj* nearbyInteractable() {
    Vector2 pc = pCenter();
    for (auto& o : objs) {
        if (!o.active) continue;
        if (o.type != O_SHRINE && o.type != O_LORE && o.type != O_VENDOR) continue;
        if (fabsf(pc.x - o.x) < 34 && fabsf((P.pos.y + P.h) - o.y) < 40) return &o;
    }
    return nullptr;
}

static void showMessage(const std::string& title, const std::string& body) {
    msgTitle = title; msgBody = body; msgT = 0; scene = SC_MSG;
}

static void updateObjects(float dt, const Input& in) {
    Vector2 pc = pCenter();
    for (auto& o : objs) {
        o.flash = fmaxf(0, o.flash - dt);
        if (!o.active) continue;
        if (o.type == O_PICKUP && CheckCollisionCircleRec(Vector2{ o.x, o.y - 26 }, 18, pRect())) {
            o.active = false;
            play(sfx.pickup);
            burst(Vector2{ o.x, o.y - 26 }, 50, Color{ 255, 240, 200, 255 }, 400, 1.0f, 4, 0, true);
            addShake(0.3f);
            switch (o.sub) {
                case PK_DASH: P.hasDash = true;
                    showMessage("GUST CLOAK", "Press  C,  K  or  SHIFT  to dash.\n\nDash in mid-air to cross chasms too wide to leap."); break;
                case PK_WALL: P.hasWall = true;
                    showMessage("MOSS GRIP", "Hold toward a wall while falling to cling and slide.\n\nJump while clinging to leap away and climb higher."); break;
                case PK_DOUBLE: P.hasDouble = true;
                    showMessage("MOTH WINGS", "Press jump again while airborne\nto take flight a second time."); break;
                case PK_HEART: P.maxHp++; P.hp = P.maxHp; Wd.flags.insert(flagKey(curRoom, o.tx, o.ty, 2));
                    showMessage("HEART EMBER", "Your light grows stronger.\n\nMaximum health increased."); break;
            }
        }
        if (o.type == O_LANTERN && CheckCollisionRecs(Rectangle{ o.x - 30, o.y - 90, 60, 90 }, pRect()) && scene == SC_PLAY) {
            scene = SC_ENDING; endT = 0; play(sfx.pickup); play(sfx.heal);
        }
    }
    // echo of a previous death
    if (Wd.hasEcho && Wd.echoRoom == curRoom && !playerDead && Vector2Distance(pc, Wd.echoPos) < 36) {
        P.shards += Wd.echoShards; Wd.hasEcho = false;
        burst(Wd.echoPos, 40, Color{ 180, 140, 255, 255 }, 320, 1.0f, 4, 0, true);
        play(sfx.pickup); toast("You reclaim your lost shards.");
    }
    // interaction
    Obj* o = nearbyInteractable();
    if (o && in.upP && P.onGround && P.atkT <= 0 && scene == SC_PLAY) {
        if (o->type == O_SHRINE) {
            P.hp = P.maxHp;
            Wd.respawnRoom = curRoom;
            Wd.respawnPos = Vector2{ o->x - P.w / 2, o->y - P.h };
            burst(Vector2{ o->x, o->y - 30 }, 30, Color{ 255, 210, 140, 255 }, 200, 1.0f, 3, -100, true);
            play(sfx.heal);
            toast("You rest by the shrine. Your light is restored.");
        } else if (o->type == O_LORE) {
            play(sfx.shard, 0, 0.6f);
            showMessage("ANCIENT TABLET", LORE[o->sub]);
        } else if (o->type == O_VENDOR) {
            scene = SC_SHOP; shopSel = 0;
        }
    }
}

// ------------------------------------------------------------------ transitions
static bool findDoorTarget(char d, int& room) {
    for (int i = 0; i < (int)ROOM_DEFS.size(); i++) {
        if (i == curRoom) continue;
        for (auto& row : ROOM_DEFS[i].map) if (row.find(d) != std::string::npos) { room = i; return true; }
    }
    return false;
}

static void enterViaDoor(int room, char d) {
    loadRoom(room);
    int col = -1, bottom = -1;
    for (int y = 0; y < R.H; y++) {
        if (R.t[y][0] == d) { col = 0; bottom = y; }
        if (R.t[y][R.W - 1] == d) { col = R.W - 1; bottom = y; }
    }
    if (col < 0) { P.pos = startPos; }
    else {
        P.pos.x = col == 0 ? TS + 2 : (R.W - 1) * TS - P.w - 2;
        P.pos.y = (bottom + 1) * TS - P.h;
        P.vel.x = (col == 0 ? 1 : -1) * RUN_SPEED * 0.6f;
        P.facing = col == 0 ? 1 : -1;
    }
    P.vel.y = 0; P.dashT = 0; P.safePos = P.pos; P.onGround = true;
    snapCamera();
}

static void checkRoomExit() {
    if (transState != 0 || playerDead) return;
    float cx = P.pos.x + P.w / 2;
    if (cx >= 0 && cx <= R.W * TS) return;
    int col = cx < 0 ? 0 : R.W - 1;
    int row = (int)clampf((float)tfloor(P.pos.y + P.h - 1), 0, (float)R.H - 1);
    char d = 0; int best = 9999;
    for (int y = 0; y < R.H; y++) {
        char c = R.t[y][col];
        if (c >= '0' && c <= '9' && abs(y - row) < best) { best = abs(y - row); d = c; }
    }
    int room;
    if (d && findDoorTarget(d, room)) { transState = 1; transT = 0; transKind = 0; transRoom = room; transDoor = d; }
}

static void respawnAfterDeath() {
    loadRoom(Wd.respawnRoom);
    Player keep = P;
    P = Player();
    P.maxHp = keep.maxHp; P.hp = P.maxHp; P.dmg = keep.dmg;
    P.hasDash = keep.hasDash; P.hasWall = keep.hasWall; P.hasDouble = keep.hasDouble;
    P.shards = keep.shards;
    P.pos = Wd.respawnPos; P.safePos = P.pos;
    playerDead = false; hazardT = 0;
    snapCamera();
}

static void updateTransition(float dt) {
    if (transState == 1) {
        transT += dt; fade = fminf(1, transT / 0.18f);
        if (transT >= 0.18f) {
            if (transKind == 0) enterViaDoor(transRoom, transDoor);
            else if (transKind == 1) respawnAfterDeath();
            transState = 2; transT = 0;
        }
    } else if (transState == 2) {
        transT += dt; fade = 1 - fminf(1, transT / 0.35f);
        if (transT >= 0.35f) { transState = 0; fade = 0; }
    }
}

// ------------------------------------------------------------------ main update
static void updatePlay(float rawDt, const Input& in) {
    Wd.playTime += rawDt;
    roomTitleT -= rawDt; bossTitleT -= rawDt; toastT -= rawDt; hurtFlash -= rawDt;
    shake = fmaxf(0, shake - rawDt * 1.8f);
    updateTransition(rawDt);
    if (in.pauseP) { scene = SC_PAUSE; pauseSel = 0; return; }
    if (hitstop > 0) { hitstop -= rawDt; return; }
    float dt = rawDt;
    if (slowmo > 0) { slowmo -= rawDt; dt *= 0.35f; }
    if (transState == 1) return;

    if (playerDead) {
        deadT += rawDt;
        updateParticles(dt); updateProjs(dt);
        if (deadT > 1.6f && transState == 0) { transState = 1; transT = 0; transKind = 1; }
        return;
    }
    if (hazardT > 0) {
        hazardT -= rawDt;
        fade = hazardT > 0.3f ? (0.55f - hazardT) / 0.25f : hazardT / 0.3f;
        if (hazardT <= 0.3f && hazardT + rawDt > 0.3f) { P.pos = P.safePos; P.vel = Vector2{ 0, 0 }; P.invuln = 1.0f; snapCamera(); }
        if (hazardT <= 0) { hazardT = 0; fade = 0; }
        updateParticles(dt);
        return;
    }
    updatePlayer(dt, in);
    updateEnemies(dt);
    updateProjs(dt);
    updateCoins(dt);
    updateObjects(dt, in);
    updateParticles(dt);
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return !e.alive; }), enemies.end());
    checkRoomExit();

    // camera
    Vector2 desired{ P.pos.x + P.w / 2 + P.facing * 50, P.pos.y + P.h / 2 - 30 };
    if (in.up && P.onGround && fabsf(P.vel.x) < 5) desired.y -= 120;
    if (in.down && P.onGround && fabsf(P.vel.x) < 5) desired.y += 120;
    float k = 1 - expf(-6 * rawDt);
    cam.target.x += (desired.x - cam.target.x) * k;
    cam.target.y += (desired.y - cam.target.y) * k;
    cam.target.x = clampf(cam.target.x, camMin.x, camMax.x);
    cam.target.y = clampf(cam.target.y, camMin.y, camMax.y);

    // ambient motes
    if (frand() < 0.25f) {
        float vx = cam.target.x + frand(-SW / 2, SW / 2) / ZOOM, vy = cam.target.y + frand(-SH / 2, SH / 2) / ZOOM;
        addParticle(Vector2{ vx, vy }, Vector2{ frand(-10, 10), frand(-18, -4) }, frand(2, 4), frand(1, 2.2f), alpha(pal->glow, 0.6f), 0, 0, true);
    }
}

// =====================================================================================
//                                       DRAWING
// =====================================================================================
static void addLight(Vector2 p, float r, Color c) { lights.push_back(Light{ p, r, c }); }
static Color flashed(Color c, float f) { return f > 0 ? lerpC(c, WHITE, 0.85f) : c; }

static void drawBackground() {
    DrawRectangleGradientV(0, 0, SW, SH, pal->bgTop, pal->bgBot);
    float midY = R.H * TS / 2;
    for (auto& s : bgShapes) {
        float sx = s.x - cam.target.x * s.layer + SW / 2;
        float sy = s.y - (cam.target.y - midY) * s.layer + SH / 2;
        if (sx < -200 || sx > SW + 200) continue;
        Color c = s.layer < 0.3f ? pal->farC : pal->midC;
        if (s.kind == 0) {
            tri(Vector2{ sx - s.w / 2, sy - 400 }, Vector2{ sx + s.w / 2, sy - 400 }, Vector2{ sx, sy + s.h }, c);
            DrawRectangle((int)(sx - s.w / 2), (int)(sy - 800), (int)s.w, 400, c);
        } else if (s.kind == 1) {
            DrawRectangle((int)(sx - s.w / 2), (int)(sy - s.h), (int)s.w, (int)s.h + 600, c);
            DrawEllipse((int)sx, (int)(sy - s.h), s.w / 2, s.w / 3, c);
        } else {
            DrawRectangle((int)(sx - 3), (int)(sy - s.h), 6, (int)s.h + 600, c);
            DrawEllipse((int)sx, (int)(sy - s.h), s.w * 1.4f, s.w * 0.6f, c);
            for (int i = -1; i <= 1; i++) DrawCircle((int)(sx + i * s.w * 0.7f), (int)(sy - s.h + s.w * 0.3f), 2, alpha(pal->glow, 0.35f));
        }
    }
}

static void drawRockTile(int x, int y, char c) {
    float px = x * TS, py = y * TS;
    Color base = pal->rock;
    if (c == 'x') {
        base = lerpC(pal->rock, pal->edge, 0.35f);
        auto it = R.crack.find(y * R.W + x);
        int hits = it != R.crack.end() ? it->second.first : 0;
        DrawRectangle((int)px, (int)py, (int)TS, (int)TS, base);
        DrawLineEx(Vector2{ px + 6, py + 4 }, Vector2{ px + 16, py + 18 }, 2, alpha(pal->rock, 0.9f));
        DrawLineEx(Vector2{ px + 16, py + 18 }, Vector2{ px + 12, py + 30 }, 2, alpha(pal->rock, 0.9f));
        DrawLineEx(Vector2{ px + 16, py + 18 }, Vector2{ px + 28, py + 22 }, 2, alpha(pal->rock, 0.9f));
        for (int i = 0; i < hits; i++) DrawLineEx(Vector2{ px + 4 + i * 8.0f, py + 2 }, Vector2{ px + 10 + i * 6.0f, py + 28 }, 2, BLACK);
        return;
    }
    DrawRectangle((int)px, (int)py, (int)TS, (int)TS, base);
    unsigned h = hash2(x, y, 3);
    if (h % 3 == 0) DrawRectangle((int)(px + h % 24), (int)(py + (h >> 5) % 24), 5, 3, alpha(pal->edge, 0.18f));
    if (h % 5 == 0) DrawRectangle((int)(px + (h >> 9) % 26), (int)(py + (h >> 13) % 26), 3, 3, Color{ 0, 0, 0, 50 });
    bool up = !isSolid(tileAt(x, y - 1)), dn = !isSolid(tileAt(x, y + 1));
    bool lf = !isSolid(tileAt(x - 1, y)), rt = !isSolid(tileAt(x + 1, y));
    if (lf) DrawRectangle((int)px, (int)py, 3, (int)TS, alpha(pal->edge, 0.55f));
    if (rt) DrawRectangle((int)(px + TS - 3), (int)py, 3, (int)TS, alpha(pal->edge, 0.55f));
    if (dn) DrawRectangle((int)px, (int)(py + TS - 3), (int)TS, 3, Color{ 0, 0, 0, 90 });
    if (up) {
        DrawRectangle((int)px, (int)py, (int)TS, 5, pal->edge);
        DrawRectangle((int)px, (int)py, (int)TS, 2, lerpC(pal->edge, WHITE, 0.25f));
        for (int i = 0; i < 5; i++) {
            unsigned g = hash2(x * 7 + i, y, 11);
            float gx = px + 2 + (g % 28), gh = 3 + (g >> 8) % 7;
            float sway = sinf((float)GetTime() * 1.5f + gx * 0.05f) * 1.5f;
            DrawLineEx(Vector2{ gx, py + 1 }, Vector2{ gx + sway, py - gh }, 1.5f, pal->moss);
        }
    }
}

static void drawTiles() {
    float vw = SW / ZOOM / 2 + TS, vh = SH / ZOOM / 2 + TS;
    int x0 = tfloor(cam.target.x - vw), x1 = tfloor(cam.target.x + vw);
    int y0 = tfloor(cam.target.y - vh), y1 = tfloor(cam.target.y + vh);
    float t = (float)GetTime();
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            char c = tileAt(x, y);
            float px = x * TS, py = y * TS;
            switch (c) {
                case '#': case 'x': drawRockTile(x, y, c); break;
                case '%': {
                    DrawRectangle((int)px, (int)py, (int)TS, (int)TS, Color{ 58, 66, 104, 255 });
                    unsigned h = hash2(x, y, 5);
                    tri(Vector2{ px + (h % 12), py + TS }, Vector2{ px + 10 + (h % 12), py + TS }, Vector2{ px + 6 + (h % 14), py + 4 + (h >> 4) % 10 }, Color{ 110, 130, 190, 255 });
                    DrawRectangleLines((int)px, (int)py, (int)TS, (int)TS, Color{ 84, 96, 150, 120 });
                    if (h % 6 == 0) addLight(Vector2{ px + 16, py + 16 }, 50, Color{ 40, 50, 90, 255 });
                    break;
                }
                case '=': {
                    DrawRectangle((int)px, (int)py, (int)TS, 8, lerpC(pal->edge, pal->rock, 0.3f));
                    DrawRectangle((int)px, (int)py, (int)TS, 2, lerpC(pal->edge, WHITE, 0.2f));
                    if ((x + y) % 2 == 0) DrawRectangle((int)px + 12, (int)py + 8, 4, 10, alpha(pal->rock, 0.9f));
                    break;
                }
                case '^': {
                    Color sc{ 200, 190, 178, 255 };
                    for (int i = 0; i < 4; i++) tri(Vector2{ px + i * 8.0f, py + TS }, Vector2{ px + i * 8.0f + 8, py + TS }, Vector2{ px + i * 8.0f + 4, py + 12 }, sc);
                    break;
                }
                case 'g': {
                    if (gatesClosed) {
                        DrawRectangle((int)px + 6, (int)py, (int)TS - 12, (int)TS, Color{ 40, 56, 34, 255 });
                        for (int i = 0; i < 3; i++) {
                            float yy = py + i * 11 + fmodf(t * 8, 11);
                            tri(Vector2{ px + 6, yy }, Vector2{ px - 2, yy + 4 }, Vector2{ px + 6, yy + 8 }, Color{ 120, 160, 80, 255 });
                            tri(Vector2{ px + TS - 6, yy }, Vector2{ px + TS + 2, yy + 4 }, Vector2{ px + TS - 6, yy + 8 }, Color{ 120, 160, 80, 255 });
                        }
                        addLight(Vector2{ px + 16, py + 16 }, 60, Color{ 50, 80, 30, 255 });
                    }
                    break;
                }
                default: break;
            }
        }
}

static void drawDecor() {
    float t = (float)GetTime();
    for (auto& d : decor) {
        if (fabsf(d.p.x - cam.target.x) > SW / ZOOM / 2 + 60 || fabsf(d.p.y - cam.target.y) > SH / ZOOM / 2 + 80) continue;
        if (d.kind == 0) { // glowing mushroom
            float s = d.s;
            DrawRectangle((int)(d.p.x - 1.5f * s), (int)(d.p.y - 10 * s), (int)(3 * s), (int)(10 * s), alpha(pal->edge, 0.9f));
            DrawEllipse((int)d.p.x, (int)(d.p.y - 10 * s), 7 * s, 4 * s, pal->moss);
            DrawCircle((int)d.p.x, (int)(d.p.y - 11 * s), 1.6f * s, alpha(pal->glow, 0.9f));
            addLight(Vector2{ d.p.x, d.p.y - 10 * s }, 70 * s, alpha(pal->glow, 0.45f + 0.1f * sinf(t * 2 + d.seed)));
        } else if (d.kind == 1) { // hanging vine
            float sway = sinf(t * 1.2f + d.seed) * 3;
            Vector2 a = d.p, b{ d.p.x + sway, d.p.y + d.s };
            DrawLineEx(a, b, 2, alpha(pal->moss, 0.8f));
            if (d.seed % 3 == 0) { DrawCircleV(b, 2.5f, pal->glow); addLight(b, 40, alpha(pal->glow, 0.5f)); }
        } else { // tuft
            for (int i = 0; i < 4; i++) {
                float a = -PI / 2 + (i - 1.5f) * 0.35f + sinf(t * 1.6f + d.seed + i) * 0.08f;
                DrawLineEx(d.p, Vector2{ d.p.x + cosf(a) * 12, d.p.y + sinf(a) * 12 }, 2, alpha(pal->moss, 0.85f));
            }
        }
    }
}

static void drawObjects() {
    float t = (float)GetTime();
    Obj* near = nearbyInteractable();
    for (auto& o : objs) {
        if (!o.active) continue;
        switch (o.type) {
            case O_SHRINE: {
                DrawRectangle((int)o.x - 30, (int)o.y - 10, 60, 10, Color{ 70, 64, 74, 255 });
                DrawRectangle((int)o.x - 24, (int)o.y - 22, 48, 12, Color{ 88, 80, 92, 255 });
                DrawRectangle((int)o.x - 26, (int)o.y - 24, 52, 3, Color{ 130, 120, 130, 255 });
                DrawRectangle((int)o.x - 4, (int)o.y - 44, 8, 22, Color{ 70, 64, 74, 255 });
                DrawEllipse((int)o.x, (int)o.y - 46, 13, 5, Color{ 100, 92, 104, 255 });
                float fl = sinf(t * 9) * 2 + sinf(t * 13) * 1.5f;
                DrawEllipse((int)o.x, (int)(o.y - 54 - fl * 0.3f), 6, 10 + fl, Color{ 255, 170, 80, 255 });
                DrawEllipse((int)o.x, (int)(o.y - 52), 3, 6, Color{ 255, 240, 200, 255 });
                addLight(Vector2{ o.x, o.y - 52 }, 260 + fl * 6, Color{ 255, 170, 100, 255 });
                break;
            }
            case O_LORE: {
                DrawRectangleRounded(Rectangle{ o.x - 16, o.y - 52, 32, 52 }, 0.4f, 6, Color{ 62, 60, 76, 255 });
                DrawRectangleRoundedLinesEx(Rectangle{ o.x - 16, o.y - 52, 32, 52 }, 0.4f, 6, 2, Color{ 96, 94, 116, 255 });
                float g = 0.6f + 0.4f * sinf(t * 2);
                for (int i = 0; i < 4; i++) DrawRectangle((int)o.x - 9 + (i % 2) * 4, (int)o.y - 42 + i * 8, 14 - (i % 2) * 6, 2, alpha(pal->glow, g));
                addLight(Vector2{ o.x, o.y - 30 }, 90, alpha(pal->glow, 0.6f * g));
                break;
            }
            case O_VENDOR: {
                // Oro the lamplighter: hunched, wide-hatted, carrying a lamp on a pole
                float bob = sinf(t * 1.5f) * 1.5f;
                DrawEllipse((int)o.x, (int)(o.y - 18), 20, 18 + bob, Color{ 74, 52, 44, 255 });
                DrawEllipse((int)o.x - 2, (int)(o.y - 30 + bob), 14, 10, Color{ 92, 66, 54, 255 });
                DrawEllipse((int)o.x - 6, (int)(o.y - 38 + bob), 22, 5, Color{ 40, 30, 28, 255 });
                tri(Vector2{ o.x - 18, o.y - 40 + bob }, Vector2{ o.x + 6, o.y - 40 + bob }, Vector2{ o.x - 8, o.y - 58 + bob }, Color{ 40, 30, 28, 255 });
                DrawCircle((int)o.x - 10, (int)(o.y - 30 + bob), 2, Color{ 255, 220, 150, 255 });
                DrawCircle((int)o.x - 3, (int)(o.y - 30 + bob), 2, Color{ 255, 220, 150, 255 });
                DrawLineEx(Vector2{ o.x + 16, o.y }, Vector2{ o.x + 20, o.y - 70 }, 3, Color{ 90, 70, 50, 255 });
                DrawLineEx(Vector2{ o.x + 20, o.y - 70 }, Vector2{ o.x + 34, o.y - 70 }, 3, Color{ 90, 70, 50, 255 });
                float sw = sinf(t * 2) * 3;
                DrawRectangle((int)(o.x + 30 + sw), (int)(o.y - 66), 10, 14, Color{ 60, 50, 40, 255 });
                DrawRectangle((int)(o.x + 32 + sw), (int)(o.y - 64), 6, 10, Color{ 255, 210, 130, 255 });
                addLight(Vector2{ o.x + 35 + sw, o.y - 59 }, 240, Color{ 255, 190, 110, 255 });
                break;
            }
            case O_ROCK: {
                Color cc = flashed(Color{ 90, 170, 170, 255 }, o.flash);
                float s = 0.6f + 0.1f * o.hp;
                tri(Vector2{ o.x - 14 * s, o.y }, Vector2{ o.x - 2, o.y }, Vector2{ o.x - 8 * s, o.y - 26 * s }, cc);
                tri(Vector2{ o.x - 6, o.y }, Vector2{ o.x + 8, o.y }, Vector2{ o.x + 1, o.y - 34 * s }, lerpC(cc, WHITE, 0.25f));
                tri(Vector2{ o.x + 4, o.y }, Vector2{ o.x + 16 * s, o.y }, Vector2{ o.x + 11 * s, o.y - 20 * s }, cc);
                addLight(Vector2{ o.x, o.y - 14 }, 80, Color{ 60, 140, 140, 255 });
                break;
            }
            case O_PICKUP: {
                Color c = o.sub == PK_DASH ? Color{ 140, 220, 255, 255 } : o.sub == PK_WALL ? Color{ 140, 255, 160, 255 }
                        : o.sub == PK_DOUBLE ? Color{ 255, 220, 140, 255 } : Color{ 255, 130, 110, 255 };
                float b = sinf(t * 3) * 4;
                Vector2 c0{ o.x, o.y - 26 + b };
                DrawCircleV(c0, 12, alpha(c, 0.35f));
                DrawCircleV(c0, 7, c);
                DrawCircleV(c0, 3, WHITE);
                DrawRing(c0, 16, 18, t * 90, t * 90 + 240, 24, alpha(c, 0.8f));
                addLight(c0, 200, c);
                break;
            }
            case O_LANTERN: {
                bool lit = scene == SC_ENDING;
                DrawRectangle((int)o.x - 26, (int)o.y - 12, 52, 12, Color{ 90, 80, 70, 255 });
                DrawRectangle((int)o.x - 18, (int)o.y - 90, 36, 78, Color{ 60, 52, 46, 255 });
                DrawRectangle((int)o.x - 13, (int)o.y - 84, 26, 66, lit ? Color{ 255, 230, 170, 255 } : Color{ 110, 70, 40, 255 });
                tri(Vector2{ o.x - 26, o.y - 90 }, Vector2{ o.x + 26, o.y - 90 }, Vector2{ o.x, o.y - 120 }, Color{ 70, 60, 52, 255 });
                float pulse = 0.5f + 0.5f * sinf(t * 2);
                DrawCircle((int)o.x, (int)o.y - 50, 6 + pulse * 2, Color{ 255, 170, 90, 255 });
                addLight(Vector2{ o.x, o.y - 50 }, lit ? 900 : 180 + pulse * 30, Color{ 255, 180, 110, 255 });
                break;
            }
        }
        if (&o == near) {
            const char* label = o.type == O_SHRINE ? "UP  Rest" : o.type == O_LORE ? "UP  Read" : "UP  Trade";
            float a = 0.7f + 0.3f * sinf(t * 4);
            textC(label, o.x, o.y - (o.type == O_VENDOR ? 100 : 84), 10, alpha(Color{ 240, 230, 210, 255 }, a), 2);
        }
    }
    // echo
    if (Wd.hasEcho && Wd.echoRoom == curRoom) {
        Vector2 e = Wd.echoPos; e.y += sinf(t * 2) * 5;
        for (int i = 0; i < 3; i++) DrawCircle((int)(e.x + sinf(t * 3 + i * 2) * 4), (int)(e.y + 6 + i * 4), 10 - i * 2, Color{ 40, 20, 60, 200 });
        DrawCircle((int)e.x, (int)e.y - 8, 10, Color{ 30, 16, 46, 230 });
        DrawCircle((int)e.x - 3, (int)e.y - 9, 2, Color{ 200, 160, 255, 255 });
        DrawCircle((int)e.x + 3, (int)e.y - 9, 2, Color{ 200, 160, 255, 255 });
        addLight(e, 160, Color{ 130, 90, 200, 255 });
        if (frand() < 0.3f) addParticle(Vector2{ e.x + frand(-8, 8), e.y + 10 }, Vector2{ 0, -30 }, 0.8f, 2, Color{ 160, 120, 255, 255 }, 0, 0, true);
    }
}

static void drawCoins() {
    for (auto& c : coins) {
        float s = c.value >= 5 ? 6.0f : 4.0f;
        float spin = fabsf(sinf(c.t * 6 + c.pos.x));
        quad(Vector2{ c.pos.x, c.pos.y - s }, Vector2{ c.pos.x + s * spin + 1, c.pos.y }, Vector2{ c.pos.x, c.pos.y + s }, Vector2{ c.pos.x - s * spin - 1, c.pos.y }, Color{ 150, 240, 225, 255 });
        addLight(c.pos, 26, Color{ 60, 120, 110, 255 });
    }
}

static void drawEnemy(const Enemy& e) {
    float t = e.anim;
    float bx = e.pos.x + e.w / 2, by = e.pos.y + e.h;
    float d = (float)e.dir;
    Color dark{ 30, 22, 38, 255 };
    switch (e.type) {
        case E_CRAWLER: {
            Color shell = flashed(Color{ 96, 72, 134, 255 }, e.flash);
            for (int i = -1; i <= 1; i++) {
                float lx = bx + i * 8;
                DrawLineEx(Vector2{ lx, by - 6 }, Vector2{ lx + sinf(t * 14 + i * 2) * 4, by }, 2, dark);
            }
            DrawEllipse((int)bx, (int)by - 9, 15, 10, shell);
            DrawEllipse((int)bx, (int)by - 12, 11, 6, flashed(Color{ 130, 100, 170, 255 }, e.flash));
            DrawLineEx(Vector2{ bx - 6, by - 17 }, Vector2{ bx - 8, by - 4 }, 1.5f, alpha(dark, 0.6f));
            DrawLineEx(Vector2{ bx + 4, by - 18 }, Vector2{ bx + 5, by - 4 }, 1.5f, alpha(dark, 0.6f));
            DrawCircle((int)(bx + d * 13), (int)by - 6, 6, dark);
            DrawCircle((int)(bx + d * 16), (int)by - 7, 2, Color{ 255, 150, 90, 255 });
            addLight(Vector2{ bx + d * 16, by - 7 }, 40, Color{ 160, 70, 40, 255 });
            break;
        }
        case E_FLYER: {
            float cx = bx, cy = e.pos.y + e.h / 2;
            float flap = sinf(t * 24);
            Color wing = alpha(Color{ 190, 180, 230, 255 }, 0.55f);
            DrawEllipse((int)(cx - 11), (int)(cy - 6), 11, 4 + 4 * fabsf(flap), wing);
            DrawEllipse((int)(cx + 11), (int)(cy - 6), 11, 4 + 4 * fabsf(flap), wing);
            DrawEllipse((int)cx, (int)cy + 2, 8, 11, flashed(Color{ 56, 44, 78, 255 }, e.flash));
            DrawCircle((int)cx, (int)cy - 7, 7, flashed(Color{ 76, 64, 104, 255 }, e.flash));
            DrawCircle((int)(cx + d * 3 - 2), (int)cy - 7, 2, Color{ 255, 110, 110, 255 });
            DrawCircle((int)(cx + d * 3 + 2), (int)cy - 7, 2, Color{ 255, 110, 110, 255 });
            addLight(Vector2{ cx, cy - 7 }, 50, Color{ 150, 60, 70, 255 });
            break;
        }
        case E_SPITTER: {
            float sw = e.state == 1 ? 1 + 0.3f * sinf(clampf(e.t / 0.45f, 0, 1) * PI) : 1 + 0.04f * sinf(t * 3);
            DrawEllipse((int)bx - 9, (int)by - 4, 10, 4, Color{ 60, 100, 50, 255 });
            DrawEllipse((int)bx + 9, (int)by - 4, 10, 4, Color{ 60, 100, 50, 255 });
            DrawRectangle((int)bx - 3, (int)by - 16, 6, 16, Color{ 70, 100, 56, 255 });
            Color head = flashed(Color{ 120, 160, 72, 255 }, e.flash);
            DrawCircle((int)bx, (int)(by - 20), 12 * sw, head);
            for (int i = 0; i < 4; i++) {
                float a = i * 1.6f + 0.4f;
                DrawCircle((int)(bx + cosf(a) * 7 * sw), (int)(by - 20 + sinf(a) * 7 * sw), 1.8f, Color{ 210, 255, 140, 255 });
            }
            DrawCircle((int)(bx + d * 5), (int)(by - 24), 4 * sw, Color{ 34, 24, 20, 255 });
            addLight(Vector2{ bx, by - 20 }, 70 * sw, Color{ 90, 140, 40, 255 });
            break;
        }
        case E_CHARGER: {
            bool hot = e.state == 1 || e.state == 2;
            for (int i = -1; i <= 1; i++) DrawLineEx(Vector2{ bx + i * 10, by - 8 }, Vector2{ bx + i * 10 + sinf(t * (hot ? 30 : 10) + i) * 4, by }, 3, dark);
            DrawEllipse((int)bx, (int)by - 15, 21, 13, flashed(Color{ 112, 58, 48, 255 }, e.flash));
            DrawEllipse((int)(bx - d * 4), (int)by - 19, 15, 8, flashed(Color{ 146, 80, 62, 255 }, e.flash));
            tri(Vector2{ bx + d * 14, by - 20 }, Vector2{ bx + d * 34, by - 30 }, Vector2{ bx + d * 18, by - 10 }, Color{ 226, 206, 176, 255 });
            Color eye = hot ? Color{ 255, 80, 60, 255 } : Color{ 255, 170, 110, 255 };
            DrawCircle((int)(bx + d * 12), (int)by - 14, hot ? 3 : 2, eye);
            addLight(Vector2{ bx + d * 12, by - 14 }, hot ? 90 : 40, Color{ 170, 60, 40, 255 });
            if (e.state == 3) for (int i = 0; i < 3; i++) DrawCircle((int)(bx + cosf(t * 6 + i * 2.1f) * 12), (int)(by - 34 + sinf(t * 6 + i * 2.1f) * 3), 2, Color{ 255, 240, 180, 255 });
            break;
        }
        case E_BOSS: {
            float crouch = e.state == 4 ? 0.82f : e.state == 6 ? 0.9f : 1.0f;
            bool phase2 = e.hp <= e.maxHp / 2;
            Color armor = flashed(Color{ 72, 86, 60, 255 }, e.flash);
            Color armorL = flashed(Color{ 98, 116, 80, 255 }, e.flash);
            float step = (e.state == 3 || e.state == 8) ? sinf(t * (e.state == 8 ? 26 : 10)) * 5 : 0;
            // legs
            DrawRectangle((int)(bx - 24 + step), (int)(by - 26), 16, 26, Color{ 44, 52, 38, 255 });
            DrawRectangle((int)(bx + 8 - step), (int)(by - 26), 16, 26, Color{ 44, 52, 38, 255 });
            float top = by - 26 - 54 * crouch;
            // torso
            DrawRectangleRounded(Rectangle{ bx - 36, top, 72, 56 * crouch }, 0.5f, 8, armor);
            DrawRectangleRounded(Rectangle{ bx - 30, top + 6, 60, 18 }, 0.6f, 8, armorL);
            for (int i = 0; i < 7; i++) {
                float mx = bx - 30 + i * 10, len = 10 + (hash2(i, 9) % 14) + sinf(t * 2 + i) * 2;
                DrawLineEx(Vector2{ mx, top + 40 * crouch }, Vector2{ mx + sinf(t * 1.5f + i) * 2, top + 40 * crouch + len }, 3, Color{ 100, 150, 70, 255 });
            }
            DrawCircle((int)(bx - d * 30), (int)(top + 10), 14, armorL);
            // head + crest
            float hx = bx + d * 18, hy = top - 6;
            tri(Vector2{ hx - 8, hy - 10 }, Vector2{ hx + 8, hy - 10 }, Vector2{ hx - d * 14, hy - 40 }, armorL);
            DrawCircle((int)hx, (int)hy, 18, armor);
            DrawRectangle((int)(hx - 12), (int)(hy - 3), 24, 8, Color{ 14, 16, 12, 255 });
            Color eye = phase2 ? Color{ 255, 190, 110, 255 } : Color{ 200, 255, 140, 255 };
            DrawRectangle((int)(hx + d * 2 - 9), (int)hy - 1, 6, 3, eye);
            DrawRectangle((int)(hx + d * 2 + 3), (int)hy - 1, 6, 3, eye);
            addLight(Vector2{ hx, hy }, 140, phase2 ? Color{ 200, 120, 60, 255 } : Color{ 120, 180, 70, 255 });
            // claw arm
            Vector2 sh{ bx + d * 26, top + 20 };
            Vector2 claw;
            if (e.state == 10) claw = Vector2{ sh.x - d * 20, sh.y - 40 };
            else if (e.state == 11) claw = Vector2{ sh.x + d * 64, sh.y + 26 };
            else if (e.state == 7 || e.state == 8) claw = Vector2{ sh.x + d * 40, sh.y + 6 };
            else claw = Vector2{ sh.x + d * 14, sh.y + 34 };
            DrawLineEx(sh, claw, 10, armor);
            tri(claw, Vector2{ claw.x + d * 18, claw.y + 6 }, Vector2{ claw.x + d * 4, claw.y + 16 }, Color{ 220, 220, 190, 255 });
            if (e.state == 11 && e.t < 0.16f) {
                float a0 = d > 0 ? -60.0f : 120.0f;
                DrawRing(Vector2{ bx + d * 20, top + 30 }, 60, 92, a0, a0 + 120, 24, alpha(Color{ 210, 255, 170, 255 }, 0.8f * (1 - e.t / 0.16f)));
            }
            if (e.state == 7 && fmodf(e.t, 0.12f) < 0.06f) DrawCircle((int)hx, (int)hy, 26, alpha(Color{ 255, 255, 200, 255 }, 0.25f));
            if (e.state == 9) for (int i = 0; i < 4; i++) DrawCircle((int)(hx + cosf(t * 5 + i * 1.6f) * 22), (int)(hy - 30 + sinf(t * 5 + i * 1.6f) * 5), 3, Color{ 255, 240, 180, 255 });
            break;
        }
    }
}

static void drawPlayer() {
    if (playerDead || hazardT > 0.3f) return;
    const Player& p = P;
    if (p.invuln > 0 && fmodf(p.invuln, 0.14f) < 0.05f) return;
    float cx = p.pos.x + p.w / 2, by = p.pos.y + p.h;
    float f = (float)p.facing;
    float sy = p.squash, sx = 1.0f / sqrtf(sy);
    float lean = clampf(p.vel.x / RUN_SPEED, -1, 1) * 4;
    if (p.dashT > 0) lean = f * 9;
    bool running = p.onGround && fabsf(p.vel.x) > 10;
    float bob = running ? fabsf(sinf(p.runPhase)) * 2 : 0;
    Color cloak{ 34, 30, 48, 255 }, cloakD{ 22, 20, 32, 255 };
    // legs
    if (running) {
        DrawRectangle((int)(cx - 5 + sinf(p.runPhase) * 4), (int)(by - 6), 3, 6, cloakD);
        DrawRectangle((int)(cx + 2 - sinf(p.runPhase) * 4), (int)(by - 6), 3, 6, cloakD);
    } else {
        DrawRectangle((int)(cx - 5), (int)(by - 6), 3, 6, cloakD);
        DrawRectangle((int)(cx + 2), (int)(by - 6), 3, 6, cloakD);
    }
    float bodyTop = by - 26 * sy - bob;
    // cloak
    float flutter = p.onGround ? sinf(p.anim * 3) * 1 : clampf(-p.vel.y / 300, -3, 3);
    quad(Vector2{ cx - 7 * sx, bodyTop }, Vector2{ cx + 7 * sx, bodyTop },
         Vector2{ cx + 11 * sx + lean - f * flutter, by - 4 }, Vector2{ cx - 11 * sx + lean - f * flutter, by - 4 }, cloak);
    tri(Vector2{ cx - f * 11 * sx + lean, by - 4 }, Vector2{ cx - f * 3, by - 4 }, Vector2{ cx - f * (13 + fabsf(p.vel.x) / 60) * sx + lean, by + 1 }, cloakD);
    DrawLineEx(Vector2{ cx - 9 * sx + lean, by - 5 }, Vector2{ cx + 9 * sx + lean, by - 5 }, 2, Color{ 60, 54, 78, 255 });
    // head: a hood with an ember glow inside
    float hx = cx + f * 1 + lean * 0.4f, hy = bodyTop - 6;
    DrawCircle((int)hx, (int)hy, 10, cloak);
    tri(Vector2{ hx - f * 6, hy - 7 }, Vector2{ hx - f * 12, hy - 15 }, Vector2{ hx - f * 1, hy - 9 }, cloak);   // hood tip
    DrawEllipse((int)(hx + f * 3), (int)hy + 1, 6, 7, Color{ 12, 10, 18, 255 });
    float blink = fmodf(p.anim, 4.0f) < 0.1f ? 0.3f : 1.0f;
    Color eyeC = p.focusing ? Color{ 255, 255, 220, 255 } : Color{ 255, 196, 110, 255 };
    DrawEllipse((int)(hx + f * 1), (int)hy, 1.6f, 2.6f * blink, eyeC);
    DrawEllipse((int)(hx + f * 6), (int)hy, 1.6f, 2.6f * blink, eyeC);
    // lantern carried at the side
    float lx = cx - f * 11 + lean * 0.5f, ly = by - 15 - bob + sinf(p.anim * 4) * 1.2f;
    if (p.atkT > 0.05f) { lx = cx - f * 13; }
    DrawLineEx(Vector2{ cx - f * 5, bodyTop + 8 }, Vector2{ lx, ly - 6 }, 1.5f, Color{ 90, 80, 70, 255 });
    DrawRectangle((int)lx - 4, (int)ly - 5, 8, 10, Color{ 70, 60, 52, 255 });
    float emberGlow = 0.6f + 0.4f * (p.ember / EMBER_MAX);
    DrawRectangle((int)lx - 2, (int)ly - 3, 4, 6, lerpC(Color{ 200, 110, 50, 255 }, Color{ 255, 230, 170, 255 }, emberGlow));
    addLight(Vector2{ lx, ly }, 360 + 40 * emberGlow + (p.focusing ? 80 : 0), Color{ 255, 196, 130, 255 });
    // blade slash
    if (p.atkT > 0) {
        float k = p.atkT / 0.2f;
        Vector2 c = pCenter();
        float a0, a1;
        if (p.atkDir == 1) { a0 = 200; a1 = 340; c.y -= 8; }
        else if (p.atkDir == 2) { a0 = 20; a1 = 160; c.y += 6; }
        else if (p.facing > 0) { a0 = -75; a1 = 70; }
        else { a0 = 110; a1 = 255; }
        float sweepK = 1 - (k - 0.5f) * 2;
        float mid = a0 + (a1 - a0) * clampf(sweepK, 0, 1);
        if (p.facing < 0 && p.atkDir == 0) mid = a1 - (a1 - a0) * clampf(sweepK, 0, 1);
        DrawRing(c, 28, 58, a0, a1, 24, alpha(Color{ 225, 235, 255, 255 }, 0.55f * k));
        DrawRing(c, 50, 58, a0, a1, 24, alpha(WHITE, 0.9f * k));
        float ra = mid * DEG2RAD;
        DrawLineEx(Vector2{ c.x + cosf(ra) * 18, c.y + sinf(ra) * 18 }, Vector2{ c.x + cosf(ra) * 60, c.y + sinf(ra) * 60 }, 3, alpha(WHITE, k));
    }
    // focus aura
    if (p.focusing) {
        float k = p.healProg / 0.9f;
        DrawRing(pCenter(), 26 - k * 10, 28 - k * 10, 0, 360 * k, 32, Color{ 255, 230, 170, 200 });
    }
}

static void drawProjs() {
    float t = (float)GetTime();
    for (auto& p : projs) {
        switch (p.type) {
            case P_GLOB:
                if (p.delay > 0) break;
                DrawCircleV(p.pos, p.r, Color{ 110, 160, 60, 255 });
                DrawCircleV(Vector2{ p.pos.x - 2, p.pos.y - 2 }, p.r * 0.45f, Color{ 200, 240, 140, 255 });
                addLight(p.pos, 60, Color{ 80, 130, 30, 255 });
                break;
            case P_BOLT:
                DrawCircleV(p.pos, p.r, Color{ 255, 120, 40, 200 });
                DrawCircleV(p.pos, p.r * 0.6f, Color{ 255, 210, 120, 255 });
                DrawCircleV(p.pos, p.r * 0.3f, WHITE);
                addLight(p.pos, 220, Color{ 255, 140, 60, 255 });
                break;
            case P_WAVE: {
                float d = sgn(p.vel.x);
                for (int i = 0; i < 3; i++)
                    tri(Vector2{ p.pos.x - d * (14 - i * 6), p.pos.y }, Vector2{ p.pos.x + d * (8 - i * 4), p.pos.y },
                        Vector2{ p.pos.x + d * (2 - i * 4), p.pos.y - 36 + i * 8 + sinf(t * 30 + i) * 3 }, alpha(Color{ 190, 240, 140, 255 }, 0.9f - i * 0.25f));
                addLight(Vector2{ p.pos.x, p.pos.y - 16 }, 90, Color{ 120, 180, 70, 255 });
                break;
            }
            case P_ROCK:
                if (p.delay > 0) {
                    float a = 0.3f + 0.3f * sinf(t * 20);
                    DrawRectangle((int)p.pos.x - 1, (int)p.pos.y, 2, (int)(R.H * TS), alpha(Color{ 255, 200, 160, 255 }, a * 0.25f));
                    break;
                }
                DrawPoly(p.pos, 6, p.r, t * 200, Color{ 90, 96, 84, 255 });
                DrawPoly(Vector2{ p.pos.x - 3, p.pos.y - 3 }, 5, p.r * 0.5f, t * 200, Color{ 130, 136, 120, 255 });
                break;
        }
    }
}

static void drawParticles(bool glowPass) {
    for (auto& p : parts) {
        if (p.glow != glowPass) continue;
        float k = clampf(p.life / p.maxLife, 0, 1);
        DrawCircleV(p.pos, p.size * (0.4f + 0.6f * k), alpha(p.col, k));
    }
}

static void drawHUD() {
    // ember vessel
    float vx = 70, vy = 68, r = 34;
    DrawCircle((int)vx, (int)vy, r + 5, Color{ 10, 8, 14, 220 });
    DrawCircle((int)vx, (int)vy, r, Color{ 26, 22, 32, 255 });
    float level = P.ember / EMBER_MAX;
    float topY = vy + r - 2 * r * level;
    for (float yy = vy + r; yy >= topY; yy -= 1) {
        float dy = yy - vy;
        float half = sqrtf(fmaxf(0, r * r - dy * dy));
        float wave = sinf((float)GetTime() * 3 + yy * 0.2f) * (yy - topY < 3 ? 1.5f : 0);
        DrawRectangle((int)(vx - half), (int)(yy + wave), (int)(half * 2), 1, lerpC(Color{ 255, 150, 60, 255 }, Color{ 255, 230, 170, 255 }, (vy + r - yy) / (2 * r)));
    }
    DrawRing(Vector2{ vx, vy }, r, r + 3, 0, 360, 40, Color{ 210, 200, 186, 255 });
    for (int i = 1; i < 3; i++) {
        float ly = vy + r - 2 * r * (i * EMBER_COST / EMBER_MAX);
        DrawLineEx(Vector2{ vx - r - 6, ly }, Vector2{ vx - r + 2, ly }, 2, Color{ 210, 200, 186, 160 });
    }
    // health flames
    for (int i = 0; i < P.maxHp; i++) {
        float hx = 128 + i * 30.0f, hy = 54;
        bool full = i < P.hp;
        float pulse = full ? sinf((float)GetTime() * 3 + i) * 1.0f : 0;
        Vector2 a{ hx, hy - 13 - pulse }, b{ hx + 9, hy + 2 }, c{ hx, hy + 11 }, d{ hx - 9, hy + 2 };
        if (full) {
            quad(a, b, c, d, Color{ 255, 214, 150, 255 });
            quad(Vector2{ hx, hy - 5 }, Vector2{ hx + 4, hy + 3 }, Vector2{ hx, hy + 7 }, Vector2{ hx - 4, hy + 3 }, WHITE);
        } else {
            quad(a, b, c, d, Color{ 40, 36, 48, 255 });
            DrawLineEx(a, b, 1.5f, Color{ 100, 92, 110, 255 }); DrawLineEx(b, c, 1.5f, Color{ 100, 92, 110, 255 });
            DrawLineEx(c, d, 1.5f, Color{ 100, 92, 110, 255 }); DrawLineEx(d, a, 1.5f, Color{ 100, 92, 110, 255 });
        }
    }
    // shards
    quad(Vector2{ 134, 80 }, Vector2{ 141, 88 }, Vector2{ 134, 96 }, Vector2{ 127, 88 }, Color{ 150, 240, 225, 255 });
    textL(TextFormat("%d", P.shards), 150, 79, 20, Color{ 230, 240, 235, 255 });
    // abilities
    std::string ab;
    if (P.hasDash) ab += "DASH  ";
    if (P.hasWall) ab += "GRIP  ";
    if (P.hasDouble) ab += "WINGS";
    textL(ab, 128, 104, 10, Color{ 180, 176, 190, 200 });

    // boss health
    for (auto& e : enemies)
        if (e.type == E_BOSS && e.alive && e.state >= 1) {
            float w = 520, x = SW / 2 - w / 2, y = SH - 46;
            DrawRectangle((int)x - 3, (int)y - 3, (int)w + 6, 14, Color{ 10, 8, 14, 200 });
            DrawRectangle((int)x, (int)y, (int)(w * e.hp / (float)e.maxHp), 8, Color{ 160, 210, 110, 255 });
            textC("MOSSWARDEN", SW / 2, y - 22, 10, Color{ 220, 230, 200, 220 }, 4);
        }

    // room title card
    if (roomTitleT > 0) {
        float a = roomTitleT > 3.0f ? (4.0f - roomTitleT) : fminf(1, roomTitleT / 1.0f);
        Color c = alpha(Color{ 240, 236, 224, 255 }, a);
        textC(roomTitle, SW / 2, 130, 40, c, 8);
        float lw = 180 * a;
        DrawLineEx(Vector2{ SW / 2 - 40 - lw, 190 }, Vector2{ SW / 2 - 40, 190 }, 2, c);
        DrawLineEx(Vector2{ SW / 2 + 40, 190 }, Vector2{ SW / 2 + 40 + lw, 190 }, 2, c);
        DrawPoly(Vector2{ SW / 2, 190 }, 4, 6, 45, c);
    }
    if (bossTitleT > 0) {
        float a = bossTitleT > 3.0f ? (4.0f - bossTitleT) : fminf(1, bossTitleT);
        textC("KEEPER OF THE FALLEN LIGHT", SW / 2, SH - 220, 20, alpha(Color{ 200, 210, 180, 255 }, a), 4);
        textC("MOSSWARDEN", SW / 2, SH - 190, 60, alpha(Color{ 240, 250, 220, 255 }, a), 10);
    }
    if (toastT > 0) {
        float a = fminf(1, toastT) * fminf(1, (2.5f - toastT) * 4);
        DrawRectangle(SW / 2 - 330, SH - 120, 660, 40, alpha(Color{ 8, 6, 12, 200 }, a));
        textC(toastText, SW / 2, SH - 110, 20, alpha(Color{ 240, 230, 210, 255 }, a), 2);
    }
}

static void drawPanel(float x, float y, float w, float h) {
    DrawRectangle((int)x, (int)y, (int)w, (int)h, Color{ 8, 7, 12, 235 });
    DrawRectangleLinesEx(Rectangle{ x, y, w, h }, 2, Color{ 190, 180, 160, 200 });
    DrawRectangleLinesEx(Rectangle{ x + 6, y + 6, w - 12, h - 12 }, 1, Color{ 190, 180, 160, 70 });
}

static void drawWorld(RenderTexture2D& lightRT) {
    lights.clear();
    drawBackground();
    BeginMode2D(cam);
    drawDecor();
    drawObjects();
    drawCoins();
    for (auto& e : enemies) if (e.alive) drawEnemy(e);
    drawPlayer();
    drawProjs();
    drawParticles(false);
    drawTiles();
    EndMode2D();

    // light map: ambient + additive lights, then multiplied over the scene
    BeginTextureMode(lightRT);
    ClearBackground(pal->ambient);
    BeginMode2D(Camera2D{ cam.offset, cam.target, 0, ZOOM });
    BeginBlendMode(BLEND_ADDITIVE);
    for (auto& l : lights) DrawCircleGradient((int)l.p.x, (int)l.p.y, l.r, l.c, Color{ l.c.r, l.c.g, l.c.b, 0 });
    EndBlendMode();
    EndMode2D();
    EndTextureMode();
}

// =====================================================================================
//                                       SCENES
// =====================================================================================
static void drawTitle(float t) {
    DrawRectangleGradientV(0, 0, SW, SH, Color{ 8, 10, 20, 255 }, Color{ 26, 30, 48, 255 });
    for (int i = 0; i < 90; i++) {
        unsigned h = hash2(i, 7);
        float x = fmodf((h % SW) + sinf(t * 0.3f + i) * 30, (float)SW);
        float y = fmodf((h >> 11) % SH - t * (10 + (h % 20)), (float)SH);
        if (y < 0) y += SH;
        DrawCircle((int)x, (int)y, 1 + (h % 3) * 0.6f, alpha(Color{ 255, 210, 150, 255 }, 0.3f + 0.3f * sinf(t + i)));
    }
    for (int i = 0; i < 14; i++) {
        unsigned h = hash2(i, 3);
        float x = i * 100.0f + (h % 60);
        tri(Vector2{ x - 40, 0 }, Vector2{ x + 40, 0 }, Vector2{ x, 60.0f + h % 160 }, Color{ 14, 16, 28, 255 });
        DrawRectangle((int)x - 30, SH - (int)(40 + (h >> 8) % 120), 60, 300, Color{ 12, 14, 24, 255 });
    }
    float glow = 0.75f + 0.25f * sinf(t * 1.5f);
    DrawCircleGradient(SW / 2, 250, 380, alpha(Color{ 255, 170, 90, 255 }, 0.18f * glow), Color{ 0, 0, 0, 0 });
    // tiny lantern-bearer
    float bx = SW / 2, by = 470;
    quad(Vector2{ bx - 7, by - 26 }, Vector2{ bx + 7, by - 26 }, Vector2{ bx + 11, by - 4 }, Vector2{ bx - 11, by - 4 }, Color{ 34, 30, 48, 255 });
    DrawCircle((int)bx, (int)by - 32, 10, Color{ 34, 30, 48, 255 });
    DrawEllipse((int)bx + 2, (int)by - 31, 6, 7, Color{ 12, 10, 18, 255 });
    DrawEllipse((int)bx, (int)by - 32, 1.6f, 2.6f, Color{ 255, 196, 110, 255 });
    DrawEllipse((int)bx + 5, (int)by - 32, 1.6f, 2.6f, Color{ 255, 196, 110, 255 });
    DrawRectangle((int)bx - 15, (int)by - 20, 8, 10, Color{ 70, 60, 52, 255 });
    DrawRectangle((int)bx - 13, (int)by - 18, 4, 6, Color{ 255, 220, 150, 255 });
    DrawCircleGradient((int)bx - 11, (int)by - 15, 90 * glow, alpha(Color{ 255, 190, 110, 255 }, 0.35f), Color{ 0, 0, 0, 0 });
    DrawRectangle(0, (int)by, SW, SH, Color{ 10, 10, 18, 255 });
    DrawRectangle(0, (int)by, SW, 3, Color{ 50, 56, 80, 255 });

    textC("GLOAMLIGHT", SW / 2, 170, 90, Color{ 246, 236, 214, 255 }, 18);
    textC("THE LAST EMBER OF GLOAMDEEP", SW / 2, 280, 20, Color{ 200, 186, 160, 220 }, 6);
    float a = 0.5f + 0.5f * sinf(t * 3);
    textC("PRESS  ENTER  OR  SPACE", SW / 2, 540, 20, alpha(Color{ 255, 220, 170, 255 }, a), 4);
    textC("Move  ARROWS / WASD     Jump  SPACE / Z     Slash  X / J     Dash  C / K / SHIFT\n"
          "Ember: tap F / L to cast, hold to heal     Interact  UP     Pause  ESC     Fullscreen  F11",
          SW / 2, 620, 10, Color{ 170, 166, 180, 255 }, 2);
}

static void drawEndingOverlay() {
    float k = smooth01(endT / 3.0f);
    DrawRectangle(0, 0, SW, SH, alpha(Color{ 255, 226, 170, 255 }, k * 0.85f));
    if (endT > 2.5f) {
        float a = smooth01((endT - 2.5f) / 1.5f);
        DrawRectangle(0, 0, SW, SH, alpha(Color{ 24, 18, 14, 255 }, a * 0.9f));
        textC("THE GREAT LANTERN BURNS AGAIN", SW / 2, 150, 40, alpha(Color{ 255, 226, 180, 255 }, a), 6);
        float b = smooth01((endT - 4.0f) / 1.5f);
        textC("Light spills down the Spire, through the Weeping Shaft,\n"
              "across the fungal depths and the tangled roots.\n\n"
              "Gloamdeep remembers warmth.", SW / 2, 260, 20, alpha(Color{ 230, 214, 190, 255 }, b), 2);
        float c = smooth01((endT - 6.0f) / 1.0f);
        int mins = (int)(Wd.playTime / 60), secs = (int)Wd.playTime % 60;
        textC(TextFormat("Time  %d:%02d      Deaths  %d      Shards  %d      Max health  %d", mins, secs, Wd.deaths, P.shards, P.maxHp),
              SW / 2, 460, 20, alpha(Color{ 200, 190, 170, 255 }, c), 2);
        if (endT > 7.5f) textC("Thank you for playing.   Press ENTER", SW / 2, 560, 20, alpha(Color{ 255, 220, 170, 255 }, 0.6f + 0.4f * sinf(endT * 3)), 3);
    }
}

// =====================================================================================
//                                        MAIN
// =====================================================================================
#ifdef __EMSCRIPTEN__
// Older emscripten releases don't recognise clang's name for main(argc, argv); the web build takes no arguments anyway.
static int gameMain(int argc, char** argv);
int main() { static char name[] = "gloamlight"; static char* args[] = { name, nullptr }; return gameMain(1, args); }
static int gameMain(int argc, char** argv) {
#else
int main(int argc, char** argv) {
#endif
    // optional debug / screenshot arguments
    // statics, because on the web the frame function outlives this stack frame
    int dbgRoom = -1, dbgTx = -1, dbgTy = -1; static int shotFrames = 0; bool dbgAll = false, dbgTitle = false, dbgEnding = false;
    static const char* shotPath = nullptr;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? argv[++i] : (char*)"0"; };
        if (a == "--room") dbgRoom = atoi(next());
        else if (a == "--tx") dbgTx = atoi(next());
        else if (a == "--ty") dbgTy = atoi(next());
        else if (a == "--all") dbgAll = true;
        else if (a == "--shot") shotPath = next();
        else if (a == "--frames") shotFrames = atoi(next());
        else if (a == "--title") dbgTitle = true;
        else if (a == "--ending") dbgEnding = true;
        else if (a == "--noenemies") dbgNoEnemies = true;
        else if (a == "--bosshp") dbgBossHp = atoi(next());
        else if (a == "--script") {
            std::string sc = next(), tok;
            for (size_t k = 0; k <= sc.size(); k++) {
                if (k == sc.size() || sc[k] == ' ') {
                    if (!tok.empty()) {
                        size_t d = tok.find_first_of("0123456789");
                        script.push_back({ tok.substr(0, d), d == std::string::npos ? 1 : atoi(tok.c_str() + d) });
                    }
                    tok.clear();
                } else tok += sc[k];
            }
        }
    }

#ifdef __EMSCRIPTEN__
    SetConfigFlags(FLAG_MSAA_4X_HINT);      // the page scales the canvas
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
#endif
    InitWindow(SW, SH, "Gloamlight");
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    buildAudio();

    static RenderTexture2D gameRT = LoadRenderTexture(SW, SH);
    static RenderTexture2D lightRT = LoadRenderTexture(SW, SH);
    SetTextureFilter(gameRT.texture, TEXTURE_FILTER_BILINEAR);
    Image vimg = GenImageGradientRadial(SW, SH, 0.45f, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 200 });
    static Texture2D vignette = LoadTextureFromImage(vimg);
    UnloadImage(vimg);

    cam.offset = Vector2{ SW / 2.0f, SH / 2.0f };
    cam.rotation = 0; cam.zoom = ZOOM;

    if (dbgRoom >= 0 || dbgAll || dbgEnding) {
        newGame();
        if (dbgAll) { P.hasDash = P.hasWall = P.hasDouble = true; P.ember = 66; P.shards = 250; }
        if (dbgRoom >= 0) {
            loadRoom(dbgRoom);
            P.pos = startPos;
            for (auto& o : objs) if (o.type == O_SHRINE) P.pos = Vector2{ o.x - P.w / 2 + 40, o.y - P.h };
            if (dbgTx >= 0) P.pos = Vector2{ dbgTx * TS + 6, (dbgTy + 1) * TS - P.h };
            P.safePos = P.pos; snapCamera();
        }
        transState = 0; fade = 0;
        if (dbgEnding) { scene = SC_ENDING; endT = 0; }
    }
    if (dbgTitle) scene = SC_TITLE;

    static int frame = 0;
    static bool running = true;
    static auto tick = []() {
        float rawDt = shotPath ? 1.0f / 60.0f : fminf(GetFrameTime(), 1.0f / 30.0f);
        sceneTime += rawDt;
        Input in = scriptActive() ? scriptInput() : readInput();
#ifndef __EMSCRIPTEN__
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
#endif
        if (audioOk && !IsSoundPlaying(music)) { SetSoundVolume(music, 0.8f); PlaySound(music); }

        switch (scene) {
            case SC_TITLE:
                titleT += rawDt;
                if (in.confirmP || IsKeyPressed(KEY_ENTER)) { play(sfx.pickup); newGame(); }
#ifndef __EMSCRIPTEN__
                if (IsKeyPressed(KEY_ESCAPE)) quitRequested = true;
#endif
                break;
            case SC_PLAY: updatePlay(rawDt, in); break;
            case SC_PAUSE:
                if (in.upP || in.downP) pauseSel = 1 - pauseSel;
                if (in.pauseP) scene = SC_PLAY;
                else if (in.confirmP) { if (pauseSel == 0) scene = SC_PLAY; else { scene = SC_TITLE; titleT = 0; } }
                break;
            case SC_MSG:
                msgT += rawDt;
                if (msgT > 0.5f && (in.confirmP || in.atkP || in.upP || in.pauseP)) scene = SC_PLAY;
                break;
            case SC_SHOP: {
                if (in.upP) shopSel = (shopSel + 1) % 2;
                if (in.downP) shopSel = (shopSel + 1) % 2;
                if (in.backP && !in.jumpP) scene = SC_PLAY;
                else if (in.confirmP) {
                    int cost = shopSel == 0 ? 120 : 200;
                    bool owned = shopSel == 0 ? Wd.boughtHeart : Wd.boughtBlade;
                    if (!owned && P.shards >= cost) {
                        P.shards -= cost; play(sfx.pickup);
                        if (shopSel == 0) { Wd.boughtHeart = true; P.maxHp++; P.hp = P.maxHp; }
                        else { Wd.boughtBlade = true; P.dmg = 2; }
                    } else play(sfx.clang);
                }
                break;
            }
            case SC_ENDING:
                endT += rawDt;
                updateParticles(rawDt);
                if (frand() < 0.5f) {
                    for (auto& o : objs) if (o.type == O_LANTERN)
                        addParticle(Vector2{ o.x, o.y - 50 }, Vector2{ frand(-300, 300), frand(-300, 100) }, 1.5f, 4, Color{ 255, 220, 160, 255 }, 0, 0.5f, true);
                }
                if (endT > 7.5f && in.confirmP) { scene = SC_TITLE; titleT = 0; }
                break;
        }

        // -------------------------------------------------- render
        BeginTextureMode(gameRT);
        ClearBackground(BLACK);
        if (scene == SC_TITLE) drawTitle(titleT);
        else {
            Vector2 sh{ 0, 0 };
            if (shake > 0) sh = Vector2{ frand(-1, 1) * shake * 14, frand(-1, 1) * shake * 14 };
            cam.offset = Vector2{ SW / 2.0f + sh.x, SH / 2.0f + sh.y };
            drawWorld(lightRT);
            EndTextureMode();       // drawWorld rendered into lightRT; resume the game target
            BeginTextureMode(gameRT);
            BeginBlendMode(BLEND_MULTIPLIED);
            DrawTextureRec(lightRT.texture, Rectangle{ 0, 0, (float)SW, -(float)SH }, Vector2{ 0, 0 }, WHITE);
            EndBlendMode();
            BeginMode2D(cam);
            BeginBlendMode(BLEND_ADDITIVE);
            drawParticles(true);
            EndBlendMode();
            EndMode2D();
            DrawTexture(vignette, 0, 0, WHITE);
            if (hurtFlash > 0) DrawRectangle(0, 0, SW, SH, alpha(Color{ 0, 0, 0, 255 }, hurtFlash * 0.6f));
            if (scene != SC_ENDING) drawHUD();
            if (fade > 0) DrawRectangle(0, 0, SW, SH, alpha(BLACK, fade));

            if (scene == SC_PAUSE) {
                DrawRectangle(0, 0, SW, SH, Color{ 0, 0, 0, 150 });
                drawPanel(SW / 2 - 180, SH / 2 - 110, 360, 220);
                textC("PAUSED", SW / 2, SH / 2 - 80, 30, Color{ 240, 230, 210, 255 }, 6);
                const char* opts[2] = { "Resume", "Quit to title" };
                for (int i = 0; i < 2; i++)
                    textC(std::string(pauseSel == i ? "> " : "  ") + opts[i] + (pauseSel == i ? " <" : "  "), SW / 2, SH / 2 - 10 + i * 40, 20,
                          pauseSel == i ? Color{ 255, 220, 160, 255 } : Color{ 160, 150, 150, 255 }, 3);
            } else if (scene == SC_MSG) {
                float a = fminf(1, msgT * 4);
                DrawRectangle(0, 0, SW, SH, alpha(Color{ 0, 0, 0, 140 }, a));
                drawPanel(SW / 2 - 360, SH / 2 - 150, 720, 300);
                textC(msgTitle, SW / 2, SH / 2 - 115, 30, alpha(Color{ 255, 226, 170, 255 }, a), 6);
                textC(msgBody, SW / 2, SH / 2 - 50, 20, alpha(Color{ 226, 220, 210, 255 }, a), 2);
                if (msgT > 0.5f) textC("[ continue ]", SW / 2, SH / 2 + 110, 10, Color{ 170, 160, 150, 255 }, 2);
            } else if (scene == SC_SHOP) {
                DrawRectangle(0, 0, SW, SH, Color{ 0, 0, 0, 140 });
                drawPanel(SW / 2 - 380, SH / 2 - 190, 760, 380);
                textC("ORO, THE LAMPLIGHTER", SW / 2, SH / 2 - 160, 30, Color{ 255, 220, 160, 255 }, 5);
                textC("\"Shards for light, little wick. Fair trade in the dark.\"", SW / 2, SH / 2 - 115, 10, Color{ 200, 190, 170, 255 }, 2);
                const char* names[2] = { "HEARTWICK", "HONED EDGE" };
                const char* desc[2] = { "+1 maximum health", "Your blade strikes twice as hard" };
                int costs[2] = { 120, 200 };
                bool owned[2] = { Wd.boughtHeart, Wd.boughtBlade };
                for (int i = 0; i < 2; i++) {
                    float y = SH / 2 - 70 + i * 90.0f;
                    if (shopSel == i) DrawRectangle(SW / 2 - 340, (int)y - 8, 680, 74, Color{ 255, 220, 160, 30 });
                    Color nc = owned[i] ? Color{ 120, 116, 110, 255 } : Color{ 240, 232, 214, 255 };
                    textL(names[i], SW / 2 - 320, y, 20, nc);
                    textL(desc[i], SW / 2 - 320, y + 30, 10, Color{ 180, 172, 160, 255 });
                    textL(owned[i] ? "SOLD" : TextFormat("%d shards", costs[i]), SW / 2 + 180, y + 4, 20,
                          owned[i] ? Color{ 120, 116, 110, 255 } : (P.shards >= costs[i] ? Color{ 150, 240, 225, 255 } : Color{ 220, 120, 110, 255 }));
                }
                textC(TextFormat("You carry %d shards", P.shards), SW / 2, SH / 2 + 120, 20, Color{ 150, 240, 225, 255 }, 2);
                textC("UP/DOWN choose     JUMP / ENTER buy     SLASH / ESC leave", SW / 2, SH / 2 + 158, 10, Color{ 160, 150, 145, 255 }, 2);
            } else if (scene == SC_ENDING) drawEndingOverlay();
        }
        EndTextureMode();

        BeginDrawing();
        ClearBackground(BLACK);
        float sc = fminf((float)GetScreenWidth() / SW, (float)GetScreenHeight() / SH);
        Rectangle dst{ (GetScreenWidth() - SW * sc) / 2, (GetScreenHeight() - SH * sc) / 2, SW * sc, SH * sc };
        DrawTexturePro(gameRT.texture, Rectangle{ 0, 0, (float)SW, -(float)SH }, dst, Vector2{ 0, 0 }, 0, WHITE);
        EndDrawing();

        frame++;
        if (getenv("GL_TRACE")) printf("f%d x=%.1f y=%.1f vx=%.0f vy=%.0f g=%d hz=%g sc=%d hs=%.2f tr=%d dead=%d\n", frame, P.pos.x, P.pos.y, P.vel.x, P.vel.y, (int)P.onGround, hazardT, (int)scene, hitstop, transState, (int)playerDead);
        if (shotPath && frame >= shotFrames) {
            Image img = LoadImageFromTexture(gameRT.texture);
            ImageFlipVertical(&img);
            ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
            ExportImage(img, shotPath);
            printf("STATE room=%d tile=(%d,%d) hp=%d/%d shards=%d ember=%.0f dead=%d scene=%d boss=%d bossHp=%d deaths=%d\n", curRoom, tfloor(P.pos.x + P.w / 2), tfloor(P.pos.y + P.h - 1),
                   P.hp, P.maxHp, P.shards, P.ember, (int)playerDead, (int)scene, (int)Wd.bossDefeated, [] { for (auto& e : enemies) if (e.type == E_BOSS) return e.hp; return -1; }(), Wd.deaths);
            UnloadImage(img);
            running = false;
        }
    };

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop([] { tick(); }, 0, 1);
#else
    while (running && !WindowShouldClose() && !quitRequested) tick();
#endif

    UnloadTexture(vignette);
    UnloadRenderTexture(gameRT);
    UnloadRenderTexture(lightRT);
    if (audioOk) CloseAudioDevice();
    CloseWindow();
    return 0;
}
