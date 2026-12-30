/*
 * PrismXMB - change how the PSP's home menu looks, live, from inside it
 *
 * Hold L and R together for half a second in the XMB: a paint menu opens.
 * Your settings are saved in  ms0:/PSP/prismxmb.txt
 *
 * THE BIG IDEA
 * The XMB draws everything with a toolkit made by Sony, called "paf". We find
 * a few of paf's functions in memory and make them call us first ("hooking"):
 *   mySetColor     paf picks a color to draw with  -> we swap in our color
 *   myDrawPicture  paf draws a picture             -> we repaint the background
 *   myDrawWaves    paf draws the waves             -> we change color and size
 *   myFinishFrame  paf has finished one picture    -> we draw our menu on top
 *   myGetText      paf looks up some words         -> we give it other words
 *   myReadButtons  the XMB reads the buttons       -> our menu gets them first
 *
 * Nothing in the PSP's own files is ever changed. It all happens in memory, so
 * without this plugin the XMB is exactly as it was.
 *
 * Made for firmware 6.61, on a PSP or in Adrenaline on a PS Vita. If anything
 * in memory does not look as expected, the plugin leaves the XMB alone.
 *
 * Credits: hooking method follows xmb-ftp by skoomzi (CC0). The names of paf's
 * functions come from the Adrenaline project.
 */

#include <pspkernel.h>
#include <pspctrl.h>
#include <pspgu.h>          /* only for its names, such as GU_BLEND */
#include <systemctrl.h>     /* functions that custom firmware adds */
#include <string.h>
#include "font.h"

/* 0 = user mode, the same level the XMB itself runs at */
PSP_MODULE_INFO("PrismXMB", 0, 1, 0);

#define SETTINGS_FILE  "ms0:/PSP/prismxmb.txt"
#define OLD_SETTINGS   "ms0:/PSP/xmbpaint.txt"    /* from version 1, "XMB Painter" */

/* ---------- 1. THINGS YOU CAN CHANGE ---------- */

/*
 * The ready-made themes. Colors are 0xRRGGBB, like on web pages.
 * Want your own? Copy a line, change the name and the numbers.
 */
typedef struct {
    const char *name;
    u32 skyTop, skyMiddle, skyBottom, waves, text, icons;
    int shape, motion, effect;      /* see the lists just below */
} Theme;

enum { DOWN, ACROSS, DIAGONAL, GLOW, SHAPES };
enum { STILL, FLOW, BREATHE, DRIFT, MOTIONS };
enum { NOTHING, STARS, SNOW, RAIN, BUBBLES, FIREFLIES, HEARTS, PETALS, COMETS, CODE, EFFECTS };

#define KEEP  0xFFFFFFFF        /* "keep the XMB's own color" */
#define AUTO  KEEP              /* middle color: halfway between top and bottom */

static const Theme themes[] = {
    /* name        top       middle    bottom    waves     text      icons     shape     motion   effect */
    { "Ocean",    0x021B4A, AUTO,     0x0A86B8, 0x2C8FA8, 0xFFFFFF, 0xBFEFFF, DOWN,     STILL,   NOTHING },
    { "Midnight", 0x02020C, AUTO,     0x1B1450, 0x3C2C96, 0xE4DEFF, 0xB9A8FF, DOWN,     STILL,   STARS },
    { "Neon",     0x120022, AUTO,     0x5A0A6E, 0x00A89C, 0x7CFFF0, 0xFF6BE6, DOWN,     STILL,   STARS },
    { "Forest",   0x04200F, AUTO,     0x2C7A3A, 0x4C8A2A, 0xF4FFE8, 0xC2F5A0, DOWN,     STILL,   NOTHING },
    { "Sunset",   0x2B1055, AUTO,     0xF0703C, 0x8A4A20, 0xFFF3E0, 0xFFD9A0, DOWN,     STILL,   NOTHING },
    { "Gold",     0x120C02, AUTO,     0x6B4A0C, 0x96701E, 0xFFE9A8, 0xFFD257, DOWN,     STILL,   STARS },
    { "Candy",    0xD9508C, AUTO,     0xFFA9C8, 0x5A3C50, 0xFFFFFF, 0xFFF0F6, DOWN,     STILL,   NOTHING },
    { "Hacker",   0x000000, AUTO,     0x001A06, 0x0B7A24, 0x4DFF6A, 0x35E055, DOWN,     STILL,   CODE },
    { "Ice",      0x2A5F8F, AUTO,     0xB4DCF0, 0x40606C, 0xFFFFFF, 0xE8F8FF, DOWN,     STILL,   SNOW },
    { "Blood",    0x080000, AUTO,     0x5C0408, 0x8A1010, 0xFFDCDC, 0xFF8080, DOWN,     STILL,   NOTHING },
    { "Aurora",   0x020818, 0x0C7A5C, 0x3A1466, 0x1C7A6A, 0xE6FFF6, 0x9CFFD8, DIAGONAL, FLOW,    STARS },
    { "Sakura",   0x7A4A8C, 0xE88CB4, 0xFFD8E4, 0x503040, 0xFFFFFF, 0xFFF0F6, DOWN,     STILL,   PETALS },
    { "Reef",     0x01283C, 0x05707C, 0x011C30, 0x0C6E78, 0xF0FFFF, 0x8CF0FF, GLOW,     BREATHE, BUBBLES },
    { "Storm",    0x0A0E14, 0x2A3644, 0x161C24, 0x2C3C4C, 0xE8F0F8, 0xA8C0D8, DOWN,     STILL,   RAIN },
    { "Swamp",    0x030A04, 0x10301A, 0x283A0C, 0x2C4A14, 0xF4FFD0, 0xD2F078, DOWN,     BREATHE, FIREFLIES },
    { "Love",     0x3C0420, 0xB01850, 0x4A0830, 0x7A1840, 0xFFF0F4, 0xFFB0C8, GLOW,     BREATHE, HEARTS },
    { "Space",    0x000004, 0x0A0A2C, 0x240A3C, 0x2A2060, 0xFFFFFF, 0xC8D0FF, DIAGONAL, STILL,   COMETS },
    { "Disco",    0xC01060, 0x6010C0, 0x1060C0, 0x504080, 0xFFFFFF, 0xFFF0B0, DIAGONAL, DRIFT,   NOTHING },
};
#define THEMES  ((int)(sizeof(themes) / sizeof(themes[0])))

#define HOLD_FRAMES  25         /* how long to hold L + R, in button reads */

/* ---------- 2. OUR SETTINGS ---------- */

enum { SKY_TOP, SKY_MIDDLE, SKY_BOTTOM, WAVES, TEXT, ICONS, COLORS };
static const char *const colorKey[COLORS] =
    { "sky_top", "sky_middle", "sky_bottom", "waves", "text", "icons" };

static u32 color[COLORS] = { KEEP, KEEP, KEEP, KEEP, KEEP, KEEP };
static int shape = DOWN;        /* how the sky colors are laid out */
static int motion = STILL;      /* how the sky moves */
static int waveHeight = 10;     /* 0 (flat) to 10 (normal; the XMB allows no more) */
static int waveSpeed = 5;       /* 0 (still) to 10 (double), 5 = normal */
static int effect = NOTHING;    /* things that float in the sky */
static int rainbow = 0;         /* 0 = off, 1 = text, 2 = icons, 3 = waves, 4 = all */

