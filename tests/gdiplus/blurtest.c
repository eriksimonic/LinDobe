/* GdipBitmapApplyEffect with the Blur effect (Illustrator's Window > Info panel needs it).
 * Build: x86_64-w64-mingw32-gcc -O2 blurtest.c -o blurtest.exe -lgdiplus */
#define INITGUID
#include <windows.h>
#include <stdio.h>
typedef int GpStatus;
typedef struct { UINT Width, Height; INT Stride; INT PixelFormat; void *Scan0; UINT_PTR Reserved; } BitmapData;
typedef struct { INT X, Y, Width, Height; } GpRect;
struct BlurParams { float radius; BOOL expandEdge; };
typedef struct { UINT32 GdiplusVersion; void *cb; BOOL a, b; } StartupInput;
DEFINE_GUID(BlurEffectGuid, 0x633c80a4,0x1843,0x482b,0x9e,0xf2,0xbe,0x28,0x34,0xc5,0xfd,0xd4);
DEFINE_GUID(RedEyeGuid, 0x74d29d05,0x69a4,0x4266,0x95,0x49,0x3c,0xc5,0x28,0x36,0xb6,0x32);
GpStatus WINAPI GdiplusStartup(ULONG_PTR*, const StartupInput*, void*);
GpStatus WINAPI GdipCreateBitmapFromScan0(INT, INT, INT, INT, BYTE*, void**);
GpStatus WINAPI GdipBitmapSetPixel(void*, INT, INT, DWORD);
GpStatus WINAPI GdipBitmapGetPixel(void*, INT, INT, DWORD*);
GpStatus WINAPI GdipCreateEffect(GUID, void**);
GpStatus WINAPI GdipSetEffectParameters(void*, const void*, UINT);
GpStatus WINAPI GdipBitmapApplyEffect(void*, void*, RECT*, BOOL, void**, INT*);
#define PARGB 0x000E200B
#define ARGB  0x0026200A
static int fails;
#define ok(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    ULONG_PTR tok; StartupInput si = {1}; void *bmp, *fx; DWORD px, c, l, r, u, d, farpx, out; GpStatus s;
    struct BlurParams bp = {3.0f, FALSE}; RECT roi = {0, 0, 10, 21}; int x, y;
    GdiplusStartup(&tok, &si, NULL);
    GdipCreateBitmapFromScan0(21, 21, 0, ARGB, NULL, &bmp);
    for (y = 0; y < 21; y++) for (x = 0; x < 21; x++) GdipBitmapSetPixel(bmp, x, y, 0);
    GdipBitmapSetPixel(bmp, 10, 10, 0xffffffff);
    GdipBitmapSetPixel(bmp, 2, 2, 0xffff0000);
    s = GdipCreateEffect(BlurEffectGuid, &fx); ok(!s, "create %d", s);
    s = GdipSetEffectParameters(fx, &bp, sizeof(bp)); ok(!s, "params %d", s);
    s = GdipBitmapApplyEffect(bmp, fx, NULL, FALSE, NULL, NULL); ok(!s, "apply %d", s);
    GdipBitmapGetPixel(bmp, 10, 10, &c); GdipBitmapGetPixel(bmp, 9, 10, &l); GdipBitmapGetPixel(bmp, 11, 10, &r);
    GdipBitmapGetPixel(bmp, 10, 9, &u); GdipBitmapGetPixel(bmp, 10, 11, &d); GdipBitmapGetPixel(bmp, 18, 18, &farpx);
    printf("centre %08lx left %08lx right %08lx up %08lx down %08lx far %08lx\n", c, l, r, u, d, farpx);
    ok((c >> 24) > 0 && (c >> 24) < 0xff, "centre alpha spread %08lx", c);
    ok((l >> 24) > 0 && (l >> 24) <= (c >> 24), "neighbour below centre %08lx", l);
    /* Windows 11 GDI+ leaves u/d at 0 in this 21x21 case and its kernel is stronger (centre 0x44, sides 0x37);
     * Wine uses a plain Gaussian (0x29/0x19). Only the shape both share is checked. */
    ok(l == r && u == d, "symmetric %08lx %08lx %08lx %08lx", l, r, u, d);
    ok(farpx == 0, "farpx pixel untouched %08lx", farpx);
    /* region of interest: only columns 0..9 change */
    GdipBitmapSetPixel(bmp, 15, 15, 0xff00ff00);
    s = GdipBitmapApplyEffect(bmp, fx, &roi, FALSE, NULL, NULL); ok(!s, "apply roi %d", s);
    GdipBitmapGetPixel(bmp, 15, 15, &out); ok(out == 0xff00ff00, "outside roi untouched %08lx", out);
    GdipBitmapGetPixel(bmp, 2, 2, &px); ok((px >> 24) < 0xff, "inside roi blurred %08lx", px);
    bp.radius = 0; GdipSetEffectParameters(fx, &bp, sizeof(bp));
    s = GdipBitmapApplyEffect(bmp, fx, NULL, FALSE, NULL, NULL); ok(!s, "radius 0 %d", s);
    s = GdipBitmapApplyEffect(NULL, fx, NULL, FALSE, NULL, NULL); ok(s == 2, "null bitmap %d", s);
    printf("%s (%d failures)\n", fails ? "FAILED" : "PASSED", fails);
    return fails;
}
