/*
 * SDL 1.2 on SDL3: the part of the SDL 1.2 API that DOSBox uses, for the
 * MS-DOS (DJGPP) build. See SDL.h.
 *
 * Video: SDL_SetVideoMode picks the closest VESA/VGA mode the SDL3 DOS port
 * offers (a fullscreen SDL3 window). The 1.2 screen surface is a surface of
 * exactly the size and depth asked for; SDL_Flip / SDL_UpdateRects copy it
 * (converting if the depths differ) into the window surface, centred when
 * the mode is bigger, and SDL_UpdateWindowSurfaceRects puts it on screen.
 * When the mode matches exactly, the 1.2 screen is the window surface's own
 * memory and nothing is copied twice.
 */
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#ifdef __DJGPP__
#include <dpmi.h>
#endif

#define SDL12_IMPL
#include "SDL.h"

/* ================================================================ surfaces */
typedef struct S12 {
    SDL12_Surface pub;
    SDL12_PixelFormat fmt;
    SDL12_Palette pal;
    SDL12_Color colors[256];
    SDL_Surface *s3;
    void *ownpixels;
} S12;

#define S12_OF(surf) ((S12 *)(surf))
#define S12_OF_FMT(f) ((S12 *)((char *)(f) - offsetof(S12, fmt)))

static char errbuf[512];

static void fill_fmt(S12 *s)
{
    const SDL_PixelFormatDetails *d = SDL_GetPixelFormatDetails(s->s3->format);
    SDL12_PixelFormat *f = &s->fmt;
    memset(f, 0, sizeof(*f));
    f->BitsPerPixel = d->bits_per_pixel;
    f->BytesPerPixel = d->bytes_per_pixel;
    if (SDL_ISPIXELFORMAT_INDEXED(s->s3->format)) {
        f->BitsPerPixel = 8;
        f->BytesPerPixel = 1;
        s->pal.ncolors = 256;
        s->pal.colors = s->colors;
        f->palette = &s->pal;
        f->Rloss = f->Gloss = f->Bloss = f->Aloss = 8;
    } else {
        f->Rmask = d->Rmask; f->Gmask = d->Gmask; f->Bmask = d->Bmask; f->Amask = d->Amask;
        f->Rshift = d->Rshift; f->Gshift = d->Gshift; f->Bshift = d->Bshift; f->Ashift = d->Ashift;
        f->Rloss = 8 - d->Rbits; f->Gloss = 8 - d->Gbits; f->Bloss = 8 - d->Bbits; f->Aloss = 8 - d->Abits;
    }
    f->alpha = 255;
}

static S12 *wrap(SDL_Surface *s3, Uint32 flags)
{
    S12 *s;
    if (!s3) return NULL;
    s = (S12 *)SDL_calloc(1, sizeof(S12));
    if (!s) { SDL_DestroySurface(s3); return NULL; }
    s->s3 = s3;
    if (SDL_ISPIXELFORMAT_INDEXED(s3->format) && !SDL_GetSurfacePalette(s3)) {
        SDL_Palette *p = SDL_CreateSurfacePalette(s3);
        if (p) {
            int i;
            for (i = 0; i < 256; i++) { /* 1.2 starts with a greyscale-ish ramp; any will do */
                s->colors[i].r = s->colors[i].g = s->colors[i].b = (Uint8)i;
            }
        }
    }
    fill_fmt(s);
    s->pub.flags = flags;
    s->pub.format = &s->fmt;
    s->pub.w = s3->w;
    s->pub.h = s3->h;
    s->pub.pitch = (Uint16)s3->pitch;
    s->pub.pixels = s3->pixels;
    s->pub.hwdata = s3;
    s->pub.clip_rect.w = (Uint16)s3->w;
    s->pub.clip_rect.h = (Uint16)s3->h;
    s->pub.refcount = 1;
    if (s->fmt.Amask) s->pub.flags |= SDL12_SRCALPHA;
    else SDL_SetSurfaceBlendMode(s3, SDL_BLENDMODE_NONE);
    return s;
}

static SDL_PixelFormat format_for(int depth, Uint32 R, Uint32 G, Uint32 B, Uint32 A)
{
    if (depth <= 8) return SDL_PIXELFORMAT_INDEX8;
    if (R == 0 && G == 0 && B == 0) {
        switch (depth) {
        case 15: return SDL_PIXELFORMAT_XRGB1555;
        case 16: return SDL_PIXELFORMAT_RGB565;
        case 24: return SDL_PIXELFORMAT_RGB24;
        default: return A ? SDL_PIXELFORMAT_ARGB8888 : SDL_PIXELFORMAT_XRGB8888;
        }
    }
    if (depth == 15) depth = 16;
    return SDL_GetPixelFormatForMasks(depth, R, G, B, A);
}

SDL12_Surface *SDL12_CreateRGBSurface(Uint32 flags, int w, int h, int depth,
                                      Uint32 R, Uint32 G, Uint32 B, Uint32 A)
{
    SDL_PixelFormat pf = format_for(depth, R, G, B, A);
    if (pf == SDL_PIXELFORMAT_UNKNOWN) { SDL12_SetError("Unknown pixel format"); return NULL; }
    S12 *s = wrap(SDL_CreateSurface(w, h, pf), flags & ~SDL12_HWSURFACE);
    if (s && (A == 0)) s->pub.flags &= ~SDL12_SRCALPHA;
    return s ? &s->pub : NULL;
}

SDL12_Surface *SDL12_CreateRGBSurfaceFrom(void *pixels, int w, int h, int depth, int pitch,
                                          Uint32 R, Uint32 G, Uint32 B, Uint32 A)
{
    SDL_PixelFormat pf = format_for(depth, R, G, B, A);
    if (pf == SDL_PIXELFORMAT_UNKNOWN) { SDL12_SetError("Unknown pixel format"); return NULL; }
    S12 *s = wrap(SDL_CreateSurfaceFrom(w, h, pf, pixels, pitch), SDL12_PREALLOC);
    return s ? &s->pub : NULL;
}

static S12 *screen;   /* the 1.2 video surface */

void SDL12_FreeSurface(SDL12_Surface *surf)
{
    S12 *s = S12_OF(surf);
    if (!s || s == screen) return;
    if (--s->pub.refcount > 0) return;
    SDL_DestroySurface(s->s3);
    SDL_free(s->ownpixels);
    SDL_free(s);
}

int  SDL12_LockSurface(SDL12_Surface *s)   { if (s) s->locked++; return 0; }
void SDL12_UnlockSurface(SDL12_Surface *s) { if (s && s->locked) s->locked--; }

static void sync_palette(S12 *s, int first, int n)
{
    SDL_Palette *p = SDL_GetSurfacePalette(s->s3);
    if (!p) return;
    SDL_Color c[256];
    int i;
    for (i = 0; i < n; i++) {
        c[i].r = s->colors[first + i].r; c[i].g = s->colors[first + i].g;
        c[i].b = s->colors[first + i].b; c[i].a = 255;
    }
    SDL_SetPaletteColors(p, c, first, n);
}

static void screen_palette_changed(int first, int n);

int SDL12_SetPalette(SDL12_Surface *surf, int flags, SDL12_Color *colors, int first, int n)
{
    S12 *s = S12_OF(surf);
    if (!s || !s->fmt.palette) return 0;
    if (first < 0) first = 0;
    if (first + n > 256) n = 256 - first;
    if (n <= 0) return 1;
    memcpy(&s->colors[first], colors, n * sizeof(SDL12_Color));
    sync_palette(s, first, n);
    if (s == screen) screen_palette_changed(first, n);
    (void)flags;
    return 1;
}

int SDL12_SetColors(SDL12_Surface *s, SDL12_Color *c, int first, int n)
{
    return SDL12_SetPalette(s, SDL12_LOGPAL | SDL12_PHYSPAL, c, first, n);
}