/* New words for the XMB, from "rename = Game > My Games" lines */
#define RENAMES 12
#define WORDS   40
static char renameFrom[RENAMES][WORDS];
static char renameTo[RENAMES][WORDS];
static unsigned short renameWide[RENAMES][WORDS];   /* the XMB wants 2 bytes per letter */
static int renames = 0;

static volatile int menuOpen = 0;
static int menuRow = 0;
static int frame = 0;               /* counts pictures drawn, for moving things */
static SceUID saverThread = -1;

/* ---------- 3. PAF'S FUNCTIONS (see stub.S) ---------- */

typedef struct { float x, y, z, w; } Vec4;

int pafDrawPicture(void *painter, void *widget, Vec4 *tint);
void pafSetColor(u32 abgr);
void pafFinishFrame(void);
int pafSetStyle(void *widget, int style, const Vec4 *value);
int pafGetStyle(void *widget, int style, Vec4 *value);
unsigned short *pafGetText(void *resource, char *name);
void pafEnable(int what);
void pafDisable(int what);
void pafDrawArray(int shape, int format, int count, const void *indices, const void *points);
void pafTexMode(int format, int maxLevel, int unused, int swizzle);
void pafTexImage(int level, int width, int height, int rowWidth, const void *pixels);
void pafTexFunc(int func, int parts);
void pafTexFilter(int small, int big);
void pafShadeModel(int mode);
void pafBlendFunc(int op, int src, int dst, u32 srcFix, u32 dstFix);

/* The same functions without our hooks. We fill these in when we hook. */
static void (*realSetColor)(u32 abgr);
static int (*realDrawPicture)(void *painter, void *widget, Vec4 *tint);
static int (*realDrawWaves)(int a, int b, int c, int d, int e, int f, int g, int h);
static void (*realFinishFrame)(void);
static unsigned short *(*realGetText)(void *resource, char *name);
static int (*realReadButtons)(SceCtrlData *pad, int count);

static u32 textCaller;      /* where paf sets the color for letters */
static u32 pictureCaller;   /* where paf sets the color for pictures */

/* ---------- 4. COLOR HELPERS ---------- */

/* 0xRRGGBB to the PSP's own order, 0xAABBGGRR */
static u32 toAbgr(u32 rgb, int alpha)
{
    return ((u32)alpha << 24) | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF);
}

/* Hue 0-359 (red, yellow, green, blue...), the other two 0-100 */
static u32 hsvToRgb(int hue, int sat, int bright)
{
    int part = hue / 60, rest = hue % 60;
    int v = bright * 255 / 100;
    int p = v * (100 - sat) / 100;
    int q = v * (6000 - sat * rest) / 6000;
    int t = v * (6000 - sat * (60 - rest)) / 6000;

    switch (part) {
    case 0:  return (v << 16) | (t << 8) | p;
    case 1:  return (q << 16) | (v << 8) | p;
    case 2:  return (p << 16) | (v << 8) | t;
    case 3:  return (p << 16) | (q << 8) | v;
    case 4:  return (t << 16) | (p << 8) | v;
    default: return (v << 16) | (p << 8) | q;
    }
}

static void rgbToHsv(u32 rgb, int *hue, int *sat, int *bright)
{
    int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
    int max = r > g ? r : g, min = r < g ? r : g, range;

    if (b > max) max = b;
    if (b < min) min = b;
    range = max - min;
    *bright = (max * 100 + 127) / 255;
    *sat = max ? (range * 100 + max / 2) / max : 0;
    if (range == 0) *hue = 0;
    else if (max == r) *hue = (360 + 60 * (g - b) / range) % 360;
    else if (max == g) *hue = 120 + 60 * (b - r) / range;
    else *hue = 240 + 60 * (r - g) / range;
}

/* Multiplies a color by ours, so white becomes our color and black stays black. */
static u32 tint(u32 abgr, u32 rgb)
{
    u32 r = (abgr & 255) * ((rgb >> 16) & 255) / 255;
    u32 g = ((abgr >> 8) & 255) * ((rgb >> 8) & 255) / 255;
    u32 b = ((abgr >> 16) & 255) * (rgb & 255) / 255;
    return (abgr & 0xFF000000) | (b << 16) | (g << 8) | r;
}

/* The color to use right now: the chosen one, or a moving rainbow. */
static u32 currentColor(int which)
{
    if (rainbow == 4 || (rainbow == 1 && which == TEXT) ||
        (rainbow == 2 && which == ICONS) || (rainbow == 3 && which == WAVES)) {
        if (which == TEXT)  return hsvToRgb((frame * 2) % 360, 55, 100);
        if (which == ICONS) return hsvToRgb((frame * 2 + 120) % 360, 60, 100);
        if (which == WAVES) return hsvToRgb((frame + 240) % 360, 80, 60);
    }
    return color[which];
}

/* ---------- 5. DRAWING WITH THE PSP'S GRAPHICS CHIP ---------- */

typedef struct { u32 color; short x, y, z, unused; } Point;
typedef struct { short u, v; u32 color; short x, y, z, unused; } TexPoint;

#define POINT_FORMAT    (GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D)
#define TEXPOINT_FORMAT (GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D)

/*
 * The graphics chip reads these a moment after we write them. So we use three
 * sets in turn and never write in the set that it is still reading.
 */
#define SETS        3
#define GRID        16                              /* the sky is 16 x 16 tiles */
#define MAX_SKY     (GRID * (GRID * 2 + 4))
#define MAX_BITS    160                             /* stars, drops, letters... */
#define MAX_BOXES   320
#define MAX_LETTERS 700
static Point skyPoints[SETS][MAX_SKY] __attribute__((aligned(64)));
static TexPoint bitPoints[SETS][MAX_BITS * 2] __attribute__((aligned(64)));
static Point boxPoints[SETS][MAX_BOXES] __attribute__((aligned(64)));
static TexPoint letterPoints[SETS][MAX_LETTERS] __attribute__((aligned(64)));
static unsigned short fontPicture[256 * 64] __attribute__((aligned(64)));
static unsigned short shapePicture[128 * 16] __attribute__((aligned(64)));
static int boxCount, letterCount;

static void setPoint(Point *p, int x, int y, u32 abgr)
{
    p->color = abgr;
    p->x = x;
    p->y = y;
    p->z = 0;
    p->unused = 0;
}

/* Goes smoothly 0..255..0 again and again. "length" = how many steps for one round. */
static int swing(int time, int length)
{
    int t = (time % length) * 512 / length;
    if (t > 255) t = 511 - t;
    return (t * t * 3 / 255 * 255 - t * t / 255 * t * 2) / 255;
}

/* A color between a (part = 0) and b (part = 256). */
static u32 mix(u32 a, u32 b, int part)
{
    int i;
    u32 result = 0;
    for (i = 0; i <= 16; i += 8) {
        int x = (a >> i) & 255, y = (b >> i) & 255;
        result |= (u32)(x + (y - x) * part / 256) << i;
    }
    return result;
}

static u32 middleColor(void)
{
    return color[SKY_MIDDLE] != KEEP ? color[SKY_MIDDLE] : mix(color[SKY_TOP], color[SKY_BOTTOM], 128);
}

static u32 turnHue(u32 rgb, int degrees)
{
    int hue, sat, bright;
    rgbToHsv(rgb, &hue, &sat, &bright);
    return hsvToRgb((hue + degrees) % 360, sat, bright);
}

