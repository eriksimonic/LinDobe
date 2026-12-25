/* nearestfrac.c: GdipDrawImageRectRect with InterpolationModeNearestNeighbor and a fractional source origin
 * (srcy = 9.67f, matching Lightroom Classic's 9-slice buttons at 150% DPI) under PixelOffsetModeHalf /
 * PixelOffsetModeHighQuality. get_bitmap_sample_size() used gdip_round(9.67f) = 10 for src_rect->Y while
 * resample_bitmap_pixel() sampled floorf(9.67f + 0.0f) = 9, triggering sample_bitmap_pixel()'s out-of-range
 * sentinel 0xffcd0084 (magenta).
 * Checked: all drawn pixels are green (0xff00ff00) and none are 0xffcd0084 across both PixelOffsetModeHalf
 * and PixelOffsetModeHighQuality (and PixelOffsetModeNone).
 * Build: x86_64-w64-mingw32-gcc -O2 -o nearestfrac.exe nearestfrac.c -lgdiplus */
#include <windows.h>
#include <stdio.h>

typedef struct { UINT32 GdiplusVersion; void *DebugEventCallback; BOOL SuppressBackgroundThread, SuppressExternalCodecs; } GdiplusStartupInput;
typedef float REAL;
int WINAPI GdiplusStartup(ULONG_PTR *, const GdiplusStartupInput *, void *);
int WINAPI GdipCreateBitmapFromScan0(INT, INT, INT, INT, BYTE *, void **);
int WINAPI GdipGetImageGraphicsContext(void *, void **);
int WINAPI GdipGraphicsClear(void *, DWORD);
int WINAPI GdipSetInterpolationMode(void *, INT);
int WINAPI GdipSetPixelOffsetMode(void *, INT);
int WINAPI GdipDrawImageRectRect(void *, void *, REAL, REAL, REAL, REAL, REAL, REAL, REAL, REAL, INT, void *, void *, void *);
int WINAPI GdipBitmapGetPixel(void *, INT, INT, DWORD *);
int WINAPI GdipDeleteGraphics(void *);
int WINAPI GdipDisposeImage(void *);

#define PixelFormat32bppARGB 0x26200a
#define UnitPixel 2
#define InterpolationModeNearestNeighbor 5
#define PixelOffsetModeHighQuality 2
#define PixelOffsetModeNone 3
#define PixelOffsetModeHalf 4

static int run_case(void *src, INT offset_mode, const char *name)
{
    void *dst, *g;
    DWORD px;
    int y, bad_sentinel = 0, bad_color = 0;

    GdipCreateBitmapFromScan0(64, 48, 0, PixelFormat32bppARGB, NULL, &dst);
    GdipGetImageGraphicsContext(dst, &g);
    GdipGraphicsClear(g, 0);
    GdipSetInterpolationMode(g, InterpolationModeNearestNeighbor);
    GdipSetPixelOffsetMode(g, offset_mode);
    /* Mirror Lightroom Classic's 9-slice middle button draw: src=(5.0, 9.67, 5.0, 9.67) -> dst=(5.0, 9.67, 40.0, 24.67) */
    GdipDrawImageRectRect(g, src, 5.0f, 9.67f, 40.0f, 24.67f, 5.0f, 9.67f, 5.0f, 9.67f, UnitPixel, NULL, NULL, NULL);

    for (y = 10; y < 34; y++)
    {
        GdipBitmapGetPixel(dst, 20, y, &px);
        if (px == 0xffcd0084) bad_sentinel++;
        else if (px != 0xff00ff00) bad_color++;
    }
    printf("%-28s sentinel=%d wrong=%d -> %s\n", name, bad_sentinel, bad_color,
           (bad_sentinel || bad_color) ? "FAIL" : "PASS");

    GdipDeleteGraphics(g);
    GdipDisposeImage(dst);
    return bad_sentinel + bad_color;
}

int main(void)
{
    GdiplusStartupInput in = {1, NULL, FALSE, FALSE};
    ULONG_PTR token;
    void *src, *sg;
    int fails = 0;

    GdiplusStartup(&token, &in, NULL);
    GdipCreateBitmapFromScan0(32, 32, 0, PixelFormat32bppARGB, NULL, &src);
    GdipGetImageGraphicsContext(src, &sg);
    GdipGraphicsClear(sg, 0xff00ff00);
    GdipDeleteGraphics(sg);

    fails += run_case(src, PixelOffsetModeHalf, "PixelOffsetModeHalf");
    fails += run_case(src, PixelOffsetModeHighQuality, "PixelOffsetModeHighQuality");
    fails += run_case(src, PixelOffsetModeNone, "PixelOffsetModeNone");

    GdipDisposeImage(src);
    printf("fails %d\n", fails);
    return fails ? 1 : 0;
}