Uint32 SDL12_MapRGBA(const SDL12_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    if (f->palette) {
        /* nearest palette entry */
        int i, best = 0, bestd = 0x7fffffff;
        for (i = 0; i < f->palette->ncolors; i++) {
            const SDL12_Color *c = &f->palette->colors[i];
            int dr = c->r - r, dg = c->g - g, db = c->b - b;
            int d = dr * dr + dg * dg + db * db;
            if (d < bestd) { bestd = d; best = i; if (!d) break; }
        }
        return (Uint32)best;
    }
    return ((Uint32)(r >> f->Rloss) << f->Rshift) | ((Uint32)(g >> f->Gloss) << f->Gshift) |
           ((Uint32)(b >> f->Bloss) << f->Bshift) | ((((Uint32)(a >> f->Aloss)) << f->Ashift) & f->Amask);
}

Uint32 SDL12_MapRGB(const SDL12_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b)
{
    return SDL12_MapRGBA(f, r, g, b, 255);
}

void SDL12_GetRGB(Uint32 px, const SDL12_PixelFormat *f, Uint8 *r, Uint8 *g, Uint8 *b)
{
    if (f->palette) {
        const SDL12_Color *c = &f->palette->colors[px & 0xff];
        *r = c->r; *g = c->g; *b = c->b;
        return;
    }
    *r = (Uint8)(((px & f->Rmask) >> f->Rshift) << f->Rloss);
    *g = (Uint8)(((px & f->Gmask) >> f->Gshift) << f->Gloss);
    *b = (Uint8)(((px & f->Bmask) >> f->Bshift) << f->Bloss);
}

int SDL12_SetColorKey(SDL12_Surface *surf, Uint32 flag, Uint32 key)
{
    S12 *s = S12_OF(surf);
    SDL_SetSurfaceColorKey(s->s3, (flag & SDL12_SRCCOLORKEY) != 0, key);
    if (flag & SDL12_SRCCOLORKEY) { s->pub.flags |= SDL12_SRCCOLORKEY; s->fmt.colorkey = key; }
    else s->pub.flags &= ~SDL12_SRCCOLORKEY;
    return 0;
}

int SDL12_SetAlpha(SDL12_Surface *surf, Uint32 flag, Uint8 alpha)
{
    S12 *s = S12_OF(surf);
    if (flag & SDL12_SRCALPHA) {
        s->pub.flags |= SDL12_SRCALPHA;
        SDL_SetSurfaceBlendMode(s->s3, SDL_BLENDMODE_BLEND);
        SDL_SetSurfaceAlphaMod(s->s3, s->fmt.Amask ? 255 : alpha);
    } else {
        s->pub.flags &= ~SDL12_SRCALPHA;
        SDL_SetSurfaceBlendMode(s->s3, SDL_BLENDMODE_NONE);
        SDL_SetSurfaceAlphaMod(s->s3, 255);
    }
    s->fmt.alpha = alpha;
    return 0;
}

static SDL_Rect r3(const SDL12_Rect *r) { SDL_Rect o = { r->x, r->y, r->w, r->h }; return o; }

int SDL12_UpperBlit(SDL12_Surface *src, SDL12_Rect *sr, SDL12_Surface *dst, SDL12_Rect *dr)
{
    SDL_Rect a, b;
    if (!src || !dst) return -1;
    if (sr) a = r3(sr);
    if (dr) { b = r3(dr); b.w = sr ? sr->w : src->w; b.h = sr ? sr->h : src->h; }
    if (!SDL_BlitSurface(S12_OF(src)->s3, sr ? &a : NULL, S12_OF(dst)->s3, dr ? &b : NULL)) return -1;
    return 0;
}

int SDL12_FillRect(SDL12_Surface *dst, SDL12_Rect *r, Uint32 color)
{
    SDL_Rect a;
    if (r) a = r3(r);
    return SDL_FillSurfaceRect(S12_OF(dst)->s3, r ? &a : NULL, color) ? 0 : -1;
}

SDL12_Surface *SDL12_DisplayFormat(SDL12_Surface *surf)
{
    S12 *s = S12_OF(surf);
    SDL_PixelFormat pf = screen ? screen->s3->format : SDL_PIXELFORMAT_XRGB8888;
    S12 *n = wrap(SDL_ConvertSurface(s->s3, pf), 0);
    return n ? &n->pub : NULL;
}

/* ================================================================ video */
static SDL_Window *window;
static SDL_Surface *winsurf;
static int scr_ox, scr_oy;           /* where the 1.2 screen sits in the mode */
static SDL12_VideoInfo vinfo;
static SDL12_PixelFormat vinfo_fmt;
static int cursor_shown = 1;
static char caption[128];

/* ---------------------------------------------------------- on-screen message
   DOS has no title bar, so what a program would put there (DOSBox: cycles,
   frameskip, paused) can be shown for a moment in the top-right corner of
   the screen instead: SDL12_DOS_ShowMessage. It is drawn on the window
   surface only, over the program's picture, and put back from the 1.2
   screen surface when it goes. */
static const Uint8 *osd_font;        /* 256 glyphs, 8x16, 1 bit a pixel */
static char osd_text[80];
static Uint64 osd_until;
static int osd_state;                /* 0 none, 1 to draw, 2 on screen */
static SDL_Rect osd_rect;            /* in the window surface */

void SDL12_DOS_SetMessageFont(const Uint8 *font8x16) { osd_font = font8x16; }

void SDL12_DOS_ShowMessage(const char *text, Uint32 ms)
{
    SDL_strlcpy(osd_text, text, sizeof(osd_text));
    osd_until = SDL_GetTicks() + ms;
    osd_state = 1;
}

static void osd_put(int x, int y, Uint32 px)
{
    Uint8 *p;
    if (x < 0 || y < 0 || x >= winsurf->w || y >= winsurf->h) return;
    p = (Uint8 *)winsurf->pixels + y * winsurf->pitch;
    switch (SDL_BYTESPERPIXEL(winsurf->format)) {
    case 1: p[x] = (Uint8)px; break;
    case 2: ((Uint16 *)p)[x] = (Uint16)px; break;
    case 3: p += x * 3; p[0] = (Uint8)px; p[1] = (Uint8)(px >> 8); p[2] = (Uint8)(px >> 16); break;
    default: ((Uint32 *)p)[x] = px; break;
    }
}

/* draws the message into the window surface; doesn't put it on screen */
static void osd_draw(void)
{
    int len = (int)strlen(osd_text), scale, i, gx, gy, sx, sy;
    Uint32 fg, bg, edge;
    if (!winsurf || !osd_font || !len) return;
    scale = winsurf->w >= 1280 ? 2 : 1;
    osd_rect.w = (len * 8 + 12) * scale;
    osd_rect.h = (16 + 8) * scale;
    osd_rect.x = winsurf->w - osd_rect.w - 8 * scale;
    osd_rect.y = 8 * scale;
    if (osd_rect.x < 0) osd_rect.x = 0;
    fg = SDL_MapSurfaceRGB(winsurf, 255, 255, 255);
    bg = SDL_MapSurfaceRGB(winsurf, 0, 0, 128);
    edge = SDL_MapSurfaceRGB(winsurf, 255, 255, 85);
    SDL_FillSurfaceRect(winsurf, &osd_rect, edge);
    {
        SDL_Rect in = { osd_rect.x + scale, osd_rect.y + scale, osd_rect.w - 2 * scale, osd_rect.h - 2 * scale };
        SDL_FillSurfaceRect(winsurf, &in, bg);
    }
    for (i = 0; i < len; i++) {
        const Uint8 *g = osd_font + (Uint8)osd_text[i] * 16;
        for (gy = 0; gy < 16; gy++)
            for (gx = 0; gx < 8; gx++)
                if (g[gy] & (0x80 >> gx))
                    for (sy = 0; sy < scale; sy++)
                        for (sx = 0; sx < scale; sx++)
                            osd_put(osd_rect.x + (6 + i * 8 + gx) * scale + sx,
                                    osd_rect.y + (4 + gy) * scale + sy, fg);
    }
}