/* The sky: a net of small tiles. Every corner gets its color from "place". */
static void drawSky(int alpha)
{
    static int set = 0, readyShape = -1;
    static unsigned char place[GRID + 1][GRID + 1];     /* 0 = top color, 128 = middle, 255 = bottom */
    static u32 corner[GRID + 1][GRID + 1];
    u32 top = color[SKY_TOP], middle = middleColor(), bottom = color[SKY_BOTTOM];
    int x, y, count = 0;
    Point *p;

    if (readyShape != shape) {                          /* only when the shape changes */
        for (y = 0; y <= GRID; y++) {
            for (x = 0; x <= GRID; x++) {
                int t, dx = x * 2 - GRID, dy = y * 2 - GRID;
                if (shape == ACROSS) t = x * 255 / GRID;
                else if (shape == DIAGONAL) t = (x + y) * 255 / (GRID * 2);
                else if (shape == GLOW) t = 128 - (int)(__builtin_sqrtf((float)(dx * dx + dy * dy)) * 128 / (GRID * 1.42f));
                else t = y * 255 / GRID;
                /* a glow uses the middle color in the middle, and top or bottom at the edges */
                if (shape == GLOW && y > GRID / 2) t = 255 - t;
                place[y][x] = t < 0 ? 0 : t > 255 ? 255 : t;
            }
        }
        readyShape = shape;
    }

    if (motion == DRIFT) {
        int turn = (frame / 5) % 360;
        top = turnHue(top, turn);
        middle = turnHue(middle, turn);
        bottom = turnHue(bottom, turn);
    } else if (motion == BREATHE) {
        int dark = swing(frame, 400) * 110 / 255;
        top = mix(top, 0, dark);
        middle = mix(middle, 0, dark);
        bottom = mix(bottom, 0, dark);
    }

    for (y = 0; y <= GRID; y++) {
        for (x = 0; x <= GRID; x++) {
            int t = place[y][x];
            if (motion == FLOW) {                       /* the colors slide, in a wavy line */
                t += (swing(frame + x * 25, 600) - 128) * 3 / 4;
                if (t < 0) t = 0;
                if (t > 255) t = 255;
            }
            corner[y][x] = toAbgr(t < 128 ? mix(top, middle, t * 2) : mix(middle, bottom, (t - 128) * 2), alpha);
        }
    }

    set = (set + 1) % SETS;
    p = skyPoints[set];
    for (y = 0; y < GRID; y++) {
        for (x = 0; x <= GRID; x++) {
            /* the first and last corner of a row twice: that joins the rows together */
            if (x == 0) setPoint(&p[count++], 0, y * 17, corner[y][0]);
            setPoint(&p[count++], x * 30, y * 17, corner[y][x]);
            setPoint(&p[count++], x * 30, y * 17 + 17, corner[y + 1][x]);
            if (x == GRID) setPoint(&p[count++], 480, y * 17 + 17, corner[y + 1][GRID]);
        }
    }

    sceKernelDcacheWritebackRange(p, sizeof(skyPoints[0]));
    pafDisable(GU_TEXTURE_2D);
    pafDrawArray(GU_TRIANGLE_STRIP, POINT_FORMAT, count, 0, p);
    pafEnable(GU_TEXTURE_2D);
}

/* ---------- THINGS THAT FLOAT IN THE SKY ---------- */

/* Our own little pictures, 16 x 16 dots each, next to each other. */
enum { DOT, RING, STAR, HEART, PETAL, BLOCK, PICTURES };

static int pictureAlpha(int picture, int x, int y)
{
    int dx = x * 2 - 15, dy = y * 2 - 15;               /* -15 to 15, 0 = the center */
    int far = dx * dx + dy * dy, a = 0;

    if (dx < 0) dx = -dx;
    switch (picture) {
    case DOT:   a = (200 - far) / 13; break;
    case RING:  a = far > 196 ? 0 : far > 120 ? 13 : 3;
                if (x > 3 && x < 7 && y > 3 && y < 7) a = 15;           /* a shine */
                break;
    case STAR:  if (dy < 0) dy = -dy;
                a = 15 - dx * dy / 2 - (dx + dy) / 2; break;
    case HEART: dy = y * 2 - 9;                         /* two round tops and a point */
                if (dy < 0) a = (dx - 7) * (dx - 7) + dy * dy < 58 ? 15 : 0;
                else a = dx + dy * 3 / 4 < 15 ? 15 : 0;
                break;
    case PETAL: dx = (x - y) * 2;                       /* long and slanted */
                dy = x + y - 15;
                a = 15 - (dx * dx / 8 + dy * dy / 9) * 15 / 20;
                break;
    case BLOCK: a = 15; break;
    }
    return a < 0 ? 0 : a > 15 ? 15 : a;
}

static int bitCount;
static TexPoint *bits;

static void addBit(int u, int v, int uw, int vh, int x, int y, int w, int h, u32 abgr)
{
    TexPoint *a = &bits[bitCount], *b = a + 1;
    if (bitCount + 2 > MAX_BITS * 2) return;
    a->u = u;
    a->v = v;
    b->u = u + uw;
    b->v = v + vh;
    a->x = x;
    a->y = y;
    b->x = x + w;
    b->y = y + h;
    a->color = b->color = abgr;
    a->z = b->z = 0;
    a->unused = b->unused = 0;
    bitCount += 2;
}

static void addPicture(int picture, int x, int y, int w, int h, u32 rgb, int light)
{
    addBit(picture * 16, 0, 16, 16, x, y, w, h, toAbgr(rgb, light < 0 ? 0 : light > 255 ? 255 : light));
}

/*
 * Everything here is worked out from "frame" and two "random" numbers per bit.
 * They are the same every time, so there is nothing to remember between pictures.
 */
