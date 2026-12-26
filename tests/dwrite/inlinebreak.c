/* inlinebreak.c: where may a line break next to an inline object? Prints canWrapLineAfter and the number of lines for all
 * break conditions that two neighbouring objects, or an object and text, can report.
 * x86_64-w64-mingw32-gcc -O1 -o inlinebreak.exe inlinebreak.c -ldwrite -luuid -lole32
 * Run it on Windows and in Wine and compare. */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <dwrite_3.h>
#include <stdio.h>

struct box { IDWriteInlineObject iface; DWRITE_BREAK_CONDITION before, after; HRESULT hr; };
static HRESULT WINAPI o_qi( IDWriteInlineObject *o, REFIID iid, void **out ) { *out = NULL; if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IDWriteInlineObject )) return E_NOINTERFACE; *out = o; return S_OK; }
static ULONG WINAPI o_ref( IDWriteInlineObject *o ) { return 2; }
static HRESULT WINAPI o_draw( IDWriteInlineObject *o, void *c, IDWriteTextRenderer *r, FLOAT x, FLOAT y, BOOL s, BOOL rtl, IUnknown *e ) { return S_OK; }
static HRESULT WINAPI o_metrics( IDWriteInlineObject *o, DWRITE_INLINE_OBJECT_METRICS *m ) { m->width = 40; m->height = 10; m->baseline = 10; m->supportsSideways = FALSE; return S_OK; }
static HRESULT WINAPI o_over( IDWriteInlineObject *o, DWRITE_OVERHANG_METRICS *m ) { memset( m, 0, sizeof(*m) ); return S_OK; }
static HRESULT WINAPI o_break( IDWriteInlineObject *o, DWRITE_BREAK_CONDITION *b, DWRITE_BREAK_CONDITION *a ) { struct box *x = (struct box *)o; *b = x->before; *a = x->after; return x->hr; }
static IDWriteInlineObjectVtbl o_vtbl = { o_qi, o_ref, o_ref, o_draw, o_metrics, o_over, o_break };
static struct box A = { { &o_vtbl } }, B = { { &o_vtbl } };
static IDWriteFactory *f; static IDWriteTextFormat *fmt;
static const char *cond[4] = { "neutral", "can", "maynot", "must" };

/* sets A and B on the given ranges, prints one mark per cluster (x may wrap after, - may not) and the line count at width 50 */
static void run( const WCHAR *text, int a0, int alen, int b0, int blen )
{
    IDWriteTextLayout *l; DWRITE_CLUSTER_METRICS cm[16]; DWRITE_TEXT_METRICS m; UINT32 n = 0, i; DWRITE_TEXT_RANGE r; FLOAT min = 0;
    IDWriteFactory_CreateTextLayout( f, text, lstrlenW( text ), fmt, 50.0f, 100.0f, &l );
    r.startPosition = a0; r.length = alen; if (alen) IDWriteTextLayout_SetInlineObject( l, &A.iface, r );
    r.startPosition = b0; r.length = blen; if (blen) IDWriteTextLayout_SetInlineObject( l, &B.iface, r );
    memset( cm, 0, sizeof(cm) ); IDWriteTextLayout_GetClusterMetrics( l, cm, 16, &n ); IDWriteTextLayout_GetMetrics( l, &m ); IDWriteTextLayout_DetermineMinWidth( l, &min );
    printf( " " ); for (i = 0; i < n; i++) printf( "%c%s", cm[i].canWrapLineAfter ? 'x' : '-', cm[i].isNewline ? cm[i].isWhitespace ? "ns" : "n" : cm[i].isSoftHyphen ? "h" : cm[i].isWhitespace ? "s" : "" );
    printf( "/%u/%.0f", m.lineCount, min );
    IDWriteTextLayout_Release( l );
}
/* the lines: length, trailing whitespace, newline length, height, baseline */
static void lines( const char *name, const WCHAR *text, int a0, int alen, int b0, int blen, int after, int before, FLOAT size )
{
    IDWriteTextLayout *l; DWRITE_LINE_METRICS lm[8]; DWRITE_TEXT_METRICS m; UINT32 n = 0, i; DWRITE_TEXT_RANGE r = { 0, 100 };
    IDWriteFactory_CreateTextLayout( f, text, lstrlenW( text ), fmt, 50.0f, 100.0f, &l ); if (size) IDWriteTextLayout_SetFontSize( l, size, r );
    A.before = B.after = DWRITE_BREAK_CONDITION_NEUTRAL; A.after = after; B.before = before;
    r.startPosition = a0; r.length = alen; if (alen) IDWriteTextLayout_SetInlineObject( l, &A.iface, r );
    r.startPosition = b0; r.length = blen; if (blen) IDWriteTextLayout_SetInlineObject( l, &B.iface, r );
    IDWriteTextLayout_GetLineMetrics( l, lm, 8, &n ); IDWriteTextLayout_GetMetrics( l, &m );
    printf( "%-46s width %.0f/%.0f, height %.1f:", name, m.width, m.widthIncludingTrailingWhitespace, m.height );
    for (i = 0; i < n && i < 8; i++) printf( " (%u %u %u, %.1f %.1f)", lm[i].length, lm[i].trailingWhitespaceLength, lm[i].newlineLength, lm[i].height, lm[i].baseline );
    printf( "\n" ); IDWriteTextLayout_Release( l );
}
static void table( const char *name, const WCHAR *text, int a0, int alen, int b0, int blen )
{
    int a, b;
    printf( "%s (rows: after of A, columns: before of B: neutral, can, maynot, must)\n", name );
    for (a = 0; a < 4; a++)
    {
        printf( "  %-8s", cond[a] );
        for (b = 0; b < 4; b++) { A.before = B.after = DWRITE_BREAK_CONDITION_NEUTRAL; A.after = a; B.before = b; run( text, a0, alen, b0, blen ); }
        printf( "\n" );
    }
}
static void row( const char *name, const WCHAR *text, int a0, int alen )
{
    int k, c;
    for (k = 0; k < 2; k++)
    {
        printf( "%-38s %-6s", name, k ? "after" : "before" );
        for (c = 0; c < 4; c++) { A.before = k ? DWRITE_BREAK_CONDITION_NEUTRAL : c; A.after = k ? c : DWRITE_BREAK_CONDITION_NEUTRAL; run( text, a0, alen, 0, 0 ); }
        printf( "\n" );
    }
}