/* puts the program's picture back where the message was */
static void osd_erase(void)
{
    SDL_Rect s, d = osd_rect;
    if (!winsurf) return;
    SDL_FillSurfaceRect(winsurf, &d, 0);
    if (screen) {
        s.x = d.x - scr_ox; s.y = d.y - scr_oy; s.w = d.w; s.h = d.h;
        if (s.x < 0) { d.x -= s.x; s.w += s.x; s.x = 0; }
        if (s.y < 0) { d.y -= s.y; s.h += s.y; s.y = 0; }
        if (s.w > 0 && s.h > 0) SDL_BlitSurface(screen->s3, &s, winsurf, &d);
    }
    SDL_UpdateWindowSurfaceRects(window, &osd_rect, 1);
}

/* called often (every event poll): shows a new message, takes an old one away */
static void osd_tick(void)
{
    if (!osd_state || !window || !winsurf) return;
    if (SDL_GetTicks() >= osd_until) {
        if (osd_state == 2) osd_erase();
        osd_state = 0;
        return;
    }
    if (osd_state == 1) {
        if (osd_rect.w) osd_erase();   /* the last message, if any */
        osd_draw();
        SDL_UpdateWindowSurfaceRects(window, &osd_rect, 1);
        osd_state = 2;
    }
}

/* after the program's picture has been copied over: the message on top again */
static int osd_redraw_over(SDL_Rect *out, int k)
{
    if (osd_state != 2) return k;
    osd_draw();
    out[k++] = osd_rect;
    return k;
}

static void osd_mode_changed(void)
{
    if (osd_state) osd_state = 1;
    osd_rect.w = osd_rect.h = 0;
}

static int mode_bpp(const SDL_DisplayMode *m)
{
    return SDL_ISPIXELFORMAT_INDEXED(m->format) ? 8 : (int)SDL_BITSPERPIXEL(m->format);
}

/* bpp 0: any depth, best first */
static const SDL_DisplayMode *pick_mode(int w, int h, int bpp, bool exact_only)
{
    static SDL_DisplayMode chosen;
    int count = 0, i;
    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
    const SDL_DisplayMode *best = NULL;
    long best_score = 0;
    if (!modes) return NULL;
    for (i = 0; i < count; i++) {
        const SDL_DisplayMode *m = modes[i];
        int mb = mode_bpp(m);
        long score;
        if (m->w < w || m->h < h) continue;
        if (exact_only && (m->w != w || m->h != h)) continue;
        /* size first (least waste), then depth: the one asked for, else the deepest */
        score = (long)(m->w - w) * 4096 + (m->h - h) * 16;
        if (bpp && mb == bpp) score += 0;
        else if (mb == 32) score += 1;
        else if (mb == 16) score += 2;
        else if (mb == 15) score += 3;
        else if (mb == 24) score += 4;
        else score += 8;   /* 8-bit for a hicolor request: last resort */
        if (bpp == 8 && mb != 8) score += 0; /* converted on the way out: fine */
        if (!best || score < best_score) { best = m; best_score = score; }
    }
    if (!best && !exact_only) {
        /* nothing big enough: the biggest there is, picture cropped */
        for (i = 0; i < count; i++) {
            const SDL_DisplayMode *m = modes[i];
            if (!best || (long)m->w * m->h > (long)best->w * best->h ||
                ((long)m->w * m->h == (long)best->w * best->h && mode_bpp(m) == bpp))
                best = m;
        }
    }
    if (best) { chosen = *best; best = &chosen; }
    SDL_free(modes);
    return best;
}

static void fix_window_palette(void)
{
    if (winsurf && SDL_ISPIXELFORMAT_INDEXED(winsurf->format)) {
        SDL_Surface *internal = (SDL_Surface *)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                       "SDL.internal.window.surface", NULL);
        SDL_Palette *pal = internal ? SDL_GetSurfacePalette(internal) : NULL;
        if (pal) SDL_SetSurfacePalette(winsurf, pal);
        else if (!SDL_GetSurfacePalette(winsurf)) SDL_CreateSurfacePalette(winsurf);
    }
}

static void screen_palette_changed(int first, int n)
{
    /* an indexed screen in an indexed mode: the DAC is the screen's palette */
    if (winsurf && SDL_ISPIXELFORMAT_INDEXED(winsurf->format)) {
        SDL_Palette *wp = SDL_GetSurfacePalette(winsurf);
        SDL_Palette *sp = SDL_GetSurfacePalette(screen->s3);
        if (wp && sp && wp != sp) SDL_SetPaletteColors(wp, sp->colors + first, first, n);
    }
}

static SDL_PixelFormat screen_format(int bpp)
{
    switch (bpp) {
    case 8:  return SDL_PIXELFORMAT_INDEX8;
    case 15: return SDL_PIXELFORMAT_XRGB1555;
    case 16: return SDL_PIXELFORMAT_RGB565;
    case 24: return SDL_PIXELFORMAT_RGB24;
    default: return SDL_PIXELFORMAT_XRGB8888;
    }
}

static void free_screen(void)
{
    if (!screen) return;
    SDL_DestroySurface(screen->s3);
    SDL_free(screen);
    screen = NULL;
}

SDL12_Surface *SDL12_SetVideoMode(int w, int h, int bpp, Uint32 flags)
{
    const SDL_DisplayMode *mode;
    SDL_Surface *s3;

    if (flags & SDL12_OPENGL) { SDL12_SetError("No OpenGL on DOS"); return NULL; }
    if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_InitSubSystem(SDL_INIT_VIDEO)) return NULL;

    mode = pick_mode(w, h, bpp, false);
    if (!mode) { SDL12_SetError("No video mode for %dx%d", w, h); return NULL; }
    if (bpp == 0) bpp = mode_bpp(mode);

    if (!window) {
        window = SDL_CreateWindow(caption[0] ? caption : "DOSBox", mode->w, mode->h, SDL_WINDOW_FULLSCREEN);
        if (!window) return NULL;
    }
    if (!SDL_SetWindowFullscreenMode(window, mode)) return NULL;
    SDL_SyncWindow(window);
    winsurf = SDL_GetWindowSurface(window);
    if (!winsurf) return NULL;
    fix_window_palette();
    if (cursor_shown) SDL_ShowCursor(); else SDL_HideCursor();

    free_screen();
    scr_ox = (winsurf->w - w) / 2; if (scr_ox < 0) scr_ox = 0;
    scr_oy = (winsurf->h - h) / 2; if (scr_oy < 0) scr_oy = 0;

    /* always a surface of its own: the on-screen message is drawn over the
       window surface, which the program must never draw into itself */
    s3 = SDL_CreateSurface(w, h, screen_format(bpp));
    screen = wrap(s3, (flags & (SDL12_FULLSCREEN | SDL12_HWPALETTE)) | SDL12_HWSURFACE);
    if (!screen) return NULL;
    SDL_SetSurfaceBlendMode(screen->s3, SDL_BLENDMODE_NONE);
    if (screen->fmt.palette && SDL_ISPIXELFORMAT_INDEXED(winsurf->format))
        SDL_SetSurfacePalette(winsurf, SDL_GetSurfacePalette(screen->s3));

    SDL_FillSurfaceRect(winsurf, NULL, 0);
    SDL_FillSurfaceRect(screen->s3, NULL, 0);
    SDL_UpdateWindowSurface(window);
    osd_mode_changed();
    return &screen->pub;
}

int SDL12_VideoModeOK(int w, int h, int bpp, Uint32 flags)
{
    const SDL_DisplayMode *m;
    (void)flags;
    if (!SDL_WasInit(SDL_INIT_VIDEO)) return 0;
    m = pick_mode(w, h, bpp, false);
    if (!m) return 0;
    /* the shim converts any depth to the mode's, so the asked-for depth is OK */
    return bpp ? bpp : mode_bpp(m);
}

SDL12_Rect **SDL12_ListModes(SDL12_PixelFormat *format, Uint32 flags)
{
    static SDL12_Rect rects[64];
    static SDL12_Rect *list[65];
    int count = 0, i, n = 0;
    SDL_DisplayMode **modes;
    (void)format; (void)flags;
    modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
    for (i = 0; modes && i < count && n < 64; i++) {
        int j, dup = 0;
        for (j = 0; j < n; j++) if (rects[j].w == modes[i]->w && rects[j].h == modes[i]->h) dup = 1;
        if (dup) continue;
        rects[n].x = rects[n].y = 0;
        rects[n].w = (Uint16)modes[i]->w; rects[n].h = (Uint16)modes[i]->h;
        list[n] = &rects[n];
        n++;
    }
    list[n] = NULL;
    SDL_free(modes);
    return n ? list : NULL;
}