static void drawEffect(int alpha)
{
    static const unsigned char howMany[EFFECTS] = { 0, 50, 50, 70, 24, 26, 20, 28, 40, 20 };
    static int set = 0;
    unsigned int seed = 12345;
    int i, k, letters = effect == CODE;

    set = (set + 1) % SETS;
    bits = bitPoints[set];
    bitCount = 0;

    for (i = 0; i < howMany[effect]; i++) {
        int a, b, x, y, size, light, t;
        seed = seed * 1103515245u + 12345u;
        a = (seed >> 16) & 0x7FFF;
        seed = seed * 1103515245u + 12345u;
        b = (seed >> 16) & 0x7FFF;

        switch (effect) {
        case STARS:
        case COMETS:                                    /* stars that twinkle */
            size = 3 + b % 5;
            light = 70 + swing(frame * (1 + (a & 1)) + b, 256) * 3 / 4;
            addPicture(STAR, a % 480, b % 272, size, size, 0xFFFFFF, light * alpha / 255);
            break;
        case SNOW:
            size = 4 + a % 5;
            y = (b + frame * size / 8) % 290 - 10;
            x = (a + swing(frame + a, 300) / 8) % 490 - 10;
            addPicture(DOT, x, y, size, size, 0xFFFFFF, 220 * alpha / 255);
            break;
        case RAIN:
            size = 10 + a % 12;
            y = (b + frame * size / 3) % 310 - 30;
            addPicture(BLOCK, a % 480, y, 1, size, 0xBCD8F0, (60 + size * 5) * alpha / 255);
            break;
        case BUBBLES:
            size = 6 + a % 14;
            y = 280 - (b + frame * (8 + size) / 24) % 310;
            x = a % 480 + swing(frame + b, 200) / 25;
            addPicture(RING, x, y, size, size, 0xD8F6FF, 150 * alpha / 255);
            break;
        case FIREFLIES:
            x = (a % 440) + swing(frame + b, 500 + a % 300) / 4;
            y = 60 + b % 170 + swing(frame + a, 400 + b % 300) / 6;
            light = swing(frame + a, 150 + b % 100);
            addPicture(DOT, x - 5, y - 5, 16, 16, 0xA8E040, light * alpha / 255 / 3);
            addPicture(DOT, x, y, 6, 6, 0xF4FF90, light * alpha / 255);
            break;
        case HEARTS:
            size = 8 + a % 12;
            y = 280 - (b + frame * size / 24) % 310;
            x = a % 480 + swing(frame + b, 260) / 20;
            addPicture(HEART, x, y, size, size, (a & 64) ? 0xFF7098 : 0xFFB4C8, 170 * alpha / 255);
            break;
        case PETALS:                                    /* turning = getting thinner and wider */
            size = 9 + a % 6;
            t = 4 + swing(frame + b, 140) * (size - 4) / 255;
            y = (b + frame * size / 20) % 300 - 15;
            x = (a + frame / 2 + swing(frame + a, 240) / 8) % 500 - 15;
            addPicture(PETAL, x, y, t, size, (a & 64) ? 0xFFC0D6 : 0xFFE4EE, 210 * alpha / 255);
            break;
        case CODE:                                      /* columns of falling letters */
            x = i * 24 + 6;
            y = (b + frame * (2 + a % 3) / 2) % 420;
            for (k = 0; k < 7; k++) {
                int row = y / 14 - k;
                const unsigned char *g = fontGlyph[1 + (a + row * 37 + frame / 30 * (k == 0)) % 94];
                if (row < 0 || row > 19) continue;
                addBit(g[0], g[1], g[2] + 1, FONT_HEIGHT, x, row * 14, g[2] + 1, FONT_HEIGHT,
                       toAbgr(k == 0 ? 0xD0FFD8 : 0x30D850, (140 - k * 19) * alpha / 255));
            }
            break;
        }
    }

    if (effect == COMETS) {                             /* one every 4 seconds */
        int round = frame / 240, t = frame % 240;
        if (t < 50) {
            int startX = 120 + (round * 7919) % 360, startY = (round * 104729) % 90;
            for (k = 0; k < 16; k++)
                addPicture(DOT, startX - (t * 6 - k * 5), startY + (t * 6 - k * 5) / 2, 6 - k / 4, 6 - k / 4,
                           0xE8F0FF, (250 - k * 15) * (50 - t) / 50 * alpha / 255);
        }
    }
    if (bitCount == 0) return;

    sceKernelDcacheWritebackRange(bits, sizeof(bitPoints[0]));
    pafEnable(GU_TEXTURE_2D);
    pafEnable(GU_BLEND);
    pafBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    pafTexMode(GU_PSM_4444, 0, 0, 0);
    if (letters) pafTexImage(0, 256, 64, 256, fontPicture);
    else pafTexImage(0, 128, 16, 128, shapePicture);
    pafTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    pafTexFilter(letters ? GU_NEAREST : GU_LINEAR, letters ? GU_NEAREST : GU_LINEAR);
    pafDrawArray(GU_SPRITES, TEXPOINT_FORMAT, bitCount, 0, bits);
    pafTexFilter(GU_LINEAR, GU_LINEAR);
}

/* ---------- 6. THE PAINT MENU ---------- */

enum { ROW_THEME, ROW_SKY_TOP, ROW_SKY_MIDDLE, ROW_SKY_BOTTOM, ROW_WAVES, ROW_TEXT, ROW_ICONS,
       ROW_SHAPE, ROW_MOTION, ROW_EFFECT, ROW_HEIGHT, ROW_SPEED, ROW_RAINBOW, ROWS };

static const char *const rowName[ROWS] = {
    "Theme", "Sky top", "Sky middle", "Sky bottom", "Waves", "Text", "Icons",
    "Sky shape", "Sky motion", "Effect", "Wave height", "Wave speed", "Rainbow"
};
static const char *const shapeName[SHAPES] = { "Down", "Across", "Diagonal", "Glow" };
static const char *const motionName[MOTIONS] = { "Still", "Flow", "Breathe", "Color drift" };
static const char *const effectName[EFFECTS] = {
    "Off", "Stars", "Snow", "Rain", "Bubbles", "Fireflies", "Hearts", "Petals", "Comets", "Code rain"
};
static const char *const rainbowName[] = { "Off", "Text", "Icons", "Waves", "Everything" };

static int menuSet = 0;

static void box(int x, int y, int w, int h, u32 abgr)
{
    Point *p = boxPoints[menuSet];
    if (boxCount + 2 > MAX_BOXES) return;
    setPoint(&p[boxCount++], x, y, abgr);
    setPoint(&p[boxCount++], x + w, y + h, abgr);
}

static int wordsWidth(const char *s)
{
    int w = 0;
    for (; *s; s++) if (*s >= 32 && *s < 127) w += fontGlyph[*s - 32][2] - 1;
    return w;
}

static void words(int x, int y, const char *s, u32 abgr)
{
    TexPoint *p = letterPoints[menuSet];
    for (; *s; s++) {
        const unsigned char *g;
        if (*s < 32 || *s >= 127) continue;
        g = fontGlyph[*s - 32];
        if (*s != ' ' && letterCount + 2 <= MAX_LETTERS) {
            TexPoint *a = &p[letterCount], *b = a + 1;
            a->u = g[0];
            a->v = g[1];
            b->u = g[0] + g[2] + 1;
            b->v = g[1] + FONT_HEIGHT;
            a->color = b->color = abgr;
            a->x = x - 1;
            a->y = y;
            b->x = x - 1 + g[2] + 1;
            b->y = y + FONT_HEIGHT;
            a->z = b->z = 0;
            a->unused = b->unused = 0;
            letterCount += 2;
        }
        x += g[2] - 1;
    }
}

/* Which ready-made theme do the settings match? -1 = original, -2 = your own */
static int currentTheme(void)
{
    int i;
    for (i = 0; i < COLORS && color[i] == KEEP; i++);
    if (i == COLORS && effect == NOTHING) return -1;
    for (i = 0; i < THEMES; i++) {
        const Theme *t = &themes[i];
        if (color[SKY_TOP] == t->skyTop && color[SKY_MIDDLE] == t->skyMiddle && color[SKY_BOTTOM] == t->skyBottom &&
            shape == t->shape && motion == t->motion && effect == t->effect &&
            color[WAVES] == t->waves && color[TEXT] == t->text && color[ICONS] == t->icons)
            return i;
    }
    return -2;
}

static void useTheme(int i)
{
    int c;
    if (i < 0) {
        for (c = 0; c < COLORS; c++) color[c] = KEEP;
        shape = DOWN;
        motion = STILL;
        effect = NOTHING;
        return;
    }
    color[SKY_TOP] = themes[i].skyTop;
    color[SKY_MIDDLE] = themes[i].skyMiddle;
    color[SKY_BOTTOM] = themes[i].skyBottom;
    color[WAVES] = themes[i].waves;
    color[TEXT] = themes[i].text;
    color[ICONS] = themes[i].icons;
    shape = themes[i].shape;
    motion = themes[i].motion;
    effect = themes[i].effect;
}

