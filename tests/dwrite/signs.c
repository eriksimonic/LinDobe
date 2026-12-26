/* signs: draws a line of signs with Direct2D in a font that lacks them, into a BMP file (signs.exe FAMILY OUT.bmp).
 * Each sign has to appear in some other font; before patch 0336 most of them were missing.
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -municode -o signs.exe signs.c -ld2d1 -ldwrite -lgdi32 -luser32 -luuid -lole32 */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <stdio.h>

static const WCHAR text[] = L"48000 Hz \x25cf 32-bit  \x25a0\x25b2\x25bc\x25ba\x25c6 \x2190\x2191\x2192\x2193 \x21d2 \x221e\x2248\x2260\x2264\x2265\x2211\x221a \x2713\x2714\x2715\x2716\n"
    L"\x20ac \x2122 \x2116 \x2126 \x2022 \x2026 \x2030 \x03b1\x03b2\x03c0\x03a9 \x2318\x2325\x21e7\x232b\x23ce \x23f8\x23f9\x23fa \x2460\x2461 \x2588\x2591\x250c\x2500\x2510 \x2801\x28ff\n"
    L"\xd83d\xdd12 \xd83c\xdfb5 \xd83d\xde00 \xd83d\xdc4d \xd83d\xde80 end \xd835\xdc00 \x1210\x1788\x13a0 \x3105\x2f00\x32d0 end";

int wmain( int argc, WCHAR **argv )
{
    D2D1_RENDER_TARGET_PROPERTIES props = { D2D1_RENDER_TARGET_TYPE_DEFAULT, { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE } };
    BITMAPINFO bmi = { { sizeof(bmi.bmiHeader), 900, -200, 1, 32 } }; RECT rect = { 0, 0, 900, 200 };
    ID2D1Factory *factory; ID2D1DCRenderTarget *rt; IDWriteFactory *dwrite; IDWriteTextFormat *format; IDWriteTextLayout *layout; ID2D1SolidColorBrush *brush;
    D2D1_COLOR_F white = { 1, 1, 1, 1 }, black = { 0, 0, 0, 1 }; D2D1_POINT_2F origin = { 10, 10 }; DWRITE_TEXT_METRICS tm; BITMAPFILEHEADER bfh = {0};
    void *bits; HDC hdc = CreateCompatibleDC( 0 ); HBITMAP bmp = CreateDIBSection( 0, &bmi, 0, &bits, NULL, 0 ); HRESULT hr; FILE *f; int color;

    CoInitialize( NULL );
    SelectObject( hdc, bmp );
    if (FAILED(hr = D2D1CreateFactory( D2D1_FACTORY_TYPE_SINGLE_THREADED, &IID_ID2D1Factory, NULL, (void **)&factory ))) return printf( "d2d1 %#lx\n", hr );
    if (FAILED(hr = ID2D1Factory_CreateDCRenderTarget( factory, &props, &rt ))) return printf( "target %#lx\n", hr );
    ID2D1DCRenderTarget_BindDC( rt, hdc, &rect );
    DWriteCreateFactory( DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory, (IUnknown **)&dwrite );
    IDWriteFactory_CreateTextFormat( dwrite, argc > 1 ? argv[1] : L"Tahoma", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 22, L"en-us", &format );
    IDWriteFactory_CreateTextLayout( dwrite, text, lstrlenW( text ), format, 880, 100, &layout );
    IDWriteTextLayout_GetMetrics( layout, &tm ); printf( "text %.0f x %.0f, %u lines\n", tm.width, tm.height, tm.lineCount );
    ID2D1DCRenderTarget_BeginDraw( rt ); ID2D1DCRenderTarget_Clear( rt, &white );
    ID2D1DCRenderTarget_CreateSolidColorBrush( rt, &black, NULL, &brush );
    for (color = 0; color < 2; color++)
    {
        ID2D1DCRenderTarget_DrawTextLayout( rt, origin, layout, (ID2D1Brush *)brush, color ? D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT : D2D1_DRAW_TEXT_OPTIONS_NONE );
        origin.y += 95;
    }
    hr = ID2D1DCRenderTarget_EndDraw( rt, NULL, NULL ); GdiFlush(); printf( "drawn %#lx\n", hr );
    bfh.bfType = 0x4d42; bfh.bfOffBits = sizeof(bfh) + sizeof(bmi.bmiHeader); bfh.bfSize = bfh.bfOffBits + 900 * 200 * 4; bmi.bmiHeader.biBitCount = 32;
    if (!(f = _wfopen( argc > 2 ? argv[2] : L"signs.bmp", L"wb" ))) return 1;
    fwrite( &bfh, sizeof(bfh), 1, f ); fwrite( &bmi.bmiHeader, sizeof(bmi.bmiHeader), 1, f ); fwrite( bits, 900 * 200, 4, f ); fclose( f );
    return 0;
}