const SDL12_VideoInfo *SDL12_GetVideoInfo(void)
{
    /* "desktop" on DOS: the biggest mode the card has */
    int count = 0, i;
    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
    memset(&vinfo, 0, sizeof(vinfo));
    vinfo.hw_available = 1;
    vinfo.current_w = 640; vinfo.current_h = 480;
    for (i = 0; modes && i < count; i++) {
        if ((long)modes[i]->w * modes[i]->h > (long)vinfo.current_w * vinfo.current_h) {
            vinfo.current_w = modes[i]->w; vinfo.current_h = modes[i]->h;
        }
    }
    SDL_free(modes);
    memset(&vinfo_fmt, 0, sizeof(vinfo_fmt));
    vinfo_fmt.BitsPerPixel = 32; vinfo_fmt.BytesPerPixel = 4;
    vinfo_fmt.Rmask = 0xff0000; vinfo_fmt.Gmask = 0xff00; vinfo_fmt.Bmask = 0xff;
    vinfo_fmt.Rshift = 16; vinfo_fmt.Gshift = 8;
    vinfo.vfmt = &vinfo_fmt;
    return &vinfo;
}

SDL12_Surface *SDL12_GetVideoSurface(void) { return screen ? &screen->pub : NULL; }

char *SDL12_VideoDriverName(char *buf, int maxlen)
{
    const char *n = SDL_GetCurrentVideoDriver();
    if (!n) return NULL;
    SDL_strlcpy(buf, n, maxlen);
    return buf;
}

void SDL12_UpdateRects(SDL12_Surface *surf, int n, SDL12_Rect *rects)
{
    SDL_Rect out[64];
    int i, k = 0;
    if (!screen || S12_OF(surf) != screen || !window) return;
    for (i = 0; i < n; i++) {
        SDL_Rect s = r3(&rects[i]);
        SDL_Rect d = { s.x + scr_ox, s.y + scr_oy, s.w, s.h };
        if (s.w == 0 || s.h == 0) continue;
        SDL_BlitSurface(screen->s3, &s, winsurf, &d);
        /* the blit clips d to the window; send what is on screen */
        if (d.x < 0) { d.w += d.x; d.x = 0; }
        if (d.y < 0) { d.h += d.y; d.y = 0; }
        if (d.x + d.w > winsurf->w) d.w = winsurf->w - d.x;
        if (d.y + d.h > winsurf->h) d.h = winsurf->h - d.y;
        if (d.w <= 0 || d.h <= 0) continue;
        out[k++] = d;
        if (k == 63) { k = osd_redraw_over(out, k); SDL_UpdateWindowSurfaceRects(window, out, k); k = 0; }
    }
    k = osd_redraw_over(out, k);
    if (k) SDL_UpdateWindowSurfaceRects(window, out, k);
}

void SDL12_UpdateRect(SDL12_Surface *surf, Sint32 x, Sint32 y, Uint32 w, Uint32 h)
{
    SDL12_Rect r;
    if (!surf) return;
    if (x == 0 && y == 0 && w == 0 && h == 0) { w = surf->w; h = surf->h; }
    r.x = (Sint16)x; r.y = (Sint16)y; r.w = (Uint16)w; r.h = (Uint16)h;
    SDL12_UpdateRects(surf, 1, &r);
}

int SDL12_Flip(SDL12_Surface *surf)
{
    SDL12_UpdateRect(surf, 0, 0, 0, 0);
    return 0;
}

void SDL12_WM_SetCaption(const char *title, const char *icon)
{
    (void)icon;
    if (title) SDL_strlcpy(caption, title, sizeof(caption));
}
void SDL12_WM_SetIcon(SDL12_Surface *icon, Uint8 *mask) { (void)icon; (void)mask; }
int  SDL12_WM_IconifyWindow(void) { return 0; }
int  SDL12_WM_ToggleFullScreen(SDL12_Surface *s) { (void)s; return 0; }

/* A grabbed mouse: motion as the mouse driver's own counters (INT 33h
   function 0Bh, mickeys since the last call), read here, as an OS gives a
   grabbed mouse's raw motion. SDL3's DOS mouse reports the driver's cursor
   position instead (function 3), which stops at the edges of the range the
   driver keeps it in, so a program counting motion from it (DOSBox) loses
   whatever goes past them. */
static SDL12_GrabMode grab = SDL12_GRAB_OFF;
static Uint64 mickey_poll;

static int read_mickeys(int *dx, int *dy)
{
#ifdef __DJGPP__
    __dpmi_regs r;
    memset(&r, 0, sizeof(r));
    r.x.ax = 0x0B;
    __dpmi_int(0x33, &r);
    *dx = (Sint16)r.x.cx;
    *dy = (Sint16)r.x.dx;
    return 1;
#else
    *dx = *dy = 0;
    return 0;
#endif
}

SDL12_GrabMode SDL12_WM_GrabInput(SDL12_GrabMode mode)
{
    if (mode != SDL12_GRAB_QUERY) {
        if (mode == SDL12_GRAB_ON && grab != SDL12_GRAB_ON) {
            int dx, dy;
            read_mickeys(&dx, &dy);     /* start counting from now */
        }
        grab = mode;
    }
    return grab;
}

int SDL12_ShowCursor(int toggle)
{
    int was = cursor_shown;
    if (toggle == SDL12_QUERY) return was;
    cursor_shown = toggle ? 1 : 0;
    if (window) { if (cursor_shown) SDL_ShowCursor(); else SDL_HideCursor(); }
    return was;
}

void *SDL12_GL_GetProcAddress(const char *p) { (void)p; return NULL; }
int   SDL12_GL_SetAttribute(int a, int v) { (void)a; (void)v; return -1; }
void  SDL12_GL_SwapBuffers(void) {}

SDL12_Overlay *SDL12_CreateYUVOverlay(int w, int h, Uint32 f, SDL12_Surface *d)
{
    (void)w; (void)h; (void)f; (void)d;
    SDL12_SetError("No YUV overlays on DOS");
    return NULL;
}
int  SDL12_LockYUVOverlay(SDL12_Overlay *o) { (void)o; return -1; }
void SDL12_UnlockYUVOverlay(SDL12_Overlay *o) { (void)o; }
int  SDL12_DisplayYUVOverlay(SDL12_Overlay *o, SDL12_Rect *r) { (void)o; (void)r; return -1; }
void SDL12_FreeYUVOverlay(SDL12_Overlay *o) { (void)o; }

/* ================================================================ keyboard */
static int unicode_on;
static int repeat_on;
static Uint8 keystate[SDLK12_LAST];