/* Rolls the dice: a new look where the colors still go together. */
static void surprise(void)
{
    static u32 dice = 0;
    int hue, step;

    dice = (dice + sceKernelGetSystemTimeLow()) * 1103515245u + 12345u;
    hue = (dice >> 8) % 360;
    step = 30 + (dice >> 17) % 100;
    color[SKY_TOP] = hsvToRgb(hue, 85, 12 + (dice >> 5) % 30);
    color[SKY_MIDDLE] = hsvToRgb((hue + step) % 360, 80, 30 + (dice >> 11) % 35);
    color[SKY_BOTTOM] = hsvToRgb((hue + step * 2) % 360, 75, 25 + (dice >> 14) % 45);
    color[WAVES] = hsvToRgb((hue + step) % 360, 70, 45);
    color[TEXT] = hsvToRgb((hue + 180) % 360, 12, 100);
    color[ICONS] = hsvToRgb((hue + step + 180) % 360, 40, 100);
    shape = (dice >> 20) % SHAPES;
    motion = (dice >> 23) % MOTIONS;
    effect = (dice >> 26) % EFFECTS;
}

#define MENU_X 232
#define MENU_Y 8
#define MENU_W 240
#define ROW_H  15

static void drawMenu(void)
{
    const u32 white = 0xFFFFFFFF, grey = 0xFFB4B4B4;
    int i, theme = currentTheme();

    menuSet = (menuSet + 1) % SETS;
    boxCount = letterCount = 0;

    box(MENU_X - 1, MENU_Y - 1, MENU_W + 2, ROWS * ROW_H + 60, 0x60FFFFFF);
    box(MENU_X, MENU_Y, MENU_W, ROWS * ROW_H + 58, 0xE6181818);
    words(MENU_X + 10, MENU_Y + 4, "PrismXMB", white);

    for (i = 0; i < ROWS; i++) {
        int y = MENU_Y + 22 + i * ROW_H;
        int x = MENU_X + 104;
        u32 ink = i == menuRow ? white : grey;

        if (i == menuRow) box(MENU_X + 4, y, MENU_W - 8, ROW_H, 0xFF7A4A20);
        words(MENU_X + 10, y, rowName[i], ink);

        if (i >= ROW_SKY_TOP && i <= ROW_ICONS) {
            u32 c = color[i - ROW_SKY_TOP];
            if (c == KEEP) {
                words(x, y, i == ROW_SKY_MIDDLE && color[SKY_TOP] != KEEP ? "Automatic" : "Original", ink);
            } else {
                int hue, sat, bright, k;
                rgbToHsv(c, &hue, &sat, &bright);
                box(x, y + 1, 22, 12, white);
                box(x + 1, y + 2, 20, 10, toAbgr(c, 255));
                for (k = 0; k < 12; k++)
                    box(x + 30 + k * 8, y + 4, 8, 6, toAbgr(hsvToRgb(k * 30, 90, 90), 255));
                box(x + 29 + hue * 96 / 360, y + 2, 3, 10, white);
            }
        } else if (i == ROW_HEIGHT || i == ROW_SPEED) {
            int k, value = i == ROW_HEIGHT ? waveHeight : waveSpeed;
            for (k = 0; k < 10; k++)
                box(x + k * 12, y + 3, 10, 8, k < value ? ink : 0xFF505050);
        } else {
            const char *s = i == ROW_SHAPE ? shapeName[shape] :
                            i == ROW_MOTION ? motionName[motion] :
                            i == ROW_EFFECT ? effectName[effect] :
                            i == ROW_RAINBOW ? rainbowName[rainbow] :
                            theme == -1 ? "Original" : theme == -2 ? "My own" : themes[theme].name;
            words(x, y, "<", ink);
            words(x + 14, y, s, ink);
            words(x + 14 + wordsWidth(s) + 6, y, ">", ink);
        }
    }

    i = MENU_Y + 25 + ROWS * ROW_H;
    if (menuRow >= ROW_SKY_TOP && menuRow <= ROW_ICONS) {
        words(MENU_X + 10, i, "Left/Right: color   L/R: dark/light", grey);
        words(MENU_X + 10, i + 14, "Square: pale/strong   Triangle: reset", grey);
    } else {
        words(MENU_X + 10, i, "Up/Down: move   Left/Right: change", grey);
        words(MENU_X + 10, i + 14, menuRow == ROW_THEME ? "Triangle: surprise me!   Circle: save" :
              "Circle: save and close", grey);
    }

    sceKernelDcacheWritebackRange(boxPoints[menuSet], sizeof(boxPoints[0]));
    sceKernelDcacheWritebackRange(letterPoints[menuSet], sizeof(letterPoints[0]));

    pafDisable(GU_LIGHTING);
    pafDisable(GU_TEXTURE_2D);
    pafEnable(GU_BLEND);
    pafBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    pafShadeModel(GU_SMOOTH);
    pafDrawArray(GU_SPRITES, POINT_FORMAT, boxCount, 0, boxPoints[menuSet]);

    pafEnable(GU_TEXTURE_2D);
    pafTexMode(GU_PSM_4444, 0, 0, 0);
    pafTexImage(0, 256, 64, 256, fontPicture);
    pafTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    pafTexFilter(GU_NEAREST, GU_NEAREST);
    pafDrawArray(GU_SPRITES, TEXPOINT_FORMAT, letterCount, 0, letterPoints[menuSet]);
}

/* Change one color. "step" moves it around the rainbow. */
static void editColor(int which, int step, int brighter, int stronger)
{
    static const u32 start[COLORS] = { 0x0A3C78, 0x0A6198, 0x0A86B8, 0x2C8FA8, 0xFFE070, 0x80E0FF };
    static int hue, sat, bright, lastWhich = -1;
    static u32 lastColor;

    if (color[which] == KEEP) {
        if (which <= SKY_BOTTOM) {              /* the sky needs a top and a bottom */
            if (color[SKY_TOP] == KEEP) color[SKY_TOP] = start[SKY_TOP];
            if (color[SKY_BOTTOM] == KEEP) color[SKY_BOTTOM] = start[SKY_BOTTOM];
            if (which == SKY_MIDDLE) color[SKY_MIDDLE] = middleColor();
        } else {
            color[which] = start[which];        /* first touch: a nice starting color */
        }
        return;
    }
    if (lastWhich != which || lastColor != color[which]) rgbToHsv(color[which], &hue, &sat, &bright);

    if (step && sat < 20) sat = 60;             /* white and grey have no hue to move */
    if (step && bright < 20) bright = 40;
    hue = (hue + step + 360) % 360;
    bright += brighter;
    if (bright > 100) bright = 100;
    if (bright < 0) bright = 0;
    if (stronger) sat = sat >= 95 ? 0 : sat >= 70 ? 100 : sat >= 45 ? 75 : sat >= 20 ? 50 : 25;

    color[which] = hsvToRgb(hue, sat, bright);
    lastWhich = which;
    lastColor = color[which];
}

/* Back to the XMB's own color. */
static void resetColor(int which)
{
    color[which] = KEEP;
    if (which == SKY_TOP || which == SKY_BOTTOM) color[SKY_TOP] = color[SKY_MIDDLE] = color[SKY_BOTTOM] = KEEP;
}

static int moved(int value, int step, int max)
{
    value += step;
    return value < 0 ? 0 : value > max ? max : value;
}

