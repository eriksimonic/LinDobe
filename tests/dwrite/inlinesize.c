/* inlinesize.c: when does a text layout ask an inline object for its size again? The object changes its size between the
 * calls, as an inline-block in Adobe's UXP panels does when its text arrives later.
 * x86_64-w64-mingw32-gcc -O1 -o inlinesize.exe inlinesize.c -ldwrite -luuid
 * Run it on Windows and in Wine and compare. */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <dwrite_3.h>
#include <stdio.h>
#include <math.h>

static float width = 20.0f, height = 10.0f; static int asked, broke;
static HRESULT WINAPI o_qi( IDWriteInlineObject *o, REFIID iid, void **out ) { *out = NULL; if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IDWriteInlineObject )) return E_NOINTERFACE; *out = o; return S_OK; }
static ULONG WINAPI o_ref( IDWriteInlineObject *o ) { return 2; }
static HRESULT WINAPI o_draw( IDWriteInlineObject *o, void *c, IDWriteTextRenderer *r, FLOAT x, FLOAT y, BOOL s, BOOL rtl, IUnknown *e ) { return S_OK; }
static HRESULT WINAPI o_metrics( IDWriteInlineObject *o, DWRITE_INLINE_OBJECT_METRICS *m ) { asked++; m->width = width; m->height = height; m->baseline = height; m->supportsSideways = FALSE; return S_OK; }
static HRESULT WINAPI o_over( IDWriteInlineObject *o, DWRITE_OVERHANG_METRICS *m ) { memset( m, 0, sizeof(*m) ); return S_OK; }
static HRESULT WINAPI o_break( IDWriteInlineObject *o, DWRITE_BREAK_CONDITION *b, DWRITE_BREAK_CONDITION *a ) { broke++; *a = *b = DWRITE_BREAK_CONDITION_NEUTRAL; return S_OK; }
static IDWriteInlineObjectVtbl o_vtbl = { o_qi, o_ref, o_ref, o_draw, o_metrics, o_over, o_break };
static IDWriteInlineObject obj1 = { &o_vtbl }, obj2 = { &o_vtbl };

static float drawn[4]; static int ndrawn;
static HRESULT WINAPI r_qi( IDWriteTextRenderer *o, REFIID iid, void **out ) { *out = NULL; if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IDWritePixelSnapping ) && !IsEqualGUID( iid, &IID_IDWriteTextRenderer )) return E_NOINTERFACE; *out = o; return S_OK; }
static ULONG WINAPI r_ref( IDWriteTextRenderer *o ) { return 2; }
static HRESULT WINAPI r_snap( IDWriteTextRenderer *o, void *c, BOOL *d ) { *d = TRUE; return S_OK; }
static HRESULT WINAPI r_trans( IDWriteTextRenderer *o, void *c, DWRITE_MATRIX *m ) { DWRITE_MATRIX i = { 1, 0, 0, 1, 0, 0 }; *m = i; return S_OK; }
static HRESULT WINAPI r_ppd( IDWriteTextRenderer *o, void *c, FLOAT *f ) { *f = 1.0f; return S_OK; }
static HRESULT WINAPI r_run( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE m, const DWRITE_GLYPH_RUN *r, const DWRITE_GLYPH_RUN_DESCRIPTION *d, IUnknown *e ) { return S_OK; }
static HRESULT WINAPI r_ul( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, const DWRITE_UNDERLINE *u, IUnknown *e ) { return S_OK; }
static HRESULT WINAPI r_st( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, const DWRITE_STRIKETHROUGH *u, IUnknown *e ) { return S_OK; }
static HRESULT WINAPI r_obj( IDWriteTextRenderer *o, void *c, FLOAT x, FLOAT y, IDWriteInlineObject *i, BOOL s, BOOL rtl, IUnknown *e ) { if (ndrawn < 4) drawn[ndrawn++] = x; return S_OK; }
static IDWriteTextRendererVtbl r_vtbl = { r_qi, r_ref, r_ref, r_snap, r_trans, r_ppd, r_run, r_ul, r_st, r_obj };
static IDWriteTextRenderer rend = { &r_vtbl };