static SDL12Key key_from_scancode(SDL_Scancode sc)
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return (SDL12Key)(SDLK12_a + (sc - SDL_SCANCODE_A));
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return (SDL12Key)(SDLK12_1 + (sc - SDL_SCANCODE_1));
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return (SDL12Key)(SDLK12_F1 + (sc - SDL_SCANCODE_F1));
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return (SDL12Key)(SDLK12_KP1 + (sc - SDL_SCANCODE_KP_1));
    switch (sc) {
    case SDL_SCANCODE_0: return SDLK12_0;
    case SDL_SCANCODE_RETURN: return SDLK12_RETURN;
    case SDL_SCANCODE_ESCAPE: return SDLK12_ESCAPE;
    case SDL_SCANCODE_BACKSPACE: return SDLK12_BACKSPACE;
    case SDL_SCANCODE_TAB: return SDLK12_TAB;
    case SDL_SCANCODE_SPACE: return SDLK12_SPACE;
    case SDL_SCANCODE_MINUS: return SDLK12_MINUS;
    case SDL_SCANCODE_EQUALS: return SDLK12_EQUALS;
    case SDL_SCANCODE_LEFTBRACKET: return SDLK12_LEFTBRACKET;
    case SDL_SCANCODE_RIGHTBRACKET: return SDLK12_RIGHTBRACKET;
    case SDL_SCANCODE_BACKSLASH: return SDLK12_BACKSLASH;
    case SDL_SCANCODE_NONUSHASH: return SDLK12_BACKSLASH;
    case SDL_SCANCODE_SEMICOLON: return SDLK12_SEMICOLON;
    case SDL_SCANCODE_APOSTROPHE: return SDLK12_QUOTE;
    case SDL_SCANCODE_GRAVE: return SDLK12_BACKQUOTE;
    case SDL_SCANCODE_COMMA: return SDLK12_COMMA;
    case SDL_SCANCODE_PERIOD: return SDLK12_PERIOD;
    case SDL_SCANCODE_SLASH: return SDLK12_SLASH;
    case SDL_SCANCODE_CAPSLOCK: return SDLK12_CAPSLOCK;
    case SDL_SCANCODE_PRINTSCREEN: return SDLK12_PRINT;
    case SDL_SCANCODE_SCROLLLOCK: return SDLK12_SCROLLOCK;
    case SDL_SCANCODE_PAUSE: return SDLK12_PAUSE;
    case SDL_SCANCODE_INSERT: return SDLK12_INSERT;
    case SDL_SCANCODE_HOME: return SDLK12_HOME;
    case SDL_SCANCODE_PAGEUP: return SDLK12_PAGEUP;
    case SDL_SCANCODE_DELETE: return SDLK12_DELETE;
    case SDL_SCANCODE_END: return SDLK12_END;
    case SDL_SCANCODE_PAGEDOWN: return SDLK12_PAGEDOWN;
    case SDL_SCANCODE_RIGHT: return SDLK12_RIGHT;
    case SDL_SCANCODE_LEFT: return SDLK12_LEFT;
    case SDL_SCANCODE_DOWN: return SDLK12_DOWN;
    case SDL_SCANCODE_UP: return SDLK12_UP;
    case SDL_SCANCODE_NUMLOCKCLEAR: return SDLK12_NUMLOCK;
    case SDL_SCANCODE_KP_DIVIDE: return SDLK12_KP_DIVIDE;
    case SDL_SCANCODE_KP_MULTIPLY: return SDLK12_KP_MULTIPLY;
    case SDL_SCANCODE_KP_MINUS: return SDLK12_KP_MINUS;
    case SDL_SCANCODE_KP_PLUS: return SDLK12_KP_PLUS;
    case SDL_SCANCODE_KP_ENTER: return SDLK12_KP_ENTER;
    case SDL_SCANCODE_KP_0: return SDLK12_KP0;
    case SDL_SCANCODE_KP_PERIOD: return SDLK12_KP_PERIOD;
    case SDL_SCANCODE_KP_EQUALS: return SDLK12_KP_EQUALS;
    case SDL_SCANCODE_NONUSBACKSLASH: return SDLK12_LESS;
    case SDL_SCANCODE_APPLICATION: return SDLK12_MENU;
    case SDL_SCANCODE_MENU: return SDLK12_MENU;
    case SDL_SCANCODE_SYSREQ: return SDLK12_SYSREQ;
    case SDL_SCANCODE_LCTRL: return SDLK12_LCTRL;
    case SDL_SCANCODE_LSHIFT: return SDLK12_LSHIFT;
    case SDL_SCANCODE_LALT: return SDLK12_LALT;
    case SDL_SCANCODE_LGUI: return SDLK12_LSUPER;
    case SDL_SCANCODE_RCTRL: return SDLK12_RCTRL;
    case SDL_SCANCODE_RSHIFT: return SDLK12_RSHIFT;
    case SDL_SCANCODE_RALT: return SDLK12_RALT;
    case SDL_SCANCODE_RGUI: return SDLK12_RSUPER;
    default: return SDLK12_UNKNOWN;
    }
}

static Uint16 unicode_for(SDL12Key k, Uint16 mod)
{
    static const char shifted_digits[] = ")!@#$%^&*(";
    int shift = (mod & (KMOD12_LSHIFT | KMOD12_RSHIFT)) != 0;
    int caps = (mod & KMOD12_CAPS) != 0;
    if (k >= SDLK12_a && k <= SDLK12_z) return (Uint16)((shift ^ caps) ? k - 32 : k);
    if (k >= SDLK12_0 && k <= SDLK12_9) return (Uint16)(shift ? shifted_digits[k - SDLK12_0] : k);
    if (k >= SDLK12_KP0 && k <= SDLK12_KP9) return (Uint16)('0' + (k - SDLK12_KP0));
    if (k < 128) {
        if (!shift) return (Uint16)k;
        switch (k) {
        case SDLK12_MINUS: return '_';
        case SDLK12_EQUALS: return '+';
        case SDLK12_LEFTBRACKET: return '{';
        case SDLK12_RIGHTBRACKET: return '}';
        case SDLK12_BACKSLASH: return '|';
        case SDLK12_SEMICOLON: return ':';
        case SDLK12_QUOTE: return '"';
        case SDLK12_BACKQUOTE: return '~';
        case SDLK12_COMMA: return '<';
        case SDLK12_PERIOD: return '>';
        case SDLK12_SLASH: return '?';
        default: return (Uint16)k;
        }
    }
    switch (k) {
    case SDLK12_KP_DIVIDE: return '/';
    case SDLK12_KP_MULTIPLY: return '*';
    case SDLK12_KP_MINUS: return '-';
    case SDLK12_KP_PLUS: return '+';
    case SDLK12_KP_PERIOD: return '.';
    case SDLK12_KP_ENTER: return '\r';
    default: return 0;
    }
}

int SDL12_EnableUNICODE(int enable)
{
    int was = unicode_on;
    if (enable >= 0) unicode_on = enable;
    return was;
}

int SDL12_EnableKeyRepeat(int delay, int interval)
{
    (void)interval;
    repeat_on = delay != 0;
    return 0;
}

Uint8 *SDL12_GetKeyState(int *numkeys)
{
    if (numkeys) *numkeys = SDLK12_LAST;
    return keystate;
}

SDL12Mod SDL12_GetModState(void)
{
    /* SDL3's KMOD bits are SDL 1.2's (GUI = META), up to MODE */
    return (SDL12Mod)(SDL_GetModState() & 0x7fff);
}

void SDL12_SetModState(SDL12Mod m) { SDL_SetModState((SDL_Keymod)m); }