/* The menu's own buttons. "pressed" = pushed just now, or held and repeating. */
static void menuButtons(u32 pressed)
{
    int step = (pressed & PSP_CTRL_RIGHT) ? 1 : (pressed & PSP_CTRL_LEFT) ? -1 : 0;

    if (pressed & PSP_CTRL_DOWN) menuRow = (menuRow + 1) % ROWS;
    if (pressed & PSP_CTRL_UP) menuRow = (menuRow + ROWS - 1) % ROWS;

    if (menuRow >= ROW_SKY_TOP && menuRow <= ROW_ICONS) {
        int brighter = (pressed & PSP_CTRL_RTRIGGER) ? 5 : (pressed & PSP_CTRL_LTRIGGER) ? -5 : 0;
        int stronger = (pressed & PSP_CTRL_SQUARE) != 0;
        if (pressed & PSP_CTRL_TRIANGLE) resetColor(menuRow - ROW_SKY_TOP);
        else if (step || brighter || stronger) editColor(menuRow - ROW_SKY_TOP, step * 6, brighter, stronger);
    } else if (menuRow == ROW_THEME && (pressed & PSP_CTRL_TRIANGLE)) {
        surprise();
    } else if (step) {
        int t;
        switch (menuRow) {
        case ROW_THEME:
            t = currentTheme();
            if (t == -2) t = step > 0 ? -1 : 0;
            t += step;
            if (t < -1) t = THEMES - 1;
            if (t >= THEMES) t = -1;
            useTheme(t);
            break;
        case ROW_HEIGHT:   waveHeight = moved(waveHeight, step, 10); break;
        case ROW_SPEED:    waveSpeed = moved(waveSpeed, step, 10); break;
        case ROW_SHAPE:    shape = (shape + step + SHAPES) % SHAPES; break;
        case ROW_MOTION:   motion = (motion + step + MOTIONS) % MOTIONS; break;
        case ROW_EFFECT:   effect = (effect + step + EFFECTS) % EFFECTS; break;
        case ROW_RAINBOW:  rainbow = (rainbow + step + 5) % 5; break;
        }
    }
}

/* ---------- 7. SAVING AND LOADING ---------- */

static char fileText[4096];

static int sameWord(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

/* Cuts spaces off both ends. */
static char *trim(char *s)
{
    char *end;
    while (*s == ' ' || *s == '\t') s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) *--end = 0;
    return s;
}

/* "0A86B8" (or "#0A86B8") to a number. Anything else means "keep the original". */
static u32 readColor(const char *s)
{
    u32 value = 0;
    int i;
    if (*s == '#') s++;
    for (i = 0; i < 6; i++) {
        char c = s[i];
        value <<= 4;
        if (c >= '0' && c <= '9') value |= c - '0';
        else if (c >= 'a' && c <= 'f') value |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') value |= c - 'A' + 10;
        else return KEEP;
    }
    return s[6] == 0 ? value : KEEP;
}

static int readNumber(const char *s, int max, int normal)
{
    int value = 0;
    if (*s < '0' || *s > '9') return normal;
    while (*s >= '0' && *s <= '9' && value < 1000) value = value * 10 + *s++ - '0';
    return value > max ? max : value;
}

static void addRename(char *line)
{
    char *to = strchr(line, '>');
    int i;
    if (to == NULL || renames >= RENAMES) return;
    *to++ = 0;
    line = trim(line);
    to = trim(to);
    if (*line == 0 || *to == 0 || strlen(line) >= WORDS || strlen(to) >= WORDS) return;
    strcpy(renameFrom[renames], line);
    strcpy(renameTo[renames], to);
    for (i = 0; to[i]; i++) renameWide[renames][i] = (unsigned char)to[i] < 127 ? to[i] : '?';
    renameWide[renames][i] = 0;
    renames++;
}

static void loadSettings(void)
{
    SceUID file = sceIoOpen(SETTINGS_FILE, PSP_O_RDONLY, 0777);
    char *line, *next;
    int size;

    if (file < 0) file = sceIoOpen(OLD_SETTINGS, PSP_O_RDONLY, 0777);
    if (file < 0) return;           /* no file yet: everything stays original */
    size = sceIoRead(file, fileText, sizeof(fileText) - 1);
    sceIoClose(file);
    if (size <= 0) return;
    fileText[size] = 0;

    for (line = fileText; line != NULL; line = next) {
        char *value;
        int i;

        next = strchr(line, '\n');
        if (next != NULL) *next++ = 0;
        line = trim(line);
        value = strchr(line, '=');
        if (line[0] == '#' || value == NULL) continue;
        *value++ = 0;
        line = trim(line);
        value = trim(value);

        for (i = 0; i < COLORS; i++) if (sameWord(line, colorKey[i])) color[i] = readColor(value);
        if (sameWord(line, "wave_height")) waveHeight = readNumber(value, 10, 10);
        if (sameWord(line, "wave_speed")) waveSpeed = readNumber(value, 10, 5);
        if (sameWord(line, "sky_shape")) shape = readNumber(value, SHAPES - 1, DOWN);
        if (sameWord(line, "sky_motion")) motion = readNumber(value, MOTIONS - 1, STILL);
        if (sameWord(line, "effect")) effect = readNumber(value, EFFECTS - 1, NOTHING);
        if (sameWord(line, "sparkles")) effect = readNumber(value, SNOW, NOTHING);      /* version 1 */
        if (sameWord(line, "rainbow")) rainbow = readNumber(value, 4, 0);
        if (sameWord(line, "rename")) addRename(value);
    }

    /* the sky needs both a top and a bottom */
    if (color[SKY_TOP] == KEEP) color[SKY_TOP] = color[SKY_BOTTOM];
    if (color[SKY_BOTTOM] == KEEP) color[SKY_BOTTOM] = color[SKY_TOP];
    if (color[SKY_TOP] == KEEP) color[SKY_MIDDLE] = KEEP;
}

static int textLength;

static void put(const char *s)
{
    while (*s && textLength < (int)sizeof(fileText)) fileText[textLength++] = *s++;
}

static void putNumber(const char *name, int value)
{
    char digits[3] = { 0, 0, 0 };
    if (value >= 10) {
        digits[0] = '0' + value / 10;
        digits[1] = '0' + value % 10;
    } else {
        digits[0] = '0' + value;
    }
    put(name);
    put(" = ");
    put(digits);
    put("\r\n");
}

