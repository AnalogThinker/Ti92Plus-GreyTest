// ============================================================================
//  GREYTEST v1.0.0  -  4-level greyscale CRT-style test card for the TI-92 Plus
//  TIGCC (GCC4TI) - Motorola 68000 @ 10 MHz - 240x128 LCD
//
//  Pages (ENTER / RIGHT / + = next,  LEFT / - = previous,  1..6 = jump):
//    1  Master test card   : crosshatch, circle, IRE wedge, bar blocks
//    2  IRE step wedge     : 13 steps + native 4 levels + PLUGE (black/white)
//    3  Geometry           : grid, circles, diagonals, corner circles
//    4  Gradients          : 49-level ordered-dither ramps, vertical ramp, spot
//    5  Resolution         : multiburst (V and H), checkerboards 8/4/2/1 px
//    6  Flat field         : UP / DOWN steps the whole screen through 13 levels
//  ESC exits; the original screen is saved on entry and restored on exit.
//
//  Grey model: the TIGCC gray library gives 4 real shades using two planes.
//  Luminance in this program is 0..48 ("v"):
//      0 = black (0 IRE)   16 = dark grey (33 IRE)
//     32 = light grey (67 IRE)   48 = white (100 IRE)
//  Values in between are produced with a 4x4 Bayer ordered dither between the
//  two nearest real shades (49 apparent levels, 13 labelled IRE steps).
// ============================================================================

#define USE_TI92PLUS
#define MIN_AMS 100

#include <tigcclib.h>

#define W    240
#define H    128
#define BPR  30            // bytes per LCD row (240 / 8)

#define V_BLACK 0
#define V_DGREY 16
#define V_LGREY 32
#define V_WHITE 48

#define NPAGES 6

// If the two mid greys ever appear swapped on your unit, set this to 1.
#define SWAP_MIDTONES 0

static unsigned char *DP;  // dark plane
static unsigned char *LP;  // light plane
static short fieldlv = 12; // flat-field level (0..12) on page 6

// 4x4 Bayer matrix
static const unsigned char bay[4][4] = {
    { 0,  8,  2, 10},
    {12,  4, 14,  6},
    { 3, 11,  1,  9},
    {15,  7, 13,  5}
};

// ---------------------------------------------------------------------------
//  Tiny 3x5 font (A-Z, 0-9, a few symbols)
// ---------------------------------------------------------------------------
typedef struct { char c; unsigned char r[5]; } GLYPH;

static const GLYPH font[] = {
    {' ',{0,0,0,0,0}}, {'0',{7,5,5,5,7}}, {'1',{2,6,2,2,7}}, {'2',{7,1,7,4,7}},
    {'3',{7,1,7,1,7}}, {'4',{5,5,7,1,1}}, {'5',{7,4,7,1,7}}, {'6',{7,4,7,5,7}},
    {'7',{7,1,1,2,2}}, {'8',{7,5,7,5,7}}, {'9',{7,5,7,1,7}},
    {'A',{2,5,7,5,5}}, {'B',{6,5,6,5,6}}, {'C',{3,4,4,4,3}}, {'D',{6,5,5,5,6}},
    {'E',{7,4,6,4,7}}, {'F',{7,4,6,4,4}}, {'G',{3,4,5,5,3}}, {'H',{5,5,7,5,5}},
    {'I',{7,2,2,2,7}}, {'J',{1,1,1,5,2}}, {'K',{5,5,6,5,5}}, {'L',{4,4,4,4,7}},
    {'M',{5,7,7,5,5}}, {'N',{6,5,5,5,5}}, {'O',{2,5,5,5,2}}, {'P',{6,5,6,4,4}},
    {'Q',{2,5,5,7,3}}, {'R',{6,5,6,5,5}}, {'S',{3,4,2,1,6}}, {'T',{7,2,2,2,2}},
    {'U',{5,5,5,5,7}}, {'V',{5,5,5,5,2}}, {'W',{5,5,7,7,5}}, {'X',{5,5,2,5,5}},
    {'Y',{5,5,2,2,2}}, {'Z',{7,1,2,4,7}},
    {'%',{5,1,2,4,5}}, {'-',{0,0,7,0,0}}, {'.',{0,0,0,0,2}}, {':',{0,2,0,2,0}},
    {'/',{1,1,2,4,4}}, {'+',{0,2,7,2,0}},
    {0,{0,0,0,0,0}}
};

