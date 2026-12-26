/* caret.c: spaces and line feeds at the end of lines: measured size, drawn pieces, caret positions (HitTestTextPosition),
 * what is under a point (HitTestPoint) and what gets selected (HitTestTextRange).
 * x86_64-w64-mingw32-gcc -O1 -o caret.exe caret.c -ldwrite -luuid -lole32
 * Run it on Windows and in Wine and compare. */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <dwrite_3.h>
#include <stdio.h>
#include <stdlib.h>

static HRESULT WINAPI o_qi( IDWriteInlineObject *o, REFIID iid, void **out ) { *out = NULL; if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IDWriteInlineObject )) return E_NOINTERFACE; *out = o; return S_OK; }
static ULONG WINAPI o_ref( IDWriteInlineObject *o ) { return 2; }
static HRESULT WINAPI o_draw( IDWriteInlineObject *o, void *c, IDWriteTextRenderer *r, FLOAT x, FLOAT y, BOOL s, BOOL rtl, IUnknown *e ) { return S_OK; }
static HRESULT WINAPI o_metrics( IDWriteInlineObject *o, DWRITE_INLINE_OBJECT_METRICS *m ) { m->width = 15; m->height = 12; m->baseline = 10; m->supportsSideways = FALSE; return S_OK; }
static HRESULT WINAPI o_over( IDWriteInlineObject *o, DWRITE_OVERHANG_METRICS *m ) { memset( m, 0, sizeof(*m) ); return S_OK; }
static HRESULT WINAPI o_break( IDWriteInlineObject *o, DWRITE_BREAK_CONDITION *b, DWRITE_BREAK_CONDITION *a ) { *a = *b = DWRITE_BREAK_CONDITION_NEUTRAL; return S_OK; }
static IDWriteInlineObjectVtbl o_vtbl = { o_qi, o_ref, o_ref, o_draw, o_metrics, o_over, o_break };
static IDWriteInlineObject obj = { &o_vtbl };
static HRESULT WINAPI r_qi( IDWriteTextRenderer *o, REFIID iid, void **out ) { *out = NULL; if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IDWritePixelSnapping ) && !IsEqualGUID( iid, &IID_IDWriteTextRenderer )) return E_NOINTERFACE; *out = o; return S_OK; }
static ULONG WINAPI r_ref( IDWriteTextRenderer *o ) { return 2; }
static HRESULT WINAPI r_snap( IDWriteTextRenderer *o, void *c, BOOL *d ) { *d = TRUE; return S_OK; }
static HRESULT WINAPI r_trans( IDWriteTextRenderer *o, void *c, DWRITE_MATRIX *m ) { DWRITE_MATRIX i = { 1, 0, 0, 1, 0, 0 }; *m = i; return S_OK; }
static HRESULT WINAPI r_ppd( IDWriteTextRenderer *o, void *c, FLOAT *f ) { *f = 1.0f; return S_OK; }
static HRESULT WINAPI r_run( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE m, const DWRITE_GLYPH_RUN *r, const DWRITE_GLYPH_RUN_DESCRIPTION *d, IUnknown *e ) { printf( " [%u+%u at %.0f,%.0f b%u]", d->textPosition, d->stringLength, x, y, r->bidiLevel ); return S_OK; }
static HRESULT WINAPI r_ul( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, const DWRITE_UNDERLINE *u, IUnknown *e ) { printf( " _%.0f..%.0f(%.2f %.2f %.1f%s)", x, x + u->width, u->thickness, u->offset, u->runHeight, u->readingDirection ? " rtl" : "" ); return S_OK; }
static HRESULT WINAPI r_st( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, const DWRITE_STRIKETHROUGH *u, IUnknown *e ) { printf( " ~%.0f..%.0f(%.2f %.2f%s)", x, x + u->width, u->thickness, u->offset, u->readingDirection ? " rtl" : "" ); return S_OK; }
static HRESULT WINAPI r_obj( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, IDWriteInlineObject *i, BOOL s, BOOL rtl, IUnknown *e ) { printf( " %s at %.0f", i == &obj ? "box" : "sign", x ); return S_OK; }
static IDWriteTextRendererVtbl r_vtbl = { r_qi, r_ref, r_ref, r_snap, r_trans, r_ppd, r_run, r_ul, r_st, r_obj };
static IDWriteTextRenderer rend = { &r_vtbl };