static void saveSettings(void)
{
    SceUID file;
    int i, k;

    textLength = 0;
    put("# PrismXMB settings. Colors are RRGGBB, or: original\r\n");
    for (i = 0; i < COLORS; i++) {
        char hex[7];
        for (k = 0; k < 6; k++) hex[k] = "0123456789ABCDEF"[(color[i] >> (20 - k * 4)) & 15];
        hex[6] = 0;
        put(colorKey[i]);
        put(" = ");
        put(color[i] == KEEP ? "original" : hex);
        put("\r\n");
    }
    put("# 0 to 10, 10 is normal\r\n");
    putNumber("wave_height", waveHeight);
    put("# 0 to 10, 5 is normal\r\n");
    putNumber("wave_speed", waveSpeed);
    put("# 0 down, 1 across, 2 diagonal, 3 glow\r\n");
    putNumber("sky_shape", shape);
    put("# 0 still, 1 flow, 2 breathe, 3 color drift\r\n");
    putNumber("sky_motion", motion);
    put("# 0 off, 1 stars, 2 snow, 3 rain, 4 bubbles, 5 fireflies, 6 hearts, 7 petals, 8 comets, 9 code rain\r\n");
    putNumber("effect", effect);
    put("# 0 off, 1 text, 2 icons, 3 waves, 4 everything\r\n");
    putNumber("rainbow", rainbow);
    put("# Other words in the menu, like this (without the #):\r\n");
    put("# rename = Game > My Games\r\n");
    for (i = 0; i < renames; i++) {
        put("rename = ");
        put(renameFrom[i]);
        put(" > ");
        put(renameTo[i]);
        put("\r\n");
    }

    file = sceIoOpen(SETTINGS_FILE, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (file < 0) return;
    sceIoWrite(file, fileText, textLength);
    sceIoClose(file);
}

/* Saving is slow, so it has its own thread and the XMB never has to wait. */
static int saver(SceSize args, void *argp)
{
    for (;;) {
        sceKernelSleepThread();         /* sleep until the menu closes */
        saveSettings();
    }
    return 0;
}

/* ---------- 8. OUR HOOKS ---------- */

static int drawing;     /* what myDrawPicture is drawing: 1 = icon, 0 = something else */

static int looksLikeAddress(u32 value)
{
    return value >= 0x08800000 && value < 0x0C000000 && (value & 3) == 0;
}

/* Is this the XMB's own colored background? */
static int isBackground(void *widget)
{
    u32 name = ((u32 *)widget)[1];
    if (name < 0x08800000 || name >= 0x0C000000) return 0;
    return strcmp((const char *)name, "default_theme_plane") == 0;
}

/*
 * Is this picture an icon that we may color? The XMB's icons use a table of
 * 256 colors (type 5). Photos and most game pictures don't, and a game's own
 * icon is 144 x 80. Those must keep their real colors. Shadows are type 11.
 */
static int isIcon(u32 *painter)
{
    u32 style = painter[2], picture = painter[25];
    int width, height;

    if (!looksLikeAddress(style) || !looksLikeAddress(picture)) return 0;
    if (((unsigned short *)style)[4] == 11) return 0;
    if (((u32 *)picture)[2] != 5) return 0;
    width = ((short *)picture)[12];
    height = ((short *)picture)[13];
    return !(width >= 144 && height >= 80);
}

static int myDrawPicture(void *painter, void *widget, Vec4 *shade)
{
    int result;

    if (isBackground(widget)) {
        result = realDrawPicture(painter, widget, shade);
        if (result == 0 && (color[SKY_TOP] != KEEP || effect)) {
            float alpha = shade->w * ((Vec4 *)painter)[4].w * ((float *)painter)[4];
            int a = alpha >= 1.0f ? 255 : alpha <= 0.0f ? 0 : (int)(alpha * 255.0f);
            if (color[SKY_TOP] != KEEP) drawSky(a);
            if (effect) drawEffect(a);
        }
        return result;
    }
    drawing = isIcon(painter);
    result = realDrawPicture(painter, widget, shade);
    drawing = 0;
    return result;
}

static void mySetColor(u32 abgr)
{
    u32 caller = (u32)__builtin_return_address(0);      /* who called us? */
    u32 c;

    if (caller == textCaller) {
        c = currentColor(TEXT);
        if (c != KEEP) abgr = tint(abgr, c);
    } else if (caller == pictureCaller && drawing) {
        c = currentColor(ICONS);
        if (c != KEEP) abgr = tint(abgr, c);
    }
    realSetColor(abgr);
}

/* The numbers paf uses for the waves' settings */
#define WAVE_COLOR_1  53
#define WAVE_COLOR_2  54
#define WAVE_HEIGHT   56
#define WAVE_SPEED    57

/*
 * Gives the waves one new value. The XMB's own value is remembered first, and
 * again if the XMB changes it (new month, other theme), so we can put it back.
 */
static void waveStyle(void *widget, int which, int style, int change, const Vec4 *wanted, float times)
{
    static Vec4 original[4], ours[4];
    static int known[4];
    Vec4 now, next;

    if (pafGetStyle(widget, style, &now) < 0) return;
    if (!known[which] || memcmp(&now, &ours[which], sizeof(now)) != 0) original[which] = now;
    known[which] = 1;

    next = original[which];
    if (change && wanted != NULL) {         /* a color: keep the original see-through part */
        next.x = wanted->x;
        next.y = wanted->y;
        next.z = wanted->z;
    } else if (change) {                    /* a size or speed */
        next.x *= times;
    }
    pafSetStyle(widget, style, &next);
    pafGetStyle(widget, style, &ours[which]);
}

static int myDrawWaves(int a, int b, int c, int d, int e, int f, int g, int h)
{
    void *widget = (void *)((u32 *)a)[1];

    if (widget != NULL) {
        u32 rgb = currentColor(WAVES);
        Vec4 v;
        v.x = ((rgb >> 16) & 255) / 255.0f;
        v.y = ((rgb >> 8) & 255) / 255.0f;
        v.z = (rgb & 255) / 255.0f;
        v.w = 1.0f;
        waveStyle(widget, 0, WAVE_COLOR_1, rgb != KEEP, &v, 0);
        waveStyle(widget, 1, WAVE_COLOR_2, rgb != KEEP, &v, 0);
        waveStyle(widget, 2, WAVE_HEIGHT, waveHeight != 10, NULL, waveHeight / 10.0f);
        waveStyle(widget, 3, WAVE_SPEED, waveSpeed != 5, NULL, waveSpeed / 5.0f);
    }
    return realDrawWaves(a, b, c, d, e, f, g, h);
}

static void myFinishFrame(void)
{
    frame++;
    if (menuOpen) drawMenu();
    realFinishFrame();
}

static unsigned short *myGetText(void *resource, char *name)
{
    unsigned short *text = realGetText(resource, name);
    int i, k;

    if (text != NULL) {
        for (i = 0; i < renames; i++) {
            const char *from = renameFrom[i];
            for (k = 0; from[k] && text[k] == (unsigned char)from[k]; k++);
            if (from[k] == 0 && text[k] == 0) return renameWide[i];
        }
    }
    return text;
}

#define OUR_BUTTONS (PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT | \
                     PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_CROSS | PSP_CTRL_CIRCLE | \
                     PSP_CTRL_SQUARE | PSP_CTRL_TRIANGLE | PSP_CTRL_START | PSP_CTRL_SELECT)

static int myReadButtons(SceCtrlData *pad, int count)
{
    static u32 before = 0;
    static int held = 0, repeat = 0, waitForRelease = 0;
    const u32 both = PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER;
    int result = realReadButtons(pad, count);
    u32 now, pressed;
    int i;

    if (result <= 0 || pad == NULL) return result;
    now = pad[0].Buttons & OUR_BUTTONS;

    if (!menuOpen && !waitForRelease) {
        held = now == both ? held + 1 : 0;
        if (held < HOLD_FRAMES) return result;      /* the normal case: do nothing */
        held = 0;
        menuOpen = 1;
        waitForRelease = 1;
    }

    if (waitForRelease) {
        if (now == 0) waitForRelease = 0;
        before = now;
    } else {
        pressed = now & ~before;
        repeat = (now && now == before) ? repeat + 1 : 0;
        if (repeat > 20 && repeat % 4 == 0)
            pressed = now & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_UP | PSP_CTRL_DOWN | both);
        before = now;
        if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_CROSS | PSP_CTRL_START)) {
            menuOpen = 0;
            waitForRelease = 1;
            sceKernelWakeupThread(saverThread);
        } else {
            menuButtons(pressed);
        }
    }

    for (i = 0; i < result && i < count; i++) {     /* the XMB sees no buttons now */
        pad[i].Buttons &= ~OUR_BUTTONS;
        pad[i].Lx = pad[i].Ly = 128;
    }
    return result;
}

/* ---------- 9. PUTTING THE HOOKS IN ---------- */