// ---------------------------------------------------------------------------
//  Pixel / span primitives (write directly into the two grey planes)
// ---------------------------------------------------------------------------

// s: 0 = white, 1 = light grey, 2 = dark grey, 3 = black
static void pxs(short x, short y, short s)
{
    unsigned short o = y * BPR + (x >> 3);
    unsigned char m = 0x80 >> (x & 7);
#if SWAP_MIDTONES
    if (s == 1) s = 2; else if (s == 2) s = 1;
#endif
    if (s & 2) DP[o] |= m; else DP[o] &= ~m;
    if (s & 1) LP[o] |= m; else LP[o] &= ~m;
}

// one pixel at luminance v (0..48), ordered-dithered
static void px(short x, short y, short v)
{
    short d, s;
    if ((unsigned short)x >= W || (unsigned short)y >= H) return;
    if (v < 0) v = 0;
    if (v > 48) v = 48;
    d = 48 - v;
    s = d >> 4;
    if ((d & 15) > bay[y & 3][x & 3]) s++;
    pxs(x, y, s);
}

// horizontal span, byte-wise fast path (dither pattern is 4-periodic, so one
// byte pattern fits every aligned byte of the row)
static void span(short x, short y, short w, short v)
{
    short x1, d, s, f, k, o;
    unsigned char n, M, dd, ll, m;
    unsigned char ds0, ds1, ls0, ls1;

    if ((unsigned short)y >= H) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > W) w = W - x;
    if (w <= 0) return;
    if (v < 0) v = 0;
    if (v > 48) v = 48;

    d = 48 - v;
    s = d >> 4;
    f = d & 15;
    n = 0;
    for (k = 0; k < 4; k++)
        if (f > bay[y & 3][k]) n |= (8 >> k);
    M = (n << 4) | n;

#if SWAP_MIDTONES
    {
        short s0 = s, s1 = s + 1;
        if (s0 == 1) s0 = 2; else if (s0 == 2) s0 = 1;
        if (s1 == 1) s1 = 2; else if (s1 == 2) s1 = 1;
        ds0 = (s0 & 2) ? 0xFF : 0;  ls0 = (s0 & 1) ? 0xFF : 0;
        ds1 = (s1 & 2) ? 0xFF : 0;  ls1 = (s1 & 1) ? 0xFF : 0;
    }
#else
    ds0 = (s & 2) ? 0xFF : 0;        ls0 = (s & 1) ? 0xFF : 0;
    ds1 = ((s + 1) & 2) ? 0xFF : 0;  ls1 = ((s + 1) & 1) ? 0xFF : 0;
#endif
    dd = (ds0 & ~M) | (ds1 & M);
    ll = (ls0 & ~M) | (ls1 & M);

    x1 = x + w;
    while (x < x1) {
        o = y * BPR + (x >> 3);
        if ((x & 7) == 0 && x1 - x >= 8) {
            DP[o] = dd;
            LP[o] = ll;
            x += 8;
        } else {
            m = 0x80 >> (x & 7);
            if (dd & m) DP[o] |= m; else DP[o] &= ~m;
            if (ll & m) LP[o] |= m; else LP[o] &= ~m;
            x++;
        }
    }
}

static void fill(short x, short y, short w, short h, short v)
{
    short j;
    for (j = y; j < y + h; j++) span(x, j, w, v);
}

static void hl(short x, short y, short w, short v) { span(x, y, w, v); }
static void vl(short x, short y, short h, short v) { short j; for (j = y; j < y + h; j++) px(x, j, v); }

static void frame(short x, short y, short w, short h, short v)
{
    hl(x, y, w, v);
    hl(x, y + h - 1, w, v);
    vl(x, y, h, v);
    vl(x + w - 1, y, h, v);
}