static IDWriteFactory *f; static IDWriteTextFormat *fmt; static int flags, gdi; static float ppdip = 1.0f;
#define UL 1
#define TRIM 2
#define WORD_TRIM 4
#define BOX 8
#define NOWRAP 16
#define RTL 32
#define BOTTOM 64
#define MIDDLE 128
#define SPACING 256
#define NOSIGN 512
#define BIG 1024
static float nz( float x ) { return x > -0.5f && x < 0.0f ? 0.0f : x; }
static void show( const char *name, const WCHAR *text, FLOAT box, int align )
{
    static const char *al[3] = { "", ", trailing", ", centre" };
    IDWriteTextLayout *l; UINT32 i, n, k, len = lstrlenW( text ); FLOAT x, y, min; DWRITE_HIT_TEST_METRICS m, r[8]; BOOL tr, in; FLOAT px; DWRITE_TEXT_METRICS tm; DWRITE_LINE_METRICS lm[8]; DWRITE_TEXT_RANGE all = { 0, 100 }; HRESULT hr;
    IDWriteTextFormat_SetWordWrapping( fmt, flags & NOWRAP ? DWRITE_WORD_WRAPPING_NO_WRAP : DWRITE_WORD_WRAPPING_WRAP ); IDWriteTextFormat_SetReadingDirection( fmt, flags & RTL ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT );
    if (gdi) IDWriteFactory_CreateGdiCompatibleTextLayout( f, text, len, fmt, box, 100.0f, ppdip, NULL, FALSE, &l ); else IDWriteFactory_CreateTextLayout( f, text, len, fmt, box, 100.0f, &l );
    IDWriteTextLayout_SetTextAlignment( l, align );
    if (flags & UL) { IDWriteTextLayout_SetUnderline( l, TRUE, all ); IDWriteTextLayout_SetStrikethrough( l, TRUE, all ); }
    if (flags & (TRIM | WORD_TRIM)) { IDWriteInlineObject *sign; DWRITE_TRIMMING t = { flags & TRIM ? DWRITE_TRIMMING_GRANULARITY_CHARACTER : DWRITE_TRIMMING_GRANULARITY_WORD, 0, 0 }; IDWriteFactory_CreateEllipsisTrimmingSign( f, fmt, &sign ); IDWriteTextLayout_SetTrimming( l, &t, flags & NOSIGN ? NULL : sign ); }
    if (flags & BIG) { DWRITE_TEXT_RANGE last = { len - 1, 1 }; IDWriteTextLayout_SetFontSize( l, 40.0f, last ); }
    if (flags & BOX) for (i = 0; i < len; i++) if (text[i] == 0xfffc) { DWRITE_TEXT_RANGE r1 = { i, 1 }; IDWriteTextLayout_SetInlineObject( l, &obj, r1 ); }
    if (flags & (BOTTOM | MIDDLE)) IDWriteTextLayout_SetParagraphAlignment( l, flags & BOTTOM ? DWRITE_PARAGRAPH_ALIGNMENT_FAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER ); if (flags & SPACING) IDWriteTextLayout_SetLineSpacing( l, DWRITE_LINE_SPACING_METHOD_UNIFORM, 30.0f, 25.0f );
    printf( "%s (%.0f wide%s%s%s%s%s)\n", name, box, al[align], flags & BOTTOM ? ", at the bottom" : flags & MIDDLE ? ", in the middle" : flags & SPACING ? ", lines of 30" : "", flags & RTL ? ", rtl" : "", flags & NOWRAP ? ", no wrap" : "", flags & NOSIGN ? ", trimmed without a sign" : flags & TRIM ? ", trimmed" : flags & WORD_TRIM ? ", trimmed at words" : "" );
    IDWriteTextLayout_GetMetrics( l, &tm ); IDWriteTextLayout_GetLineMetrics( l, lm, 8, &n ); IDWriteTextLayout_DetermineMinWidth( l, &min );
    printf( "  size left %.2f, width %.2f/%.2f, height %.2f, min %.2f, lines", nz( tm.left ), tm.width, tm.widthIncludingTrailingWhitespace, tm.height, min ); for (i = 0; i < n && i < 8; i++) printf( " %u(%u,%u)%s", lm[i].length, lm[i].trailingWhitespaceLength, lm[i].newlineLength, lm[i].isTrimmed ? "t" : "" ); printf( "\n" );
    printf( "  drawn" ); IDWriteTextLayout_Draw( l, NULL, &rend, 0, 0 ); printf( "\n" );
    for (i = 0; i <= len; i++)
    {
        memset( &m, 0, sizeof(m) ); x = y = -99; hr = IDWriteTextLayout_HitTestTextPosition( l, i, FALSE, &x, &y, &m ); printf( "  caret %u: %.0f,%.0f [%u+%u %.0f..%.0f y%.0f h%.0f b%u%s%s]", i, nz( x ), y, m.textPosition, m.length, nz( m.left ), nz( m.left + m.width ), m.top, m.height, m.bidiLevel, m.isText ? " text" : "", m.isTrimmed ? " trimmed" : "" ); if (hr) printf( " hr %08lx", hr );
        x = y = -99; IDWriteTextLayout_HitTestTextPosition( l, i, TRUE, &x, &y, &m ); printf( " behind: %.0f,%.0f\n", nz( x ), y );
    }
    for (y = 6; y < 40; y += 24)
    {
        DWRITE_HIT_TEST_METRICS last; memset( &last, 0xaa, sizeof(last) ); printf( "  points y%.0f", y );
        for (px = -10; px < box + 20; px += 7)
        {
            memset( &m, 0, sizeof(m) ); IDWriteTextLayout_HitTestPoint( l, px, y, &tr, &in, &m ); printf( " %.0f:%s%s", px, tr ? "t" : "", in ? "i" : "" );
            if (memcmp( &m, &last, sizeof(m) )) printf( "[%u+%u %.0f..%.0f y%.0f h%.0f b%u%s%s]", m.textPosition, m.length, nz( m.left ), nz( m.left + m.width ), m.top, m.height, m.bidiLevel, m.isText ? " text" : "", m.isTrimmed ? " trimmed" : "" );
            last = m;
        }
        printf( "\n" );
    }
    for (i = 0; i <= len; i++)
    {
        UINT32 count = i == len ? 5 : i & 1 ? 2 : len - i;
        n = 99; memset( r, 0, sizeof(r) ); hr = IDWriteTextLayout_HitTestTextRange( l, i, count, 100, 200, r, 8, &n ); printf( "  range %u+%u: hr %08lx, %u", i, count, hr, n );
        for (k = 0; k < n && k < 8; k++) printf( " [%u+%u %.0f..%.0f y%.0f h%.0f b%u%s%s]", r[k].textPosition, r[k].length, r[k].left, r[k].left + r[k].width, r[k].top, r[k].height, r[k].bidiLevel, r[k].isText ? " text" : "", r[k].isTrimmed ? " trimmed" : "" ); printf( "\n" );
    }
    printf( "  points on the edges:" ); for (i = 0; i < 2; i++) for (k = 0; k < 6; k++)
    {
        static const float frac[] = { 0, 0.5f, 1 }; HRESULT h = IDWriteTextLayout_HitTestTextPosition( l, i ? len : 0, FALSE, &x, &y, &m ); px = m.left + (k < 3 ? frac[k] : 0.5f) * m.width; y = m.top + (k < 3 ? 0.5f : frac[k - 3]) * m.height;
        if (!h) { IDWriteTextLayout_HitTestPoint( l, px, y, &tr, &in, &m ); printf( " %u%s%s", m.textPosition, tr ? "t" : "", in ? "i" : "" ); }
    }
    printf( "\n" );
    printf( "  one character each:" ); for (i = 0; i < len; i++) { n = 99; memset( r, 0, sizeof(r) ); IDWriteTextLayout_HitTestTextRange( l, i, 1, 0, 0, r, 8, &n ); for (k = 0; k < n && k < 8; k++) printf( " [%u+%u %.0f..%.0f]", r[k].textPosition, r[k].length, nz( r[k].left ), nz( r[k].left + r[k].width ) ); } printf( "\n" );
    for (i = 0; i <= len + 1; i++) { n = 99; memset( r, 0, sizeof(r) ); hr = IDWriteTextLayout_HitTestTextRange( l, i, 0, 0, 0, r, 8, &n ); printf( "  range %u+0: hr %08lx, %u [%u+%u %.0f..%.0f y%.0f%s]\n", i, hr, n, r[0].textPosition, r[0].length, nz( r[0].left ), nz( r[0].left + r[0].width ), r[0].top, r[0].isText ? " text" : "" ); }
    n = 99; memset( r, 0, sizeof(r) ); hr = IDWriteTextLayout_HitTestTextRange( l, 0, len, 0, 0, r, 1, &n ); printf( "  range with one place: hr %08lx, %u [%u+%u]\n", hr, n, r[0].textPosition, r[0].length );
    n = 99; hr = IDWriteTextLayout_HitTestTextRange( l, 0, len, 0, 0, NULL, 0, &n ); printf( "  range without a buffer: hr %08lx, %u\n", hr, n );
    IDWriteTextLayout_Release( l ); fflush( stdout );
}
/* how much too narrow may a box be before a text wraps or gets shortened? */
static void tolerance( const WCHAR *text )
{
    static const float less[] = { 0, 0.00001f, 0.0001f, 0.0005f, 0.001f, 0.002f, 0.005f, 0.01f, 0.02f, 0.05f, 0.1f, 0.5f }; unsigned int i, n; IDWriteTextLayout *l; DWRITE_TEXT_METRICS tm; DWRITE_LINE_METRICS lm[4]; DWRITE_OVERHANG_METRICS o; IDWriteInlineObject *sign; DWRITE_TRIMMING t = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 }; float w;
    IDWriteTextFormat_SetReadingDirection( fmt, DWRITE_READING_DIRECTION_LEFT_TO_RIGHT ); IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_WRAP ); IDWriteFactory_CreateEllipsisTrimmingSign( f, fmt, &sign );
    IDWriteFactory_CreateTextLayout( f, text, lstrlenW( text ), fmt, 1000, 100, &l ); IDWriteTextLayout_GetMetrics( l, &tm ); w = tm.width; IDWriteTextLayout_SetMaxWidth( l, w ); IDWriteTextLayout_GetOverhangMetrics( l, &o ); printf( "  text %ls: reaches past its width by %s\n", text, o.right > 3 ? "more than 3" : "less than 3" ); IDWriteTextLayout_Release( l );
    for (i = 0; i < ARRAYSIZE(less); i++)
    {
        IDWriteFactory_CreateTextLayout( f, text, lstrlenW( text ), fmt, w - less[i], 100, &l ); IDWriteTextLayout_GetLineMetrics( l, lm, 4, &n ); printf( "  %.5f less: %u lines", less[i], n );
        IDWriteTextLayout_SetWordWrapping( l, DWRITE_WORD_WRAPPING_NO_WRAP ); IDWriteTextLayout_SetTrimming( l, &t, sign ); IDWriteTextLayout_GetLineMetrics( l, lm, 4, &n ); printf( "%s\n", lm[0].isTrimmed ? ", shortened without wrapping" : "" ); IDWriteTextLayout_Release( l );
    }
}
/* programs also measure text in boxes that are much too wide */
static void wide( float box, int align, int rtl )
{
    IDWriteTextLayout *l; DWRITE_TEXT_METRICS tm; DWRITE_HIT_TEST_METRICS m; float x, y;
    IDWriteTextFormat_SetReadingDirection( fmt, rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT ); IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_WRAP );
    IDWriteFactory_CreateTextLayout( f, L"ab cd  \nefg ", 12, fmt, box, 100, &l ); IDWriteTextLayout_SetTextAlignment( l, align ); IDWriteTextLayout_GetMetrics( l, &tm ); IDWriteTextLayout_HitTestTextPosition( l, 1, FALSE, &x, &y, &m );
    printf( "  %.9g wide, align %d%s: left %.9g, width %.7g/%.7g, second letter %.9g..%.7g\n", box, align, rtl ? ", rtl" : "", tm.left, tm.width, tm.widthIncludingTrailingWhitespace, m.left, m.width ); IDWriteTextLayout_Release( l );
}
int main( int c, char **v )
{
    int a, rtl;
    CoInitialize( NULL ); setvbuf( stdout, NULL, _IOFBF, 1 << 16 ); gdi = c > 1 && !strcmp( v[1], "gdi" ); if (c > 2) ppdip = atof( v[2] );
    if (FAILED(DWriteCreateFactory( DWRITE_FACTORY_TYPE_ISOLATED, &IID_IDWriteFactory, (IUnknown **)&f ))) return 1;
    IDWriteFactory_CreateTextFormat( f, L"Tahoma", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 20.0f, L"en-us", &fmt );
    for (rtl = 0; rtl < 2; rtl++) for (a = 0; a < 3; a++)
    {
        flags = rtl ? RTL : 0;
        show( "ab", L"ab", 100, a ); show( "ab + 2 spaces", L"ab  ", 100, a ); show( "spaces only", L"  ", 100, a ); show( "empty", L"", 100, a ); show( "ab, 2 spaces, line feed, cd", L"ab  \ncd", 100, a );
        show( "ab, line feed", L"ab\n", 100, a ); show( "line feed", L"\n", 100, a ); show( "spaces, line feed, ab", L"   \nab", 100, a ); show( "ab, 2 spaces, CR LF, cd, 3 spaces", L"ab  \r\ncd   ", 100, a ); show( "wraps after spaces", L"abcdef  gh", 70, a );
        show( "spaces past the edge, line feed", L"abcdef            \ngh", 70, a ); show( "exactly wide", L"abcdef  \ngh", 58, a );
        flags |= UL; show( "underlined ab, 2 spaces, line feed, cd", L"ab  \ncd", 100, a ); show( "underlined a, space, b, 2 spaces", L"a b  ", 100, a ); show( "underlined spaces", L"  ", 100, a );
        flags = (rtl ? RTL : 0) | BOX; show( "a[] b, 2 spaces", L"a\xfffc b  ", 100, a ); show( "[], 2 spaces, line feed, []", L"\xfffc  \n\xfffc", 100, a ); show( "[][]", L"\xfffc\xfffc", 100, a );
        flags = (rtl ? RTL : 0) | TRIM | NOWRAP; show( "abcdefghijkl", L"abcdefghijkl", 60, a ); show( "abcdefghijkl, 2 spaces, line feed, gh", L"abcdefghijkl  \ngh", 60, a ); show( "abcdef, 12 spaces, line feed, gh", L"abcdef            \ngh", 70, a ); show( "abcdef in a tiny box", L"abcdef", 5, a );
        flags = (rtl ? RTL : 0) | WORD_TRIM | NOWRAP; show( "ab cd efghijkl", L"ab cd efghijkl", 60, a ); show( "ab cd ef", L"ab cd ef", 70, a ); show( "abcdefghijkl", L"abcdefghijkl", 60, a );
        flags = (rtl ? RTL : 0) | TRIM | NOWRAP | NOSIGN; show( "abcdefghijkl", L"abcdefghijkl", 60, a ); show( "abcdefghijkl, 2 spaces, line feed, gh", L"abcdefghijkl  \ngh", 60, a );
        flags = (rtl ? RTL : 0) | TRIM | NOWRAP; show( "a in a tiny box", L"a", 5, a ); show( "a, 2 spaces in a tiny box", L"a  ", 5, a ); show( "abcdef, 3 spaces, line end", L"abcdef   ", 40, a ); show( "alef bet x3", L"\x5d0\x5d1\x5d0\x5d1\x5d0\x5d1", 60, a );
        flags = (rtl ? RTL : 0) | TRIM; show( "abcdefghij klm nop", L"abcdefghij klm nop", 60, a );
        flags = (rtl ? RTL : 0) | BIG | TRIM | NOWRAP; show( "abcdefgh, a big i", L"abcdefghi", 60, a );
        flags = (rtl ? RTL : 0) | BIG | UL; show( "underlined a, a big b", L"ab", 100, a ); show( "underlined a, a big alef", L"a\x5d0", 100, a ); show( "underlined ab, a big line feed", L"ab\n", 100, a );
        flags = (rtl ? RTL : 0) | UL; show( "underlined alef bet", L"\x5d0\x5d1", 100, a ); show( "underlined a, alef bet, c", L"a \x5d0\x5d1 c", 100, a ); show( "underlined ab cd, wraps", L"ab cd", 40, a );
        flags = rtl ? RTL : 0; show( "a, e with an accent of its own, b", L"ae\x301 b", 100, a );
        flags = (rtl ? RTL : 0) | TRIM | NOWRAP; show( "ab, 3 spaces, cdefghijkl", L"ab   cdefghijkl", 60, a );
        flags = (rtl ? RTL : 0) | UL | TRIM | NOWRAP; show( "underlined abcdefghijkl", L"abcdefghijkl", 60, a );
        flags = (rtl ? RTL : 0) | WORD_TRIM | NOWRAP; show( "ab, 3 spaces, cdefghijkl", L"ab   cdefghijkl", 60, a ); show( "space, abcdefghijkl", L" abcdefghijkl", 60, a );
        flags = rtl ? RTL : 0; show( "ab, a tab", L"ab\t", 100, a ); show( "ab, no-break space", L"ab\xa0", 100, a ); show( "ab, em space", L"ab\x2003", 100, a ); show( "ab, ideographic space", L"ab\x3000", 100, a ); show( "ab, zero width space", L"ab\x200b", 100, a ); show( "ab, line separator, cd", L"ab\x2028" L"cd", 100, a );
        flags = (rtl ? RTL : 0) | BIG; show( "ab, a big space", L"ab ", 100, a ); show( "ab, line feed, big c", L"ab\nc", 100, a ); show( "a, a big b", L"ab", 100, a );
        flags = (rtl ? RTL : 0) | BOX | UL; show( "underlined []ab", L"\xfffc" L"ab", 100, a ); show( "underlined ab[]", L"ab\xfffc", 100, a ); show( "underlined []", L"\xfffc", 100, a ); show( "underlined a[], 2 spaces", L"a\xfffc  ", 100, a );
        flags = rtl ? RTL : 0; show( "alef bet, 2 spaces, line feed, alef, a space", L"\x5d0\x5d1  \n\x5d0 ", 100, a ); show( "a, alef bet, 2 spaces", L"a \x5d0\x5d1  ", 100, a ); show( "alef bet, wraps, gimel dalet", L"\x5d0\x5d1\x5d0\x5d1  \x5d2\x5d3", 60, a );
        flags = (rtl ? RTL : 0) | BOX | UL; show( "underlined a[] b", L"a\xfffc b", 100, a );
        if (!rtl) { flags = BOTTOM; show( "ab, line feed, cd, line feed", L"ab\ncd\n", 100, a ); flags = MIDDLE; show( "ab, space, line feed, cd", L"ab \ncd", 100, a ); flags = SPACING | BOX; show( "a[], line feed, cd, line feed", L"a\xfffc\ncd\n", 100, a ); }
    }
    printf( "wide boxes\n" ); for (rtl = 0; rtl < 2; rtl++) for (a = 0; a < 3; a++) { wide( 100, a, rtl ); wide( 1e5f, a, rtl ); wide( 1e7f, a, rtl ); wide( 3.402823466e+38f, a, rtl ); }
    printf( "tolerance\n" ); tolerance( L"ab cd" ); tolerance( L"ab cd  " ); tolerance( L"Time Remapping  " );
    return 0;
}