/* PSP machine code: "jal" calls a function, "j" jumps to one. */
#define IS_J(code)        (((code) >> 26) == 2)
#define JUMP_TARGET(code) (((code) & 0x03FFFFFF) << 2)
#define MAKE_J(func)      (0x08000000 | (((u32)(func) >> 2) & 0x03FFFFFF))
#define MAKE_JAL(func)    (0x0C000000 | (((u32)(func) >> 2) & 0x03FFFFFF))
#define CODE_JR_RA        0x03E00008
#define IS_SYSCALL(code)  (((code) & 0xFC00003F) == 0x0000000C)

/* Can this instruction be moved somewhere else? Jumps and branches can't. */
static int canMove(u32 code)
{
    u32 op = code >> 26, kind = code & 63;

    if (op == 0) return kind != 8 && kind != 9;                     /* jr, jalr */
    if ((op >= 1 && op <= 7) || (op >= 20 && op <= 23)) return 0;   /* jumps, branches */
    if (op >= 16 && op <= 18 && ((code >> 21) & 31) == 8) return 0; /* more branches */
    return 1;
}

/* Our link to a paf function is a jump, so it tells us where the real one is. */
static u32 *realAddress(void *link)
{
    u32 code = *(u32 *)link;
    return IS_J(code) ? (u32 *)JUMP_TARGET(code) : NULL;
}

/* If another plugin hooked this function first, follow its jump. */
static u32 *findStart(u32 *function)
{
    int i;
    for (i = 0; i < 8 && IS_J(function[0]) && function[1] == 0; i++)
        function = (u32 *)JUMP_TARGET(function[0]);
    return function;
}

/*
 * Makes a function start with a jump to ours. The two instructions we write
 * over are saved in "saved", followed by a jump back, so the real function
 * still works. Returns the address to call for the real function.
 */
static void *hookStart(u32 *function, void *ours, u32 *saved)
{
    saved[0] = function[0];
    saved[1] = function[1];
    saved[2] = MAKE_J(function + 2);
    saved[3] = 0;
    function[0] = MAKE_J(ours);
    function[1] = 0;
    return saved;
}

/* Finds the XMB's link to "read the buttons" in its list of borrowed functions. */
static u32 *findButtonLink(SceModule *xmb)
{
    const u32 readButtons = 0xC6395C03;     /* vshCtrlReadBufferPositive */
    u32 at = (u32)xmb->stub_top, end = at + xmb->stub_size;

    while (at + 20 <= end) {
        SceLibraryStubTable *lib = (SceLibraryStubTable *)at;
        if (lib->len < 5) return NULL;
        if (lib->libname != NULL && strcmp(lib->libname, "sceVshBridge") == 0) {
            int i;
            for (i = 0; i < lib->stubcount; i++)
                if (((u32 *)lib->nidtable)[i] == readButtons) return (u32 *)lib->stubtable + i * 2;
        }
        at += lib->len * 4;
    }
    return NULL;
}

static int patched = 0;

static void patchXmb(SceModule *xmb)
{
    static u32 savedColor[4], savedPicture[4], savedWaves[4], savedFrame[4], savedText[4], savedButtons[4];
    u32 *setColor = realAddress(pafSetColor);
    u32 *picture = realAddress(pafDrawPicture);
    u32 *finish = realAddress(pafFinishFrame);
    u32 *getText = realAddress(pafGetText);
    u32 *buttons = findButtonLink(xmb);
    u32 *waves = NULL, *code;
    int colorCalls = 0, waveCount = 0;

    if (!setColor || !picture || !finish || !getText || !buttons) return;
    if (!realAddress(pafSetStyle) || !realAddress(pafGetStyle) || !realAddress(pafDrawArray)) return;

    /* All the code we need sits between these two functions. */
    if (setColor <= picture || setColor - picture > 0x40000) return;

    /* Look through it for the places that set a color, and for the waves. */
    for (code = picture; code < setColor; code++) {
        if (code[0] == MAKE_JAL(setColor)) {
            /* paf does this in 9 places. The 1st is for pictures, the 6th for letters. */
            colorCalls++;
            if (colorCalls == 1) pictureCaller = (u32)(code + 2);
            if (colorCalls == 6) textCaller = (u32)(code + 2);
        }
        if (code[0] == 0x27BDFEC0 && code[1] == 0xAFBF0108) {   /* how the wave code starts */
            waves = code;
            waveCount++;
        }
    }

    /* Anything not as expected? Then change nothing at all. */
    if (colorCalls != 9 || waveCount != 1) return;
    if (pictureCaller < (u32)picture || pictureCaller > (u32)picture + 0x278) return;

    getText = findStart(getText);
    if (!canMove(setColor[0]) || !canMove(setColor[1])) return;
    if (!canMove(picture[0]) || !canMove(picture[1])) return;
    if (!canMove(finish[0]) || !canMove(finish[1])) return;
    if (!canMove(getText[0]) || !canMove(getText[1])) return;

    /* The button link is either "return + system call" or a jump. */
    if (buttons[0] == CODE_JR_RA && IS_SYSCALL(buttons[1])) {
        savedButtons[0] = buttons[0];
        savedButtons[1] = buttons[1];
    } else if (IS_J(buttons[0])) {
        savedButtons[0] = buttons[0];
        savedButtons[1] = 0;
    } else {
        return;
    }
    realReadButtons = (void *)savedButtons;
    buttons[0] = MAKE_J(myReadButtons);
    buttons[1] = 0;

    realSetColor = hookStart(setColor, mySetColor, savedColor);
    realDrawPicture = hookStart(picture, myDrawPicture, savedPicture);
    realDrawWaves = hookStart(waves, myDrawWaves, savedWaves);
    realFinishFrame = hookStart(finish, myFinishFrame, savedFrame);
    if (renames > 0) realGetText = hookStart(getText, myGetText, savedText);
    patched = 1;

    /* The CPU keeps copies of code in its cache. Make it read our changes. */
    sceKernelDcacheWritebackAll();
    sceKernelIcacheInvalidateAll();
}

static STMOD_HANDLER previousHandler;

/* Custom firmware calls this just before any module starts. */
static int onModuleStart(SceModule *module)
{
    int result = previousHandler ? previousHandler(module) : 0;     /* be a good guest */

    if (!patched && strcmp(module->modname, "vsh_module") == 0) patchXmb(module);
    return result;
}

/* ---------- 10. START AND STOP ---------- */

int module_start(SceSize args, void *argp)
{
    int i;

    /* Unpack the letters: white, with 16 levels of see-through. */
    for (i = 0; i < 256 * 64; i++) {
        int level = (i & 1) ? fontPixels[i / 2] >> 4 : fontPixels[i / 2] & 15;
        fontPicture[i] = (level << 12) | 0x0FFF;
    }
    sceKernelDcacheWritebackRange(fontPicture, sizeof(fontPicture));
    for (i = 0; i < 128 * 16; i++)
        shapePicture[i] = (pictureAlpha((i & 127) / 16, i & 15, i / 128) << 12) | 0x0FFF;
    sceKernelDcacheWritebackRange(shapePicture, sizeof(shapePicture));

    loadSettings();

    saverThread = sceKernelCreateThread("PrismSaver", saver, 0x40, 0x1000, 0, NULL);
    if (saverThread >= 0) sceKernelStartThread(saverThread, 0, NULL);

    previousHandler = sctrlHENSetStartModuleHandler(onModuleStart);
    return 0;
}

int module_stop(SceSize args, void *argp)
{
    return 0;
}