static void line(short x0, short y0, short x1, short y1, short v)
{
    short dx = abs(x1 - x0), dy = -abs(y1 - y0);
    short sx = (x0 < x1) ? 1 : -1, sy = (y0 < y1) ? 1 : -1;
    short err = dx + dy, e2;
    for (;;) {
        px(x0, y0, v);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void circle(short cx, short cy, short r, short v)
{
    short x = r, y = 0, e = 1 - r;
    while (x >= y) {
        px(cx + x, cy + y, v); px(cx - x, cy + y, v);
        px(cx + x, cy - y, v); px(cx - x, cy - y, v);
        px(cx + y, cy + x, v); px(cx - y, cy + x, v);
        px(cx + y, cy - x, v); px(cx - y, cy - x, v);
        y++;
        if (e < 0) e += 2 * y + 1;
        else { x--; e += 2 * (y - x) + 1; }
    }
}

// ---------------------------------------------------------------------------
//  Text
// ---------------------------------------------------------------------------
static void chr(short x, short y, char c, short v, short sc)
{
    const GLYPH *g = font;
    short i, j;
    if (c >= 'a' && c <= 'z') c -= 32;
    while (g->c && g->c != c) g++;
    if (!g->c) return;
    for (j = 0; j < 5; j++)
        for (i = 0; i < 3; i++)
            if (g->r[j] & (4 >> i)) fill(x + i * sc, y + j * sc, sc, sc, v);
}

static short tw(const char *s, short sc)
{
    return (short)strlen(s) * 4 * sc - sc;
}

static void text(short x, short y, const char *s, short v, short sc)
{
    for (; *s; s++, x += 4 * sc) chr(x, y, *s, v, sc);
}

static void ctext(short cx, short y, const char *s, short v, short sc)
{
    text(cx - tw(s, sc) / 2, y, s, v, sc);
}

// IRE value (0..100) for step n of 13
static short ire(short n) { return (n * 100 + 6) / 12; }

// ---------------------------------------------------------------------------
//  PAGE 1 - master test card
// ---------------------------------------------------------------------------
static void page_card(void)
{
    short i, x, y;
    static const short bars[4] = {48, 32, 16, 0};

    fill(0, 0, W, H, V_DGREY);                    // 33 IRE background

    // crosshatch, 16x16 px squares, centred on (120,64)
    for (x = 8; x < W; x += 16) vl(x, 0, H, V_LGREY);
    for (y = 0; y < H; y += 16) hl(0, y, W, V_LGREY);
    hl(0, H - 1, W, V_LGREY);
    vl(W - 1, 0, H, V_LGREY);

    // geometry circles
    circle(120, 64, 61, V_WHITE);
    circle(120, 64, 62, V_WHITE);
    circle(120, 64, 32, V_WHITE);

    // title plate
    fill(76, 24, 88, 16, V_BLACK);
    frame(76, 24, 88, 16, V_WHITE);
    ctext(120, 29, "TI-92 PLUS", V_WHITE, 2);

    // centre IRE wedge: 13 steps x 8 px
    fill(64, 44, 112, 40, V_BLACK);
    frame(64, 44, 112, 40, V_WHITE);
    for (i = 0; i < 13; i++) fill(68 + i * 8, 48, 8, 32, i * 4);

    // caption plate
    fill(80, 90, 80, 11, V_BLACK);
    frame(80, 90, 80, 11, V_WHITE);
    ctext(120, 93, "240X128 4-GREY", V_WHITE, 1);

    // left / right bar blocks (native shades)
    fill(4, 6, 48, 116, V_BLACK);
    frame(4, 6, 48, 116, V_WHITE);
    fill(188, 6, 48, 116, V_BLACK);
    frame(188, 6, 48, 116, V_WHITE);
    for (i = 0; i < 4; i++) {
        fill(8 + i * 10, 10, 10, 108, bars[i]);
        fill(192 + i * 10, 10, 10, 108, bars[3 - i]);
    }

    // outer border
    frame(0, 0, W, H, V_WHITE);
    frame(1, 1, W - 2, H - 2, V_WHITE);
}

// ---------------------------------------------------------------------------
//  PAGE 2 - IRE step wedge + PLUGE
// ---------------------------------------------------------------------------
static void page_ire(void)
{
    short i, x;
    char b[12];
    static const short nat[4] = {0, 16, 32, 48};

    fill(0, 0, W, H, V_BLACK);
    ctext(120, 2, "IRE LUMINANCE STEP WEDGE", V_WHITE, 1);

    // 13-step wedge
    frame(2, 10, 236, 44, 24);
    for (i = 0; i < 13; i++) {
        x = 3 + i * 18;
        fill(x, 11, 18, 42, i * 4);
        sprintf(b, "%d", ire(i));
        ctext(x + 9, 56, b, V_WHITE, 1);
    }

    // native 4 levels
    for (i = 0; i < 4; i++) {
        x = 2 + i * 60;
        frame(x - 1, 67, 58, 26, 24);
        fill(x, 68, 56, 24, nat[i]);
    }
    ctext(30,  96, "0 IRE",   V_WHITE, 1);
    ctext(90,  96, "33 IRE",  V_WHITE, 1);
    ctext(150, 96, "67 IRE",  V_WHITE, 1);
    ctext(210, 96, "100 IRE", V_WHITE, 1);
    ctext(30,  102, "BLACK", V_LGREY, 1);
    ctext(90,  102, "DARK",  V_LGREY, 1);
    ctext(150, 102, "LIGHT", V_LGREY, 1);
    ctext(210, 102, "WHITE", V_LGREY, 1);

    // PLUGE: black side (left) and white side (right)
    fill(120, 109, 118, 18, V_WHITE);
    text(4, 111, "PLUGE BLACK", V_WHITE, 1);
    ctext(179, 111, "PLUGE WHITE", V_BLACK, 1);
    for (i = 0; i < 3; i++) {
        fill(8 + i * 36, 118, 28, 8, i * 4);            // 0, 8, 17 IRE
        fill(124 + i * 38, 118, 28, 8, 48 - i * 4);     // 100, 92, 83 IRE
    }
}

// ---------------------------------------------------------------------------
//  PAGE 3 - geometry
// ---------------------------------------------------------------------------
static void page_geom(void)
{
    short x, y;
    static const short cx[4] = {24, 216, 24, 216};
    static const short cy[4] = {16, 16, 112, 112};

    fill(0, 0, W, H, V_BLACK);

    line(0, 0, W - 1, H - 1, 24);
    line(W - 1, 0, 0, H - 1, 24);

    for (x = 8; x < W; x += 16) vl(x, 0, H, V_LGREY);
    for (y = 0; y < H; y += 16) hl(0, y, W, V_LGREY);
    hl(0, H - 1, W, V_LGREY);
    vl(W - 1, 0, H, V_LGREY);
    vl(120, 0, H, V_WHITE);                        // centre cross
    hl(0, 64, W, V_WHITE);

    circle(120, 64, 61, V_WHITE);
    circle(120, 64, 62, V_WHITE);
    circle(120, 64, 32, V_WHITE);
    for (x = 0; x < 4; x++) {
        circle(cx[x], cy[x], 14, V_WHITE);
        circle(cx[x], cy[x], 6, V_WHITE);
    }

    fill(92, 56, 56, 15, V_BLACK);
    frame(92, 56, 56, 15, V_WHITE);
    ctext(120, 61, "GEOMETRY", V_WHITE, 1);

    frame(0, 0, W, H, V_WHITE);
    frame(1, 1, W - 2, H - 2, V_WHITE);
}

// ---------------------------------------------------------------------------
//  PAGE 4 - gradients (ordered-dither, 49 levels)
// ---------------------------------------------------------------------------
static void page_grad(void)
{
    short x, y, v, dx, dy;
    long d2;

    fill(0, 0, W, H, V_BLACK);
    ctext(120, 2, "49-LEVEL DITHERED RAMPS", V_WHITE, 1);

    // two horizontal ramps (up / down)
    for (x = 8; x < 232; x++) {
        v = (short)(((long)(x - 8) * 48 + 111) / 223);
        for (y = 10; y < 34; y++)  px(x, y, v);
        for (y = 38; y < 62; y++)  px(x, y, 48 - v);
    }
    frame(7, 9, 226, 26, 24);
    frame(7, 37, 226, 26, 24);

    ctext(60, 65, "VERTICAL", V_LGREY, 1);
    ctext(178, 65, "SPOT", V_LGREY, 1);

    // vertical ramp
    for (y = 72; y < 122; y++) fill(8, y, 108, 1, 48 - (short)(((long)(y - 72) * 48 + 24) / 49));
    frame(7, 71, 110, 52, 24);

    // spot (radial falloff)
    for (y = 72; y < 122; y++)
        for (x = 124; x < 232; x++) {
            dx = x - 178; dy = y - 97;
            d2 = (long)dx * dx + (long)dy * dy;
            v = 48 - (short)(d2 * 48 / 2916);
            px(x, y, v);
        }
    frame(123, 71, 110, 52, 24);
}

// ---------------------------------------------------------------------------
//  PAGE 5 - resolution
// ---------------------------------------------------------------------------
static void page_res(void)
{
    short i, k, x0, p, half, xx, yy, sz, n, lim;
    char b[12];
    static const short per[6] = {16, 12, 8, 6, 4, 2};
    static const short csz[4] = {8, 4, 2, 1};

    fill(0, 0, W, H, V_BLACK);
    ctext(120, 2, "RESOLUTION", V_WHITE, 1);

    for (k = 0; k < 6; k++) {
        p = per[k];
        half = p / 2;
        x0 = 12 + 36 * k;
        sprintf(b, "%dPX", p);

        // vertical lines (horizontal resolution)
        lim = x0 + 36;
        for (xx = x0, n = 0; xx < lim; xx += half, n++)
            if (!(n & 1)) fill(xx, 10, (xx + half > lim) ? lim - xx : half, 28, V_WHITE);
        ctext(x0 + 18, 41, b, V_LGREY, 1);

        // horizontal lines (vertical resolution)
        lim = 50 + 28;
        for (yy = 50, n = 0; yy < lim; yy += half, n++)
            if (!(n & 1)) fill(x0, yy, 36, (yy + half > lim) ? lim - yy : half, V_WHITE);
        ctext(x0 + 18, 81, b, V_LGREY, 1);
    }

    // checkerboards
    for (i = 0; i < 4; i++) {
        x0 = 8 + i * 58;
        sz = csz[i];
        for (yy = 0; yy < 32; yy += sz)
            for (xx = 0; xx < 48; xx += sz)
                if (((xx / sz) + (yy / sz)) % 2 == 0)
                    fill(x0 + xx, 88 + yy, sz, sz, V_WHITE);
        sprintf(b, "%dPX", sz);
        ctext(x0 + 24, 122, b, V_LGREY, 1);
    }
}

// ---------------------------------------------------------------------------
//  PAGE 6 - flat field
// ---------------------------------------------------------------------------
static void page_field(void)
{
    char b[24];
    short w;
    fill(0, 0, W, H, fieldlv * 4);
    sprintf(b, "%d IRE  UP/DN", ire(fieldlv));
    w = tw(b, 1);
    fill(4, 4, w + 6, 11, V_BLACK);
    frame(4, 4, w + 6, 11, V_WHITE);
    text(7, 7, b, V_WHITE, 1);
}

static void draw_page(short p)
{
    switch (p) {
        case 0: page_card();  break;
        case 1: page_ire();   break;
        case 2: page_geom();  break;
        case 3: page_grad();  break;
        case 4: page_res();   break;
        default: page_field(); break;
    }
}

// ---------------------------------------------------------------------------
//  main
// ---------------------------------------------------------------------------
void _main(void)
{
    void *saved;
    short page = 0, key, redraw;

    saved = malloc(LCD_SIZE);
    if (!saved) {
        DlgMessage("GREYTEST", "Not enough memory", BT_OK, BT_NONE);
        return;
    }

    LCD_save(saved);                       // keep the user's screen

    if (!GrayOn()) {
        free(saved);
        DlgMessage("GREYTEST", "Cannot enable greyscale", BT_OK, BT_NONE);
        return;
    }
    DP = (unsigned char *)GrayGetPlane(DARK_PLANE);
    LP = (unsigned char *)GrayGetPlane(LIGHT_PLANE);

    redraw = 1;
    for (;;) {
        if (redraw) { draw_page(page); redraw = 0; }
        key = ngetchx();

        if (key == KEY_ESC) break;
        else if (key == KEY_ENTER || key == KEY_RIGHT || key == '+') {
            page = (page + 1) % NPAGES; redraw = 1;
        }
        else if (key == KEY_LEFT || key == '-') {
            page = (page + NPAGES - 1) % NPAGES; redraw = 1;
        }
        else if (key >= '1' && key <= '0' + NPAGES) {
            page = key - '1'; redraw = 1;
        }
        else if (page == 5 && key == KEY_UP && fieldlv < 12) {
            fieldlv++; redraw = 1;
        }
        else if (page == 5 && key == KEY_DOWN && fieldlv > 0) {
            fieldlv--; redraw = 1;
        }
    }

    GrayOff();                             // release the grey planes
    LCD_restore(saved);                    // put the original screen back
    free(saved);
    GKeyFlush();
}