static IDWriteFactory *f; static IDWriteTextFormat *fmt; static IDWriteTextLayout *l; static IDWriteTextLayout3 *l3;
static const DWRITE_TEXT_RANGE r0 = { 0, 1 }, r1 = { 1, 1 }, all = { 0, 2 }, none = { 0, 0 };

static void fresh( void )
{
    if (l3) IDWriteTextLayout3_Release( l3 ); if (l) IDWriteTextLayout_Release( l ); l3 = NULL;
    IDWriteFactory_CreateTextLayout( f, L"\xfffc\xfffc", 2, fmt, 300.0f, 100.0f, &l );
    IDWriteTextLayout_QueryInterface( l, &IID_IDWriteTextLayout3, (void **)&l3 );
    width = 20.0f; height = 10.0f;
    IDWriteTextLayout_SetInlineObject( l, &obj1, r0 ); IDWriteTextLayout_SetInlineObject( l, &obj2, r1 );
}
/* two boxes in a row: total width, line count, height, and where the second one is drawn */
static void show( const char *what )
{
    DWRITE_TEXT_METRICS m; DWRITE_CLUSTER_METRICS cm[4]; DWRITE_HIT_TEST_METRICS h; DWRITE_LINE_METRICS lm[4]; UINT32 n = 0, k = 0; FLOAT x = 0, y = 0, min = 0; int a, b;
    asked = broke = 0; memset( &m, 0, sizeof(m) );
    IDWriteTextLayout_GetMetrics( l, &m ); a = asked; b = broke;
    memset( cm, 0, sizeof(cm) ); IDWriteTextLayout_GetClusterMetrics( l, cm, 4, &n ); IDWriteTextLayout_GetLineMetrics( l, lm, 4, &k );
    IDWriteTextLayout_HitTestTextPosition( l, 1, FALSE, &x, &y, &h ); IDWriteTextLayout_DetermineMinWidth( l, &min );
    ndrawn = 0; drawn[1] = -1; IDWriteTextLayout_Draw( l, NULL, &rend, 0, 0 );
    printf( "%-44s width %3.0f, lines %u, height %3.0f, cluster %3.0f, second at %3.0f/%3.0f, min %3.0f | asked %d, breaks %d\n", what, m.width, m.lineCount, m.height, cm[0].width, x, drawn[1], min, a, b );
}
#define STEP( name, code ) do { fresh(); show( "" ); width = 50.0f; height = 30.0f; code; show( name ); } while (0)