char *SDL12_GetKeyName(SDL12Key k)
{
    static char buf[32];
    if (k >= SDLK12_a && k <= SDLK12_z) { buf[0] = (char)k; buf[1] = 0; return buf; }
    if (k >= SDLK12_0 && k <= SDLK12_9) { buf[0] = (char)k; buf[1] = 0; return buf; }
    if (k >= SDLK12_F1 && k <= SDLK12_F16) { snprintf(buf, sizeof buf, "f%d", k - SDLK12_F1 + 1); return buf; }
    if (k >= SDLK12_KP0 && k <= SDLK12_KP9) { snprintf(buf, sizeof buf, "[%d]", k - SDLK12_KP0); return buf; }
    if (k >= SDLK12_WORLD_0 && k <= SDLK12_WORLD_95) { snprintf(buf, sizeof buf, "world %d", k - SDLK12_WORLD_0); return buf; }
    switch (k) {
    case SDLK12_BACKSPACE: return (char *)"backspace";
    case SDLK12_TAB: return (char *)"tab";
    case SDLK12_CLEAR: return (char *)"clear";
    case SDLK12_RETURN: return (char *)"return";
    case SDLK12_PAUSE: return (char *)"pause";
    case SDLK12_ESCAPE: return (char *)"escape";
    case SDLK12_SPACE: return (char *)"space";
    case SDLK12_DELETE: return (char *)"delete";
    case SDLK12_KP_PERIOD: return (char *)"[.]";
    case SDLK12_KP_DIVIDE: return (char *)"[/]";
    case SDLK12_KP_MULTIPLY: return (char *)"[*]";
    case SDLK12_KP_MINUS: return (char *)"[-]";
    case SDLK12_KP_PLUS: return (char *)"[+]";
    case SDLK12_KP_ENTER: return (char *)"enter";
    case SDLK12_KP_EQUALS: return (char *)"equals";
    case SDLK12_UP: return (char *)"up";
    case SDLK12_DOWN: return (char *)"down";
    case SDLK12_RIGHT: return (char *)"right";
    case SDLK12_LEFT: return (char *)"left";
    case SDLK12_INSERT: return (char *)"insert";
    case SDLK12_HOME: return (char *)"home";
    case SDLK12_END: return (char *)"end";
    case SDLK12_PAGEUP: return (char *)"page up";
    case SDLK12_PAGEDOWN: return (char *)"page down";
    case SDLK12_NUMLOCK: return (char *)"numlock";
    case SDLK12_CAPSLOCK: return (char *)"caps lock";
    case SDLK12_SCROLLOCK: return (char *)"scroll lock";
    case SDLK12_RSHIFT: return (char *)"right shift";
    case SDLK12_LSHIFT: return (char *)"left shift";
    case SDLK12_RCTRL: return (char *)"right ctrl";
    case SDLK12_LCTRL: return (char *)"left ctrl";
    case SDLK12_RALT: return (char *)"right alt";
    case SDLK12_LALT: return (char *)"left alt";
    case SDLK12_RMETA: return (char *)"right meta";
    case SDLK12_LMETA: return (char *)"left meta";
    case SDLK12_LSUPER: return (char *)"left super";
    case SDLK12_RSUPER: return (char *)"right super";
    case SDLK12_MODE: return (char *)"alt gr";
    case SDLK12_HELP: return (char *)"help";
    case SDLK12_PRINT: return (char *)"print screen";
    case SDLK12_SYSREQ: return (char *)"sys req";
    case SDLK12_BREAK: return (char *)"break";
    case SDLK12_MENU: return (char *)"menu";
    case SDLK12_LESS: return (char *)"<";
    default:
        if (k > 32 && k < 127) { buf[0] = (char)k; buf[1] = 0; return buf; }
        return (char *)"unknown key";
    }
}

/* ================================================================ mouse */
static int mouse_x, mouse_y;
static Uint8 mouse_buttons;

Uint8 SDL12_GetMouseState(int *x, int *y)
{
    if (x) *x = mouse_x;
    if (y) *y = mouse_y;
    return mouse_buttons;
}

void SDL12_WarpMouse(Uint16 x, Uint16 y)
{
    if (window) SDL_WarpMouseInWindow(window, (float)(x + scr_ox), (float)(y + scr_oy));
    mouse_x = x; mouse_y = y;
}

/* ================================================================ joystick */
#define MAXJOY 8
struct SDL12_Joystick { SDL_Joystick *j; int index; };
static SDL_JoystickID joy_ids[MAXJOY];
static int joy_count = -1;
static SDL12_Joystick joys[MAXJOY];
static int joy_events = 1;

static void joy_scan(void)
{
    int n = 0, i;
    SDL_JoystickID *ids = SDL_GetJoysticks(&n);
    joy_count = 0;
    for (i = 0; ids && i < n && joy_count < MAXJOY; i++) joy_ids[joy_count++] = ids[i];
    SDL_free(ids);
}

static int joy_index(SDL_JoystickID id)
{
    int i;
    for (i = 0; i < joy_count; i++) if (joy_ids[i] == id) return i;
    return -1;
}

int SDL12_NumJoysticks(void)
{
    if (!SDL_WasInit(SDL_INIT_JOYSTICK)) return 0;
    joy_scan();
    return joy_count;
}

const char *SDL12_JoystickName(int i)
{
    if (joy_count < 0) joy_scan();
    if (i < 0 || i >= joy_count) return NULL;
    return SDL_GetJoystickNameForID(joy_ids[i]);
}

SDL12_Joystick *SDL12_JoystickOpen(int i)
{
    if (joy_count < 0) joy_scan();
    if (i < 0 || i >= joy_count) { SDL12_SetError("No joystick %d", i); return NULL; }
    if (!joys[i].j) joys[i].j = SDL_OpenJoystick(joy_ids[i]);
    if (!joys[i].j) return NULL;
    joys[i].index = i;
    return &joys[i];
}

int SDL12_JoystickOpened(int i) { return i >= 0 && i < MAXJOY && joys[i].j != NULL; }
int SDL12_JoystickIndex(SDL12_Joystick *j) { return j ? j->index : -1; }
int SDL12_JoystickNumAxes(SDL12_Joystick *j) { return j ? SDL_GetNumJoystickAxes(j->j) : 0; }
int SDL12_JoystickNumBalls(SDL12_Joystick *j) { return j ? SDL_GetNumJoystickBalls(j->j) : 0; }
int SDL12_JoystickNumHats(SDL12_Joystick *j) { return j ? SDL_GetNumJoystickHats(j->j) : 0; }
int SDL12_JoystickNumButtons(SDL12_Joystick *j) { return j ? SDL_GetNumJoystickButtons(j->j) : 0; }
void SDL12_JoystickUpdate(void) { SDL_UpdateJoysticks(); }
int SDL12_JoystickEventState(int state)
{
    if (state == SDL12_QUERY) return joy_events;
    joy_events = state;
    SDL_SetJoystickEventsEnabled(state != 0);
    return joy_events;
}
Sint16 SDL12_JoystickGetAxis(SDL12_Joystick *j, int a) { return j ? SDL_GetJoystickAxis(j->j, a) : 0; }
Uint8 SDL12_JoystickGetHat(SDL12_Joystick *j, int h) { return j ? SDL_GetJoystickHat(j->j, h) : 0; }
Uint8 SDL12_JoystickGetButton(SDL12_Joystick *j, int b) { return j ? (Uint8)SDL_GetJoystickButton(j->j, b) : 0; }
void SDL12_JoystickClose(SDL12_Joystick *j)
{
    if (!j || !j->j) return;
    SDL_CloseJoystick(j->j);
    j->j = NULL;
}

/* ================================================================ events */
#define QSIZE 64
static SDL12_Event queue[QSIZE];
static int q_head, q_count;
static Uint8 event_enabled[SDL12_NUMEVENTS];
static int events_init;

static void init_event_state(void)
{
    if (events_init) return;
    memset(event_enabled, 1, sizeof(event_enabled));
    events_init = 1;
}

static int q_push(const SDL12_Event *e)
{
    init_event_state();
    if (e->type < SDL12_NUMEVENTS && !event_enabled[e->type]) return 0;
    if (q_count == QSIZE) return -1;
    queue[(q_head + q_count) % QSIZE] = *e;
    q_count++;
    return 1;
}

static void q_remove(int idx)   /* idx: 0..q_count-1 from head */
{
    int i;
    for (i = idx; i < q_count - 1; i++)
        queue[(q_head + i) % QSIZE] = queue[(q_head + i + 1) % QSIZE];
    q_count--;
}

static void poll_grabbed_mouse(void)
{
    SDL12_Event o;
    int dx, dy, w, h;
    Uint64 now;
    if (grab != SDL12_GRAB_ON || !screen) return;
    now = SDL_GetTicks();
    if (now - mickey_poll < 5) return;   /* each read is a trip to real mode */
    mickey_poll = now;
    if (!read_mickeys(&dx, &dy) || (dx == 0 && dy == 0)) return;
    w = screen->pub.w; h = screen->pub.h;
    mouse_x += dx; mouse_y += dy;
    if (mouse_x < 0) mouse_x = 0;
    if (mouse_y < 0) mouse_y = 0;
    if (mouse_x >= w) mouse_x = w - 1;
    if (mouse_y >= h) mouse_y = h - 1;
    memset(&o, 0, sizeof(o));
    o.type = SDL12_MOUSEMOTION;
    o.motion.state = mouse_buttons;
    o.motion.x = (Uint16)mouse_x; o.motion.y = (Uint16)mouse_y;
    o.motion.xrel = (Sint16)dx; o.motion.yrel = (Sint16)dy;
    q_push(&o);
}

