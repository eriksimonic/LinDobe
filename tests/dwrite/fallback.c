/* fallback: which font does DirectWrite take for a character that the text's own font lacks? (IDWriteFontFallback::MapCharacters)
 * Audition's status line writes "48000 Hz <black circle> 32-bit Mixing" in Adobe Clean UX, which has no black circle; Wine's list
 * of fallback fonts had nothing for that block, so the sign was missing.
 *   fallback [LOCALE [BASE FAMILY]]   prints runs of characters with the family chosen for them, "-" where none was found
 *   fallback signs                    the same for common signs, with advance width and black box in 1/1000 of the font size
 * Compare the output on Windows and on Wine with fallback.py.
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -o fallback.exe fallback.c -ldwrite -luuid -lole32 */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <dwrite_3.h>
#include <stdio.h>
#include <wchar.h>

static WCHAR text[4]; static UINT32 text_len; static const WCHAR *locale = L"en-us";

static HRESULT STDMETHODCALLTYPE src_QueryInterface( IDWriteTextAnalysisSource *iface, REFIID riid, void **obj )
{
    *obj = IsEqualIID( riid, &IID_IUnknown ) || IsEqualIID( riid, &IID_IDWriteTextAnalysisSource ) ? iface : NULL;
    return *obj ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE src_AddRef( IDWriteTextAnalysisSource *iface ) { return 2; }
static ULONG STDMETHODCALLTYPE src_Release( IDWriteTextAnalysisSource *iface ) { return 1; }
static HRESULT STDMETHODCALLTYPE src_at( IDWriteTextAnalysisSource *iface, UINT32 pos, const WCHAR **str, UINT32 *len )
{
    if (pos < text_len) { *str = text + pos; *len = text_len - pos; } else { *str = NULL; *len = 0; }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE src_before( IDWriteTextAnalysisSource *iface, UINT32 pos, const WCHAR **str, UINT32 *len )
{
    if (pos && pos <= text_len) { *str = text; *len = pos; } else { *str = NULL; *len = 0; }
    return S_OK;
}
static DWRITE_READING_DIRECTION STDMETHODCALLTYPE src_direction( IDWriteTextAnalysisSource *iface ) { return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT; }
static HRESULT STDMETHODCALLTYPE src_locale( IDWriteTextAnalysisSource *iface, UINT32 pos, UINT32 *len, const WCHAR **name )
{
    *len = text_len - pos; *name = locale; return S_OK;
}
static HRESULT STDMETHODCALLTYPE src_number( IDWriteTextAnalysisSource *iface, UINT32 pos, UINT32 *len, IDWriteNumberSubstitution **sub )
{
    *len = text_len - pos; *sub = NULL; return S_OK;
}
static IDWriteTextAnalysisSourceVtbl vtbl = { src_QueryInterface, src_AddRef, src_Release, src_at, src_before, src_direction, src_locale, src_number };
static IDWriteTextAnalysisSource source = { &vtbl };

static void family_name( IDWriteFont *font, WCHAR *name, UINT32 size )
{
    IDWriteFontFamily *family; IDWriteLocalizedStrings *names; UINT32 index; BOOL exists;

    wcscpy( name, L"?" );
    if (FAILED(IDWriteFont_GetFontFamily( font, &family ))) return;
    if (SUCCEEDED(IDWriteFontFamily_GetFamilyNames( family, &names )))
    {
        if (FAILED(IDWriteLocalizedStrings_FindLocaleName( names, L"en-us", &index, &exists )) || !exists) index = 0;
        IDWriteLocalizedStrings_GetString( names, index, name, size );
        IDWriteLocalizedStrings_Release( names );
    }
    IDWriteFontFamily_Release( family );
}

static const WCHAR signs[] = L"\x25cf\x25cb\x25a0\x25a1\x25aa\x25b2\x25bc\x25ba\x25b6\x25c4\x25c0\x25b8\x25be\x25c6\x25c7\x2022\x2026\x2020\x2030\x2032\x2033\x20ac\x20bf\x2122\x2116\x2103\x2126\x212e"
    L"\x2190\x2191\x2192\x2193\x2194\x21d2\x21e7\x21a9\x21bb\x2202\x2206\x2211\x2212\x221a\x221e\x2248\x2260\x2264\x2265\x2318\x2325\x232b\x23ce\x23f8\x23f9\x23fa\x2460\x2500\x2502\x250c\x2588\x2591"
    L"\x2605\x2606\x2610\x2611\x2665\x266a\x2713\x2714\x2715\x2716\x2717\x2726\x27a4\x2b06\x2b95\x3b1\x3c0\x3a9\x3bc";

static void show_sign( IDWriteFontFallback *fallback, WCHAR ch )
{
    DWRITE_FONT_METRICS fm; DWRITE_GLYPH_METRICS gm; IDWriteFontFace *face; IDWriteFont *font = NULL; UINT32 mapped, code = ch; UINT16 glyph; float scale; WCHAR name[128];

    text[0] = ch; text_len = 1;
    IDWriteFontFallback_MapCharacters( fallback, &source, 0, 1, NULL, NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, &mapped, &font, &scale );
    if (!font) { printf( "%04X -\n", ch ); return; }
    family_name( font, name, 100 );
    IDWriteFont_CreateFontFace( font, &face );
    IDWriteFontFace_GetMetrics( face, &fm ); IDWriteFontFace_GetGlyphIndices( face, &code, 1, &glyph ); IDWriteFontFace_GetDesignGlyphMetrics( face, &glyph, 1, &gm, FALSE );
#define EM(x) (int)(1000.0 * (x) * scale / fm.designUnitsPerEm + 0.5)
    printf( "%04X %4d  %4d..%4d  %4d..%4d  %ls\n", ch, EM(gm.advanceWidth), EM(gm.leftSideBearing), EM((int)gm.advanceWidth - gm.rightSideBearing),
            EM(gm.verticalOriginY - (int)gm.advanceHeight + gm.bottomSideBearing), EM(gm.verticalOriginY - gm.topSideBearing), name );
}

int wmain( int argc, WCHAR **argv )
{
    const WCHAR *base = NULL; IDWriteFactory2 *factory; IDWriteFontFallback *fallback; HRESULT hr;
    WCHAR last[128] = L"", name[128]; UINT32 ch, first = 0;

    if (argc > 1) locale = argv[1];
    if (argc > 2) base = argv[2];
    if (FAILED(hr = DWriteCreateFactory( DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory2, (IUnknown **)&factory ))) return printf( "no factory %#lx\n", hr );
    if (FAILED(hr = IDWriteFactory2_GetSystemFontFallback( factory, &fallback ))) return printf( "no fallback %#lx\n", hr );
    if (argc > 1 && !wcscmp( argv[1], L"signs" ))
    {
        locale = L"en-us";
        for (ch = 0; signs[ch]; ch++) show_sign( fallback, signs[ch] );
        return 0;
    }
    for (ch = 0x20; ch <= 0x20000; ch++)
    {
        IDWriteFont *font = NULL; UINT32 mapped = 0; float scale;

        if (ch == 0x20000) name[0] = 0;
        else
        {
            if (ch == 0xd800) ch = 0xf900;  /* surrogates and the private use area */
            if (ch < 0x10000) { text[0] = ch; text_len = 1; }
            else { text[0] = 0xd800 + ((ch - 0x10000) >> 10); text[1] = 0xdc00 + ((ch - 0x10000) & 0x3ff); text_len = 2; }
            hr = IDWriteFontFallback_MapCharacters( fallback, &source, 0, text_len, NULL, base, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                                    DWRITE_FONT_STRETCH_NORMAL, &mapped, &font, &scale );
            if (FAILED(hr)) swprintf( name, 128, L"error %#lx", hr );
            else if (!font) wcscpy( name, L"-" );
            else
            {
                BOOL has = FALSE;
                family_name( font, name, 100 );
                IDWriteFont_HasCharacter( font, ch, &has );
                if (!has) wcscat( name, L" (lacks it)" );
                IDWriteFont_Release( font );
            }
        }
        if (wcscmp( name, last ))
        {
            if (last[0]) printf( "%04X-%04X %ls\n", first, ch == 0xf900 ? 0xd7ff : ch - 1, last );
            wcscpy( last, name ); first = ch;
        }
    }
    return 0;
}
