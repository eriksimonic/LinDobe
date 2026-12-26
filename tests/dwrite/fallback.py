#!/usr/bin/env python3
"""fallback.py WINDOWS.txt WINE.txt: characters for which Windows finds a font and Wine none, by Unicode block (outputs of fallback.exe)."""
import sys, unicodedata, collections
BLOCKS = [l.split(None, 1) for l in """0020 Latin
0370 Greek
0400 Cyrillic
0530 Armenian to Lao
0F00 Tibetan to Hangul Jamo
1200 Ethiopic
13A0 Cherokee
1400 Canadian syllabics
1680 Ogham to Tagbanwa
1780 Khmer
1800 Mongolian to Vedic
1D00 Phonetic extensions
1E00 Latin additional
1F00 Greek extended
2000 General punctuation
2070 Superscripts and subscripts
20A0 Currency
20D0 Combining marks for symbols
2100 Letterlike symbols
2150 Number forms
2190 Arrows
2200 Mathematical operators
2300 Miscellaneous technical
2400 Control pictures, OCR
2460 Enclosed alphanumerics
2500 Box drawing
2580 Block elements
25A0 Geometric shapes
2600 Miscellaneous symbols
2700 Dingbats
27C0 Mathematical symbols A, arrows A
2800 Braille
2900 Arrows B, mathematical symbols B
2A00 Mathematical operators, supplemental
2B00 Miscellaneous symbols and arrows
2C00 Glagolitic, Latin C
2C80 Coptic, Georgian, Tifinagh
2D80 Ethiopic extended to punctuation
2E80 CJK radicals to CJK
A000 Yi to Vai
A640 Cyrillic B to Latin D
A800 Syloti Nagri to Meetei
AC00 Hangul
F900 CJK compatibility
FB00 Alphabetic presentation forms
FB50 Arabic presentation forms
FE00 Variation selectors to small forms
FE70 Arabic presentation forms B
FF00 Halfwidth and fullwidth forms
FFF0 Specials
10000 Old scripts
1D000 Musical symbols, Mayan numerals
1D400 Mathematical alphanumeric symbols
1D800 Sign writing to Adlam
1F000 Mahjong to playing cards
1F100 Enclosed alphanumerics and ideographs, supplement
1F300 Pictographs, emoticons, transport
1F700 Alchemical to arrows C
1F900 Pictographs, supplement and extended
1FB00 Legacy computing""".splitlines()]
def load(p):
    m = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        r, f = l.rstrip('\r\n').split(' ', 1)
        a, b = (int(x, 16) for x in r.split('-'))
        for c in range(a, b + 1): m[c] = f
    return m
win, wine = load(sys.argv[1]), load(sys.argv[2])
start = [(int(a, 16), n) for a, n in BLOCKS] + [(0x20000, '')]
for (a, name), (b, _) in zip(start, start[1:]):
    cs = [c for c in range(a, b) if c in win and win[c] != '-' and 'lacks' not in win[c] and unicodedata.category(chr(c)) not in ('Cn', 'Cc', 'Co', 'Cs')]
    if not cs: continue
    miss = [c for c in cs if wine.get(c, '-') == '-' or 'lacks' in wine[c]]
    top = lambda m, l: ', '.join(f'{f} {n}' for f, n in collections.Counter(m.get(c, '-') for c in l).most_common(3))
    print(f'{a:05X} {name}: Windows {len(cs)} ({top(win, cs)}); Wine misses {len(miss)}' + (f' of them; has {top(wine, [c for c in cs if c not in set(miss)])}' if miss and len(miss) < len(cs) else ''))