/* converts and queues what SDL3 has */
static void pump(void)
{
    SDL_Event e;
    SDL12_Event o;
    osd_tick();
    poll_grabbed_mouse();
    while (q_count < QSIZE - 2 && SDL_PollEvent(&e)) {
        memset(&o, 0, sizeof(o));
        switch (e.type) {
        case SDL_EVENT_QUIT:
            o.type = SDL12_QUIT;
            q_push(&o);
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            SDL12Key k = key_from_scancode(e.key.scancode);
            int down = e.type == SDL_EVENT_KEY_DOWN;
            if (down && e.key.repeat && !repeat_on) break;
            if (k == SDLK12_UNKNOWN && e.key.scancode == SDL_SCANCODE_UNKNOWN) break;
            o.type = down ? SDL12_KEYDOWN : SDL12_KEYUP;
            o.key.state = down ? SDL12_PRESSED : SDL12_RELEASED;
            o.key.keysym.sym = k;
            o.key.keysym.scancode = (Uint8)e.key.raw;
            o.key.keysym.mod = (SDL12Mod)(e.key.mod & 0x7fff);
            if (unicode_on && down) o.key.keysym.unicode = unicode_for(k, e.key.mod);
            if (k < SDLK12_LAST) keystate[k] = (Uint8)down;
            q_push(&o);
            break;
        }
        case SDL_EVENT_MOUSE_MOTION: {
            int x = (int)e.motion.x - scr_ox, y = (int)e.motion.y - scr_oy;
            if (grab == SDL12_GRAB_ON) break;   /* poll_grabbed_mouse() has it */
            int w = screen ? screen->pub.w : 640, h = screen ? screen->pub.h : 480;
            if (x < 0) x = 0;
            if (y < 0) y = 0;
            if (x >= w) x = w - 1;
            if (y >= h) y = h - 1;
            mouse_x = x; mouse_y = y;
            o.type = SDL12_MOUSEMOTION;
            o.motion.state = mouse_buttons;
            o.motion.x = (Uint16)x; o.motion.y = (Uint16)y;
            o.motion.xrel = (Sint16)e.motion.xrel; o.motion.yrel = (Sint16)e.motion.yrel;
            if (o.motion.xrel || o.motion.yrel) q_push(&o);
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            int down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            Uint8 b = e.button.button;
            if (b > 3) b += 2;   /* X1/X2 come after the 1.2 wheel "buttons" */
            o.type = down ? SDL12_MOUSEBUTTONDOWN : SDL12_MOUSEBUTTONUP;
            o.button.button = b;
            o.button.state = down ? SDL12_PRESSED : SDL12_RELEASED;
            o.button.x = (Uint16)mouse_x; o.button.y = (Uint16)mouse_y;
            if (b <= 8) {
                if (down) mouse_buttons |= SDL12_BUTTON(b); else mouse_buttons &= ~SDL12_BUTTON(b);
            }
            q_push(&o);
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            Uint8 b = e.wheel.y > 0 ? SDL12_BUTTON_WHEELUP : SDL12_BUTTON_WHEELDOWN;
            if (e.wheel.y == 0) break;
            o.type = SDL12_MOUSEBUTTONDOWN;
            o.button.button = b; o.button.state = SDL12_PRESSED;
            o.button.x = (Uint16)mouse_x; o.button.y = (Uint16)mouse_y;
            q_push(&o);
            o.type = SDL12_MOUSEBUTTONUP; o.button.state = SDL12_RELEASED;
            q_push(&o);
            break;
        }
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
            joy_scan();
            break;
        case SDL_EVENT_JOYSTICK_AXIS_MOTION:
            o.type = SDL12_JOYAXISMOTION;
            o.jaxis.which = (Uint8)joy_index(e.jaxis.which);
            o.jaxis.axis = e.jaxis.axis;
            o.jaxis.value = e.jaxis.value;
            q_push(&o);
            break;
        case SDL_EVENT_JOYSTICK_HAT_MOTION:
            o.type = SDL12_JOYHATMOTION;
            o.jhat.which = (Uint8)joy_index(e.jhat.which);
            o.jhat.hat = e.jhat.hat;
            o.jhat.value = e.jhat.value;
            q_push(&o);
            break;
        case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
        case SDL_EVENT_JOYSTICK_BUTTON_UP:
            o.type = e.jbutton.down ? SDL12_JOYBUTTONDOWN : SDL12_JOYBUTTONUP;
            o.jbutton.which = (Uint8)joy_index(e.jbutton.which);
            o.jbutton.button = e.jbutton.button;
            o.jbutton.state = e.jbutton.down ? SDL12_PRESSED : SDL12_RELEASED;
            q_push(&o);
            break;
        default:
            break;
        }
    }
}

void SDL12_PumpEvents(void) { pump(); }

int SDL12_PeepEvents(SDL12_Event *ev, int num, SDL12_eventaction action, Uint32 mask)
{
    int i, n = 0;
    if (action == SDL12_ADDEVENT) {
        for (i = 0; i < num; i++) if (q_push(&ev[i]) > 0) n++;
        return n;
    }
    for (i = 0; i < q_count && n < num; ) {
        SDL12_Event *e = &queue[(q_head + i) % QSIZE];
        if (mask & SDL12_EVENTMASK(e->type)) {
            if (ev) ev[n] = *e;
            n++;
            if (action == SDL12_GETEVENT) { q_remove(i); continue; }
        }
        i++;
    }
    return n;
}

int SDL12_PollEvent(SDL12_Event *ev)
{
    pump();
    if (!q_count) return 0;
    if (ev) {
        *ev = queue[q_head];
        q_head = (q_head + 1) % QSIZE;
        q_count--;
    }
    return 1;
}

int SDL12_WaitEvent(SDL12_Event *ev)
{
    while (!SDL12_PollEvent(ev)) SDL_Delay(1);
    return 1;
}

int SDL12_PushEvent(SDL12_Event *ev) { return q_push(ev) > 0 ? 0 : -1; }

Uint8 SDL12_EventState(Uint8 type, int state)
{
    Uint8 was;
    init_event_state();
    if (type >= SDL12_NUMEVENTS) return 0;
    was = event_enabled[type];
    if (state == SDL12_QUERY) return was;
    event_enabled[type] = state ? 1 : 0;
    return was;
}

Uint8 SDL12_GetAppState(void) { return SDL12_APPMOUSEFOCUS | SDL12_APPINPUTFOCUS | SDL12_APPACTIVE; }

/* ================================================================ audio */
static SDL_AudioStream *astream;
static SDL12_AudioSpec aspec;
static Uint8 *abuf;
static int abuf_len;
static int apaused = 1;

static void SDLCALL audio_cb(void *ud, SDL_AudioStream *stream, int additional, int total)
{
    (void)ud; (void)total;
    while (additional > 0) {
        memset(abuf, aspec.silence, abuf_len);
        aspec.callback(aspec.userdata, abuf, abuf_len);
        SDL_PutAudioStreamData(stream, abuf, abuf_len);
        additional -= abuf_len;
    }
}

static SDL_AudioFormat fmt3(Uint16 f)
{
    switch (f) {
    case AUDIO12_U8: return SDL_AUDIO_U8;
    case AUDIO12_S8: return SDL_AUDIO_S8;
    case AUDIO12_S16MSB: return SDL_AUDIO_S16BE;
    default: return SDL_AUDIO_S16LE;   /* U16 isn't in SDL3: DOSBox asks for S16 */
    }
}