int main( void )
{
    IDWriteTextAnalyzer *an;
    CoInitialize( NULL );
    if (FAILED(DWriteCreateFactory( DWRITE_FACTORY_TYPE_ISOLATED, &IID_IDWriteFactory, (IUnknown **)&f ))) return 1;
    IDWriteFactory_CreateTextAnalyzer( f, &an );
    IDWriteFactory_CreateTextFormat( f, L"Tahoma", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"en-us", &fmt );
    printf( "marks: x = may wrap after the cluster, - = may not; then the line count at width 50 and the minimal width; boxes are 40 wide\n" );
    table( "two objects", L"\xfffc\xfffc", 0, 1, 1, 1 );
    table( "two objects of three characters", L"\xfffc\xfffc\xfffc\xfffc\xfffc\xfffc", 0, 3, 3, 3 );
    table( "two objects over letters", L"ab", 0, 1, 1, 1 );
    table( "two objects over spaces", L"  ", 0, 1, 1, 1 );
    table( "objects, a space between them", L"\xfffc \xfffc", 0, 1, 2, 1 );
    table( "objects, a letter between them", L"\xfffc" L"a\xfffc", 0, 1, 2, 1 );
    table( "objects, zero width space between", L"\xfffc\x200b\xfffc", 0, 1, 2, 1 );
    printf( "one object; columns: neutral, can, maynot, must\n" );
    row( "alone", L"\xfffc", 0, 1 );
    row( "a [] b", L"a\xfffc" L"b", 1, 1 );
    row( "a[]b, over a letter", L"axb", 1, 1 );
    row( "a[]b, over three letters", L"axyzb", 1, 3 );
    row( "a [] b with spaces", L"a \xfffc b", 2, 1 );
    row( "ab[] at the end", L"ab\xfffc", 2, 1 );
    row( "[]ab at the start", L"\xfffc" L"ab", 0, 1 );
    row( "a[],b comma", L"a\xfffc,b", 1, 1 );
    row( "(a[])b bracket", L"(\xfffc)b", 1, 1 );
    row( "object over a line feed", L"a\nb", 1, 1 );
    row( "object over a soft hyphen", L"a\x00ad" L"b", 1, 1 );
    row( "object over a space", L"a b", 1, 1 );
    row( "object over a hyphen", L"a-b", 1, 1 );
    row( "object, then line feed", L"\xfffc\nb", 0, 1 );
    A.hr = E_FAIL; row( "GetBreakConditions fails: a[]b", L"a\xfffc" L"b", 1, 1 ); A.hr = S_OK;
    /* a cluster of two characters before the object, and no wrapping at all */
    row( "surrogate pair, then object", L"\xd83d\xde00\xfffc", 2, 1 );
    row( "carriage return + line feed, then []", L"a\r\n\xfffc", 3, 1 );
    row( "object over 'a b'", L"xa by", 1, 3 ); row( "object over ' ab'", L"x aby", 1, 3 ); row( "object over 'ab '", L"xab y", 1, 3 ); row( "object over 3 spaces", L"x   y", 1, 3 ); row( "object over 'a' and a line feed", L"xa\ny", 1, 2 ); row( "object over a line feed and 'a'", L"x\nay", 1, 2 );
    lines( "alone, must after", L"\xfffc", 0, 1, 0, 0, 3, 0, 0 ); lines( "alone, must after, font size 20", L"\xfffc", 0, 1, 0, 0, 3, 0, 20 );
    lines( "a[], must after", L"a\xfffc", 1, 1, 0, 0, 3, 0, 0 ); lines( "a[], must after, font size 20", L"a\xfffc", 1, 1, 0, 0, 3, 0, 20 ); lines( "a []b, must after", L"a \xfffc" L"b", 2, 1, 0, 0, 3, 0, 0 ); lines( "[][], must between", L"\xfffc\xfffc", 0, 1, 1, 1, 3, 0, 0 );
    lines( "a[], must before", L"a\xfffc", 0, 0, 1, 1, 0, 3, 0 ); lines( "a  [], must before", L"a  \xfffc", 0, 0, 3, 1, 0, 3, 0 ); lines( "a[] [] , must after the first", L"a\xfffc \xfffc ", 1, 1, 3, 1, 3, 0, 0 );
    lines( "object over a line feed", L"a\nb", 1, 1, 0, 0, 0, 0, 0 ); lines( "object over a line feed at the end", L"a\n", 1, 1, 0, 0, 0, 0, 0 ); lines( "object over a space", L"a b", 1, 1, 0, 0, 0, 0, 0 ); lines( "object over a space at the end", L"a ", 1, 1, 0, 0, 0, 0, 0 ); lines( "object over spaces, wide text", L"abcdefghij kl", 10, 1, 0, 0, 0, 0, 0 );
    lines( "a, two spaces, line feed, b", L"a  \nb", 0, 0, 0, 0, 0, 0, 0 ); lines( "a, 20 spaces, line feed, b", L"a                    \nb", 0, 0, 0, 0, 0, 0, 0 ); lines( "a, two spaces", L"a  ", 0, 0, 0, 0, 0, 0, 0 ); lines( "a, space, object over a line feed, b", L"a \nb", 2, 1, 0, 0, 0, 0, 0 );
    lines( "wide text, line feed, b", L"abcdefghijklm\nb", 0, 0, 0, 0, 0, 0, 0 ); lines( "two wide words, line feeds", L"abcdefghi jklmnopq\n\nb", 0, 0, 0, 0, 0, 0, 0 ); lines( "carriage return and line feed", L"a \r\nb\r\n", 0, 0, 0, 0, 0, 0, 0 );
    lines( "[], line feed", L"\xfffc\n", 0, 1, 0, 0, 0, 0, 0 ); lines( "text, line feed", L"a\n", 0, 0, 0, 0, 0, 0, 0 );
    IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_NO_WRAP ); printf( "no wrapping:\n" );
    row( "a [] b", L"a\xfffc" L"b", 1, 1 ); row( "alone", L"\xfffc", 0, 1 ); table( "two objects", L"\xfffc\xfffc", 0, 1, 1, 1 );
    IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_CHARACTER ); printf( "break at any character:\n" );
    row( "a [] b", L"a\xfffc" L"b", 1, 1 ); table( "two objects over letters", L"ab", 0, 1, 1, 1 );
    IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_EMERGENCY_BREAK ); printf( "emergency break:\n" );
    row( "a [] b", L"a\xfffc" L"b", 1, 1 ); table( "two objects over letters", L"ab", 0, 1, 1, 1 );
    IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_WHOLE_WORD ); printf( "whole word:\n" );
    row( "a [] b", L"a\xfffc" L"b", 1, 1 ); table( "two objects over letters", L"ab", 0, 1, 1, 1 );
    IDWriteTextFormat_SetWordWrapping( fmt, DWRITE_WORD_WRAPPING_WRAP );
    printf( "no object, plain U+FFFC:" ); run( L"\xfffc\xfffc", 0, 0, 0, 0 ); run( L"a\xfffc" L"b", 0, 0, 0, 0 ); run( L"a \xfffc b", 0, 0, 0, 0 ); printf( "\n" );
    return 0;
}