int main( void )
{
    CoInitialize( NULL );
    if (FAILED(DWriteCreateFactory( DWRITE_FACTORY_TYPE_ISOLATED, &IID_IDWriteFactory, (IUnknown **)&f ))) return 1;
    IDWriteFactory_CreateTextFormat( f, L"Tahoma", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"en-us", &fmt );
    printf( "each step: a new layout with two boxes of 20 x 10, measured (first line), then both become 50 x 30, then the call\n" );
    STEP( "nothing", (void)0 );
    STEP( "SetMaxWidth, same value", IDWriteTextLayout_SetMaxWidth( l, 300.0f ) );
    STEP( "SetMaxWidth, other value", IDWriteTextLayout_SetMaxWidth( l, 280.0f ) );
    STEP( "SetMaxWidth 60 (needs two lines)", IDWriteTextLayout_SetMaxWidth( l, 60.0f ) );
    STEP( "SetMaxHeight, other value", IDWriteTextLayout_SetMaxHeight( l, 90.0f ) );
    STEP( "SetMaxHeight, same value", IDWriteTextLayout_SetMaxHeight( l, 100.0f ) );
    STEP( "SetInlineObject, same object", IDWriteTextLayout_SetInlineObject( l, &obj1, r0 ) );
    STEP( "SetInlineObject, NULL and back", IDWriteTextLayout_SetInlineObject( l, NULL, r0 ); IDWriteTextLayout_SetInlineObject( l, &obj1, r0 ) );
    STEP( "SetFontSize, same value", IDWriteTextLayout_SetFontSize( l, 10.0f, all ) );
    STEP( "SetFontSize, other value", IDWriteTextLayout_SetFontSize( l, 11.0f, all ) );
    STEP( "SetWordWrapping, same value", IDWriteTextLayout_SetWordWrapping( l, DWRITE_WORD_WRAPPING_WRAP ) );
    STEP( "SetWordWrapping, other value", IDWriteTextLayout_SetWordWrapping( l, DWRITE_WORD_WRAPPING_NO_WRAP ) );
    STEP( "SetTextAlignment, other value", IDWriteTextLayout_SetTextAlignment( l, DWRITE_TEXT_ALIGNMENT_TRAILING ) );
    STEP( "SetParagraphAlignment, other value", IDWriteTextLayout_SetParagraphAlignment( l, DWRITE_PARAGRAPH_ALIGNMENT_FAR ) );
    STEP( "SetLineSpacing, other value", IDWriteTextLayout_SetLineSpacing( l, DWRITE_LINE_SPACING_METHOD_UNIFORM, 40.0f, 30.0f ) );
    STEP( "SetIncrementalTabStop, other value", IDWriteTextLayout_SetIncrementalTabStop( l, 33.0f ) );
    STEP( "SetTextAlignment, same value", IDWriteTextLayout_SetTextAlignment( l, DWRITE_TEXT_ALIGNMENT_LEADING ) );
    STEP( "SetUnderline, same value", IDWriteTextLayout_SetUnderline( l, FALSE, all ) );
    STEP( "SetLocaleName, same value", IDWriteTextLayout_SetLocaleName( l, L"en-us", all ) );
    STEP( "SetDrawingEffect, other value", IDWriteTextLayout_SetDrawingEffect( l, (IUnknown *)&obj1, all ) );
    {
        IDWriteTextLayout4 *l4 = NULL; IDWriteFontCollection *coll = NULL; IDWriteFontFallback *fb = NULL; IDWriteFactory2 *f2 = NULL; IDWriteTypography *ty = NULL; DWRITE_TRIMMING trim = { DWRITE_TRIMMING_GRANULARITY_NONE, 0, 0 }; DWRITE_LINE_SPACING ls = { DWRITE_LINE_SPACING_METHOD_DEFAULT, 0, 0, 0, DWRITE_FONT_LINE_GAP_USAGE_DEFAULT };
        IDWriteFactory_GetSystemFontCollection( f, &coll, FALSE ); IDWriteFactory_CreateTypography( f, &ty ); IDWriteFactory_QueryInterface( f, &IID_IDWriteFactory2, (void **)&f2 ); if (f2) IDWriteFactory2_GetSystemFontFallback( f2, &fb );
        STEP( "SetTrimming, same value", IDWriteTextLayout_SetTrimming( l, &trim, NULL ) );
        STEP( "SetReadingDirection, same value", IDWriteTextLayout_SetReadingDirection( l, DWRITE_READING_DIRECTION_LEFT_TO_RIGHT ) );
        STEP( "SetFlowDirection, same value", IDWriteTextLayout_SetFlowDirection( l, DWRITE_FLOW_DIRECTION_TOP_TO_BOTTOM ) );
        STEP( "SetIncrementalTabStop, same value", IDWriteTextLayout_SetIncrementalTabStop( l, IDWriteTextLayout_GetIncrementalTabStop( l ) ) );
        STEP( "SetParagraphAlignment, same value", IDWriteTextLayout_SetParagraphAlignment( l, DWRITE_PARAGRAPH_ALIGNMENT_NEAR ) );
        STEP( "SetLineSpacing, same value", IDWriteTextLayout_SetLineSpacing( l, DWRITE_LINE_SPACING_METHOD_DEFAULT, 0.0f, 0.0f ) );
        STEP( "SetFontCollection", IDWriteTextLayout_SetFontCollection( l, coll, all ) );
        STEP( "SetFontFamilyName, same value", IDWriteTextLayout_SetFontFamilyName( l, L"Tahoma", all ) );
        STEP( "SetFontWeight, same value", IDWriteTextLayout_SetFontWeight( l, DWRITE_FONT_WEIGHT_NORMAL, all ) );
        STEP( "SetFontStyle, same value", IDWriteTextLayout_SetFontStyle( l, DWRITE_FONT_STYLE_NORMAL, all ) );
        STEP( "SetFontStretch, same value", IDWriteTextLayout_SetFontStretch( l, DWRITE_FONT_STRETCH_NORMAL, all ) );
        STEP( "SetStrikethrough, same value", IDWriteTextLayout_SetStrikethrough( l, FALSE, all ) );
        STEP( "SetDrawingEffect, same value", IDWriteTextLayout_SetDrawingEffect( l, NULL, all ) );
        STEP( "SetTypography, other value", IDWriteTextLayout_SetTypography( l, ty, all ) );
        STEP( "SetTypography, same value", IDWriteTextLayout_SetTypography( l, NULL, all ) );
        if (l3) STEP( "SetPairKerning, same value", IDWriteTextLayout3_SetPairKerning( l3, FALSE, all ) );
        if (l3) STEP( "SetCharacterSpacing, same value", IDWriteTextLayout3_SetCharacterSpacing( l3, 0.0f, 0.0f, 0.0f, all ) );
        if (l3) STEP( "SetVerticalGlyphOrientation, same value", IDWriteTextLayout3_SetVerticalGlyphOrientation( l3, DWRITE_VERTICAL_GLYPH_ORIENTATION_DEFAULT ) );
        if (l3) STEP( "SetLastLineWrapping, same value", IDWriteTextLayout3_SetLastLineWrapping( l3, IDWriteTextLayout3_GetLastLineWrapping( l3 ) ) );
        if (l3) STEP( "SetOpticalAlignment, same value", IDWriteTextLayout3_SetOpticalAlignment( l3, DWRITE_OPTICAL_ALIGNMENT_NONE ) );
        if (l3) STEP( "SetFontFallback, other value", IDWriteTextLayout3_SetFontFallback( l3, fb ) );
        if (l3) STEP( "SetFontFallback, same value", IDWriteTextLayout3_SetFontFallback( l3, NULL ) );
        if (l3) STEP( "IDWriteTextLayout3 SetLineSpacing, same", IDWriteTextLayout3_SetLineSpacing( l3, &ls ) );
        fresh(); IDWriteTextLayout_QueryInterface( l, &IID_IDWriteTextLayout4, (void **)&l4 );
        if (l4) { DWRITE_FONT_AXIS_VALUE av = { DWRITE_FONT_AXIS_TAG_WEIGHT, 400.0f }; IDWriteTextLayout4_Release( l4 );
            STEP( "SetFontAxisValues", IDWriteTextLayout_QueryInterface( l, &IID_IDWriteTextLayout4, (void **)&l4 ); IDWriteTextLayout4_SetFontAxisValues( l4, &av, 1, all ); IDWriteTextLayout4_Release( l4 ) );
            STEP( "SetAutomaticFontAxes, same value", IDWriteTextLayout_QueryInterface( l, &IID_IDWriteTextLayout4, (void **)&l4 ); IDWriteTextLayout4_SetAutomaticFontAxes( l4, DWRITE_AUTOMATIC_FONT_AXES_NONE ); IDWriteTextLayout4_Release( l4 ) ); }
        STEP( "SetFontSize refused (negative)", IDWriteTextLayout_SetFontSize( l, -1.0f, all ) );
        STEP( "SetFontSize on an empty range", IDWriteTextLayout_SetFontSize( l, 12.0f, none ) );
    }
    if (l3) STEP( "InvalidateLayout", IDWriteTextLayout3_InvalidateLayout( l3 ) );
    return 0;
}