int SDL12_OpenAudio(SDL12_AudioSpec *desired, SDL12_AudioSpec *obtained)
{
    SDL_AudioSpec spec;
    int bytes;
    if (astream) { SDL12_SetError("Audio device is already opened"); return -1; }
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) return -1;
    aspec = *desired;
    if (aspec.format == AUDIO12_U16LSB || aspec.format == AUDIO12_U16MSB) aspec.format = AUDIO12_S16LSB;
    if (!aspec.samples) aspec.samples = 1024;
    aspec.silence = aspec.format == AUDIO12_U8 ? 0x80 : 0;
    bytes = (aspec.format & 0xff) / 8;
    aspec.size = (Uint32)aspec.samples * aspec.channels * bytes;
    abuf_len = (int)aspec.size;
    abuf = (Uint8 *)SDL_malloc(abuf_len);
    if (!abuf) return -1;
    spec.format = fmt3(aspec.format);
    spec.channels = aspec.channels;
    spec.freq = aspec.freq;
    {
        char frames[16];
        snprintf(frames, sizeof frames, "%u", (unsigned)aspec.samples);
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, frames);
    }
    astream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audio_cb, NULL);
    if (!astream) { SDL_free(abuf); abuf = NULL; return -1; }
    apaused = 1;
    if (obtained) *obtained = aspec;
    else *desired = aspec;
    return 0;
}

void SDL12_PauseAudio(int on)
{
    if (!astream) return;
    if (on) SDL_PauseAudioStreamDevice(astream);
    else SDL_ResumeAudioStreamDevice(astream);
    apaused = on;
}

SDL12_audiostatus SDL12_GetAudioStatus(void)
{
    if (!astream) return SDL12_AUDIO_STOPPED;
    return apaused ? SDL12_AUDIO_PAUSED : SDL12_AUDIO_PLAYING;
}

void SDL12_LockAudio(void)   { if (astream) SDL_LockAudioStream(astream); }
void SDL12_UnlockAudio(void) { if (astream) SDL_UnlockAudioStream(astream); }

void SDL12_CloseAudio(void)
{
    if (!astream) return;
    SDL_DestroyAudioStream(astream);
    astream = NULL;
    SDL_free(abuf);
    abuf = NULL;
}

char *SDL12_AudioDriverName(char *buf, int maxlen)
{
    const char *n = SDL_GetCurrentAudioDriver();
    if (!n) return NULL;
    SDL_strlcpy(buf, n, maxlen);
    return buf;
}

/* ================================================================ CD-ROM: none */
int  SDL12_CDNumDrives(void) { return 0; }
const char *SDL12_CDName(int d) { (void)d; return NULL; }
SDL12_CD *SDL12_CDOpen(int d) { (void)d; SDL12_SetError("No CD-ROM support"); return NULL; }
CD12status SDL12_CDStatus(SDL12_CD *c) { (void)c; return CD12_ERROR; }
int  SDL12_CDPlay(SDL12_CD *c, int s, int l) { (void)c; (void)s; (void)l; return -1; }
int  SDL12_CDPlayTracks(SDL12_CD *c, int a, int b, int d, int e) { (void)c; (void)a; (void)b; (void)d; (void)e; return -1; }
int  SDL12_CDPause(SDL12_CD *c) { (void)c; return -1; }
int  SDL12_CDResume(SDL12_CD *c) { (void)c; return -1; }
int  SDL12_CDStop(SDL12_CD *c) { (void)c; return -1; }
int  SDL12_CDEject(SDL12_CD *c) { (void)c; return -1; }
void SDL12_CDClose(SDL12_CD *c) { (void)c; }

/* ================================================================ threads */
SDL12_mutex *SDL12_CreateMutex(void) { return (SDL12_mutex *)SDL_CreateMutex(); }
int  SDL12_mutexP(SDL12_mutex *m) { SDL_LockMutex((SDL_Mutex *)m); return 0; }
int  SDL12_mutexV(SDL12_mutex *m) { SDL_UnlockMutex((SDL_Mutex *)m); return 0; }
void SDL12_DestroyMutex(SDL12_mutex *m) { SDL_DestroyMutex((SDL_Mutex *)m); }
SDL12_sem *SDL12_CreateSemaphore(Uint32 v) { return (SDL12_sem *)SDL_CreateSemaphore(v); }
void SDL12_DestroySemaphore(SDL12_sem *s) { SDL_DestroySemaphore((SDL_Semaphore *)s); }
int  SDL12_SemWait(SDL12_sem *s) { SDL_WaitSemaphore((SDL_Semaphore *)s); return 0; }
int  SDL12_SemTryWait(SDL12_sem *s) { return SDL_TryWaitSemaphore((SDL_Semaphore *)s) ? 0 : 1; }
int  SDL12_SemPost(SDL12_sem *s) { SDL_SignalSemaphore((SDL_Semaphore *)s); return 0; }
SDL12_cond *SDL12_CreateCond(void) { return (SDL12_cond *)SDL_CreateCondition(); }
void SDL12_DestroyCond(SDL12_cond *c) { SDL_DestroyCondition((SDL_Condition *)c); }
int  SDL12_CondSignal(SDL12_cond *c) { SDL_SignalCondition((SDL_Condition *)c); return 0; }
int  SDL12_CondWait(SDL12_cond *c, SDL12_mutex *m) { SDL_WaitCondition((SDL_Condition *)c, (SDL_Mutex *)m); return 0; }
SDL12_Thread *SDL12_CreateThread(int (*fn)(void *), void *data)
{
    return (SDL12_Thread *)SDL_CreateThread(fn, "sdl12", data);
}
void SDL12_WaitThread(SDL12_Thread *t, int *status) { SDL_WaitThread((SDL_Thread *)t, status); }
void SDL12_KillThread(SDL12_Thread *t) { SDL_DetachThread((SDL_Thread *)t); }

/* ================================================================ init, misc */
static SDL_InitFlags flags3(Uint32 f)
{
    SDL_InitFlags o = 0;
    if (f & SDL12_INIT_VIDEO) o |= SDL_INIT_VIDEO;
    if (f & SDL12_INIT_AUDIO) o |= SDL_INIT_AUDIO;
    if (f & SDL12_INIT_JOYSTICK) o |= SDL_INIT_JOYSTICK;
    if (f & SDL12_INIT_TIMER) o |= SDL_INIT_EVENTS;
    return o;
}

int SDL12_Init(Uint32 f) { return SDL12_InitSubSystem(f); }

int SDL12_InitSubSystem(Uint32 f)
{
    SDL_InitFlags o = flags3(f);
    init_event_state();
    if (o && !SDL_InitSubSystem(o)) return -1;
    if (f & SDL12_INIT_JOYSTICK) joy_scan();
    return 0;
}

void SDL12_QuitSubSystem(Uint32 f)
{
    if (f & SDL12_INIT_AUDIO) SDL12_CloseAudio();
    if (f & SDL12_INIT_VIDEO) {
        free_screen();
        if (window) { SDL_DestroyWindow(window); window = NULL; winsurf = NULL; }
    }
    SDL_QuitSubSystem(flags3(f));
}

Uint32 SDL12_WasInit(Uint32 f)
{
    Uint32 o = 0;
    if ((f & SDL12_INIT_VIDEO) && SDL_WasInit(SDL_INIT_VIDEO)) o |= SDL12_INIT_VIDEO;
    if ((f & SDL12_INIT_AUDIO) && SDL_WasInit(SDL_INIT_AUDIO)) o |= SDL12_INIT_AUDIO;
    if ((f & SDL12_INIT_JOYSTICK) && SDL_WasInit(SDL_INIT_JOYSTICK)) o |= SDL12_INIT_JOYSTICK;
    if (f & SDL12_INIT_TIMER) o |= SDL12_INIT_TIMER;
    return o;
}

void SDL12_Quit(void)
{
    SDL12_CloseAudio();
    free_screen();
    if (window) { SDL_DestroyWindow(window); window = NULL; winsurf = NULL; }
    SDL_Quit();
}

char *SDL12_GetError(void)
{
    SDL_strlcpy(errbuf, SDL_GetError(), sizeof(errbuf));
    return errbuf;
}

void SDL12_SetError(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    SDL_SetError("%s", buf);
}

void SDL12_ClearError(void) { SDL_ClearError(); }
Uint32 SDL12_GetTicks(void) { return (Uint32)SDL_GetTicks(); }
void SDL12_Delay(Uint32 ms) { SDL_Delay(ms); }
char *SDL12_getenv(const char *n) { return getenv(n); }
int SDL12_putenv(const char *v) { return putenv((char *)v); }
