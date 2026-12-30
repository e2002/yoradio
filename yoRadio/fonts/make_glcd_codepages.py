from pathlib import Path
import re, unicodedata, codecs, math
from collections import OrderedDict

ROOT = Path(__file__).resolve().parent.parent
BASE_FILE = ROOT / 'fonts' / 'glcdfont.c'
EN_FILE = ROOT / 'fonts' / 'glcdfont_EN.c'

def load_font(path):
    s=path.read_text()
    m=re.search(r'font\[\]\s*PROGMEM\s*=\s*\{(.*?)\};', s, re.S)
    g=[]
    for line in m.group(1).splitlines():
        line = line.split('//', 1)[0]
        b=[int(x,16) for x in re.findall(r'0x[0-9A-Fa-f]{2}', line)]
        if len(b)==5:
            g.append(bytearray(b))
    assert len(g)==256, (path, len(g))
    return g

BASE = load_font(BASE_FILE)
EN = load_font(EN_FILE)

# manual special glyph definitions: 7 rows x 5 cols, '#' pixel
def from_rows(rows):
    assert len(rows)==7 and all(len(r)==5 for r in rows), rows
    g=bytearray(5)
    for y,row in enumerate(rows):
        for x,ch in enumerate(row):
            if ch=='#': g[x] |= (1<<y)
    return g

def shift_down_1(g):
    return bytearray((b << 1) & 0xFF for b in g)

def add_row_pattern(g, row_y, pattern):
    # pattern is 5-char string
    for x,ch in enumerate(pattern):
        if ch=='#': g[x] |= (1 << row_y)

def clear_row(g, row_y):
    mask = ~(1 << row_y) & 0xFF
    for x in range(5): g[x] &= mask

def add_bottom_hint(g, kind):
    # Lower diacritics live in row 7 (below baseline) and never shift the base glyph up.
    pat = {
        'cedilla': '..#..',
        'ogonek': '.#...',
        'comma': '.#...',
        'dotbelow': '..#..',
    }.get(kind, '..#..')
    add_row_pattern(g, 7, pat)

# Top diacritics occupy rows 0..(height-1). The base letter is compressed from the top
# so its bottom stays on the baseline (row 6) for every glyph.
TOP_PATTERNS = {
    'acute':       ['...#.', '..#..'],
    'grave':       ['.#...', '..#..'],
    'circumflex':  ['..#..', '.#.#.'],
    'tilde':       ['.##.#', '#.##.'],
    'diaeresis':   ['.#.#.'],
    'ring':        ['..#..'],
    'breve':       ['#...#', '.###.'],
    'caron':       ['.#.#.', '..#..'],
    'dot':         ['..#..'],
    'doubleacute': ['..#.#', '.#.#.'],
    'macron':      ['.###.'],
}

def glyph_top_row(g):
    for y in range(7):
        if any((g[x] >> y) & 1 for x in range(5)):
            return y
    return 7

def compress_to_top(g, dest_top):
    src_top = glyph_top_row(g)
    out = bytearray(g)
    # Remove any accidental row 7 so base never crosses the baseline unexpectedly.
    for x in range(5):
        out[x] &= 0x7F
    if src_top >= 6 or src_top >= dest_top:
        return out
    src_h = 7 - src_top
    dst_h = 7 - dest_top
    res = bytearray(5)
    for dy in range(dst_h):
        if dst_h <= 1:
            sy = src_top
        else:
            sy = src_top + (dy * (src_h - 1) + (dst_h - 1) // 2) // (dst_h - 1)
        sy = min(6, max(src_top, sy))
        out_y = dest_top + dy
        for x in range(5):
            if (out[x] >> sy) & 1:
                res[x] |= (1 << out_y)
    return res

def add_top_accent(g, mark):
    pattern = TOP_PATTERNS.get(mark, TOP_PATTERNS['dot'])
    ah = len(pattern)
    out = compress_to_top(g, ah)
    for r, rowpat in enumerate(pattern):
        add_row_pattern(out, r, rowpat)
    return out
MARK_NAMES = {
    0x0301:'acute',0x0300:'grave',0x0302:'circumflex',0x0303:'tilde',
    0x0308:'diaeresis',0x030A:'ring',0x0306:'breve',0x030C:'caron',
    0x0307:'dot',0x030B:'doubleacute',0x0304:'macron',
    0x0327:'cedilla',0x0328:'ogonek',0x0326:'comma',0x0323:'dotbelow',
}

SPECIAL_BASE = {
    'ł':'l','Ł':'L','đ':'d','Đ':'D','ø':'o','Ø':'O','ħ':'h','Ħ':'H',
    'ŧ':'t','Ŧ':'T','ı':'i','ß':'s','æ':'a','Æ':'A','œ':'o','Œ':'O',
    'þ':'t','Þ':'T','ð':'d','Ð':'D','ƒ':'f','µ':'u',
}

STROKE_CHARS = set('łŁđĐøØħĦŧŦ')

def glyph_from_latin(ch):
    base_ch = None
    marks = []
    src = ch
    if ch in SPECIAL_BASE:
        base_ch = SPECIAL_BASE[ch]
    else:
        decomp = unicodedata.normalize('NFKD', ch)
        ascii_part = ''
        for c in decomp:
            o = ord(c)
            if 0x300 <= o <= 0x36F:
                m = MARK_NAMES.get(o)
                if m and m not in marks: marks.append(m)
            elif o < 128:
                ascii_part += c
        # Some letters like ą/ę decompose to base + ogonek, good.
        if len(ascii_part)==1 and ascii_part.isalpha():
            base_ch = ascii_part
    if base_ch is None or not (0x20 <= ord(base_ch) <= 0x7E):
        return None
    g = bytearray(BASE[ord(base_ch)])
    is_upper = base_ch.isupper()
    if ch == 'ı':
        clear_row(g, 0)   # dotless i: keep baseline and top line intact
        return g
    # remove existing dot for i/j when accenting to avoid double markers
    if base_ch in 'ij' and marks:
        clear_row(g, 0)
    if ch in STROKE_CHARS:
        # slash/hint across the letter
        if is_upper:
            # base occupies rows 0..6; shift down and keep? no, add slash inside
            ys = [(4,0),(3,1),(2,2),(1,3),(0,4)] # x,y diagonal
        else:
            ys = [(4,2),(3,3),(2,4),(1,5),(0,6)]
        for x,y in ys:
            if 0 <= x < 5 and 0 <= y < 7:
                g[x] |= (1 << y)
        if ch in 'łŁ':
            # make slash clearly visible
            pass
        return g
    bottom_marks = [m for m in marks if m in ('cedilla','ogonek','comma','dotbelow')]
    top_marks = [m for m in marks if m not in ('cedilla','ogonek','comma','dotbelow')]
    if top_marks:
        g = add_top_accent(g, top_marks[0])
    for m in bottom_marks:
        add_bottom_hint(g, m)
    return g

# pull useful glyphs from EN (CP437)
EN_GLYPH = {
    '¡': EN[0xAD], '¬': EN[0xAA], '½': EN[0xAB], '¼': EN[0xAC], '«': EN[0xAE], '»': EN[0xAF],
    'ß': EN[0xE1], 'µ': EN[0xE6], '±': EN[0xF1], '÷': EN[0xF6], '°': EN[0xF8], '·': EN[0xFA],
    '²': EN[0xFD], '£': EN[0x9C], '¢': EN[0x9B], '¥': EN[0x9D], 'ƒ': EN[0x9F],
}

CUSTOM = {}
def reg(ch, rows): CUSTOM[ch] = from_rows(rows)

reg('€', [
    '.###.',
    '#...#',
    '#....',
    '####.',
    '#....',
    '####.',
    '.###.',
])
# quotes / punctuation
reg('‚', ['.....','.....','.....','..#..','..#..','.#...','.....'])
reg('„', ['.....','.....','.....','.#.#.','.#.#.','#.#..','.....'])
reg('…', ['.....','.....','.....','.....','.....','.....','#.#.#'])
reg('‘', ['..#..','..#..','.#...','.....','.....','.....','.....'])
reg('’', ['..#..','..#..','.#...','.....','.....','.....','.....'])
reg('“', ['.#.#.','.#.#.','#.#..','.....','.....','.....','.....'])
reg('”', ['.#.#.','.#.#.','#.#..','.....','.....','.....','.....'])
reg('•', ['.....','.....','.....','.###.','.###.','.###.','.....'])
reg('–', ['.....','.....','.....','.###.','.....','.....','.....'])
reg('—', ['.....','.....','.....','#####','.....','.....','.....'])
reg('†', ['..#..','..#..','#####','..#..','..#..','..#..','..#..'])
reg('‡', ['..#..','#####','..#..','#####','..#..','..#..','..#..'])
reg('‰', ['##..#','##.#.','...#.','..#..','.#...','.#.##','#..##'])
reg('‹', ['.....','...#.','..#..','.#...','..#..','...#.','.....'])
reg('›', ['.....','.#...','..#..','...#.','..#..','.#...','.....'])
reg('™', ['##.#.','#.#.#','..#..','..#..','..#..','..#..','..#..']) # TM-ish
reg('©', ['.....','.###.','#...#','#.#.#','#...#','.###.','.....'])
reg('®', ['.....','.###.','#...#','#.#.#','#.#.#','#...#','.###.'])
reg('¦', ['..#..','..#..','..#..','.....','..#..','..#..','..#..'])
reg('§', ['.....','.####','#....','.###.','....#','####.','.....'])
reg('¤', ['.....','#...#','.###.','#.#.#','.###.','#...#','.....'])
reg('¨', ['.#.#.','.....','.....','.....','.....','.....','.....'])
reg('¯', ['#####','.....','.....','.....','.....','.....','.....'])
reg('´', ['...#.','..#..','.....','.....','.....','.....','.....'])
reg('¸', ['.....','.....','.....','.....','.....','..#..','.#...'])
reg('¡', ['..#..','.....','..#..','..#..','..#..','..#..','..#..'])
reg('¿', ['..#..','..#..','..#..','..#..','.....','..#..','.....'])
reg('°', ['.....','..#..','.#.#.','..#..','.....','.....','.....'])
reg('±', ['..#..','.#.#.','#####','.#.#.','..#..','.....','#####'])
reg('¶', ['.....','.####','#.#.#','#.#.#','.####','..#..','..#..'])
reg('·', ['.....','.....','.....','..#..','.....','.....','.....'])
reg('№', ['#...#','##..#','#.#.#','#..##','#...#','#...#','#...#']) # N-like hint
reg('¬', ['.....','.....','.....','#####','....#','.....','.....'])
reg('ª', ['..#..','.#.#.','..#..','.....','.....','.....','.....'])
reg('º', ['.....','.###.','.#.#.','.###.','.....','.....','.....'])
reg('¹', ['..#..','.##..','..#..','..#..','.###.','.....','.....'])
reg('³', ['###..','...#.','.##..','...#.','###..','.....','.....'])
reg('¼', ['#..#.','#.#..','###..','...#.','..#.#','.#..#','....#'])
reg('¾', ['###.#','...#.','.##..','...#.','..#.#','.#..#','....#'])
reg('×', ['.....','#...#','.#.#.','..#..','.#.#.','#...#','.....'])
reg('÷', ['.....','..#..','.....','#####','.....','..#..','.....'])
reg('Þ', ['#....','#....','####.','#...#','#...#','####.','#....'])
reg('þ', ['#....','#....','####.','#...#','#...#','####.','#....'])
reg('Ð', ['.#...','.#...','####.','.#..#','.#..#','####.','.#...'])
reg('ð', ['..#.#','.#...','.###.','#...#','#...#','#...#','.###.'])
reg('Æ', ['..##.','.#.#.','#..#.','#####','#..#.','#..#.','#..#.'])
reg('æ', ['.....','.....','.###.','#.#..','#####','#.#..','.###.'])
reg('Œ', ['.####','#.#..','#.#..','#.###','#.#..','#.#..','.####'])
reg('œ', ['.....','.....','.####','#.#..','#.###','#.#..','.####'])
reg('Ø', ['.###.','#..##','#.#.#','#.#.#','#.#.#','##..#','.###.'])
reg('ø', ['.....','.....','.###.','#..##','#.#.#','##..#','.###.'])
reg('Ħ', ['#.#..','#.#..','#####','#.#..','#.#..','#.#..','#.#..']) # rough
reg('ħ', ['#....','#....','####.','#...#','#...#','#...#','#...#'])
reg('Ŧ', ['..#..','..#..','#####','..#..','..#..','..#..','..#..'])
reg('ŧ', ['..#..','...#.','####.','..#..','..#..','..#..','..#..'])

# special for CP1251 source glyphs
CP1251_EXTRA_MAP = {
    'Ѓ':0xC3,'ѓ':0xE3,'Ќ':0xCA,'ќ':0xEA,'Ў':0xD3,'ў':0xF3,
    'Ј':ord('J'),'ј':ord('j'),'Ѕ':ord('S'),'ѕ':ord('s'),'І':ord('I'),'і':ord('i'),
    'Є':0xDD,'є':0xFD,'Ї':0xB2,'ї':0xB3,'Ґ':0xC3,'ґ':0xE3,
    'Љ':0xCB,'љ':0xEB,'Њ':0xCD,'њ':0xED,'Ћ':0xD7,'ћ':0xE7,
    'Џ':0xD6,'џ':0xE6,'Ђ':0x8E,'ђ':0x9E,
}

def make_cp1251():
    g=[bytearray(BASE[i]) for i in range(256)]
    # keep existing Cyrillic at A8/B8/C0..FF from old glcdfont
    for i in list(range(0xC0,0x100))+[0xA8,0xB8]:
        g[i]=bytearray(BASE[i])
    # generate 0x80..0xBF from CP1251
    for b in range(0x80,0xC0):
        try:
            ch=bytes([b]).decode('cp1251')
        except Exception:
            continue
        if ch in ('Ё','ё'): continue
        gl=None
        if ch in CP1251_EXTRA_MAP:
            src=CP1251_EXTRA_MAP[ch]
            gl=bytearray(BASE[src])
            # add accent hints for some derived letters
            if ch in ('Ѓ','ѓ','Ќ','ќ'):
                gl=add_top_accent(gl, 'acute')
            elif ch in ('Ў','ў'):
                gl=add_top_accent(gl, 'breve')
            elif ch in ('Ї','ї'):
                gl=add_top_accent(gl, 'diaeresis')
        elif ch in CUSTOM:
            gl=bytearray(CUSTOM[ch])
        elif ch in EN_GLYPH:
            gl=bytearray(EN_GLYPH[ch])
        elif ch in ('°','·','±','µ','«','»'):
            gl=bytearray(CUSTOM.get(ch, EN_GLYPH.get(ch, BASE[ord(ch)] if ord(ch)<128 else BASE[ord('?')])))
        elif ch.isalpha():
            gl=glyph_from_latin(ch)
        if gl is None:
            # fallback hint by ASCII if any, else '?'
            base = unicodedata.normalize('NFKD', ch)
            ascii_ch = ''.join(c for c in base if ord(c)<128 and c.isalnum())
            gl = bytearray(BASE[ord(ascii_ch[0])]) if ascii_ch else bytearray(BASE[ord('?')])
        g[b]=gl
    return g

def make_codepage(codec):
    g=[bytearray(BASE[i]) for i in range(128)] + [bytearray(5) for _ in range(128)]
    for b in range(0x80,0x100):
        try:
            ch=bytes([b]).decode(codec)
        except Exception:
            g[b]=bytearray(5)
            continue
        gl=None
        if ch in CUSTOM:
            gl=bytearray(CUSTOM[ch])
        elif ch in EN_GLYPH:
            gl=bytearray(EN_GLYPH[ch])
        elif ch.isalpha():
            gl=glyph_from_latin(ch)
        elif ch == '\xa0' or ch == '\xad':
            gl=bytearray(5)
        elif ord(ch) < 128:
            gl=bytearray(BASE[ord(ch)])
        if gl is None:
            decomp=unicodedata.normalize('NFKD', ch)
            ascii_ch=''.join(c for c in decomp if ord(c)<128 and c.isalnum())
            if ascii_ch:
                gl=bytearray(BASE[ord(ascii_ch[0])])
            else:
                gl=bytearray(BASE[ord('?')])
        g[b]=gl
    return g

CODECS = OrderedDict([
    ('CP1251','cp1251'),
    ('CP1252','cp1252'),
    ('CP1250','cp1250'),
    ('CP1254','cp1254'),
])

def build_encoding(codec):
    chars=[]
    for b in range(0x80,0x100):
        try:
            ch=bytes([b]).decode(codec)
        except Exception:
            continue
        chars.append((ord(ch), b))
    # dedupe codepoints if any
    d={}
    for u,b in chars:
        if u not in d: d[u]=b
    pairs=sorted(d.items())
    # upper map
    upper=list(range(256))
    for b in range(256):
        if b<0x80:
            ch=chr(b)
        else:
            try: ch=bytes([b]).decode(codec)
            except Exception: continue
        up=ch.upper()
        if len(up)==1:
            try:
                ub=up.encode(codec)
                if len(ub)==1: upper[b]=ub[0]
            except Exception: pass
    # CP1254 Turkish special
    if codec=='cp1254':
        # i -> İ (0xDD), ı -> I (0x49) handled by unicode maybe Python upper('ı')='I' yes; 'i'->I not İ; leave
        pass
    return pairs, upper

# fallback latin table U+00C0..U+017F
def build_latin_fallback():
    out=[]
    manual={
        'Æ':'A','æ':'a','Œ':'O','œ':'o','ß':'s','Þ':'T','þ':'t','Ð':'D','ð':'d',
        'Ø':'O','ø':'o','Ł':'L','ł':'l','Đ':'D','đ':'d','Ħ':'H','ħ':'h','Ŧ':'T','ŧ':'t',
        'ı':'i','İ':'I',
    }
    for cp in range(0x00C0,0x0180):
        ch=chr(cp)
        if ch in manual: out.append(manual[ch]); continue
        dec=unicodedata.normalize('NFKD', ch)
        ascii_ch=''.join(c for c in dec if ord(c)<128 and c.isalpha())
        out.append(ascii_ch[0] if ascii_ch else '')
    return out

LATIN_FALLBACK = build_latin_fallback()

# Cyrillic translit for fallback
CYR_TRANSLIT = {
'А':'A','Б':'B','В':'V','Г':'G','Д':'D','Е':'E','Ё':'YO','Ж':'ZH','З':'Z','И':'I','Й':'Y',
'К':'K','Л':'L','М':'M','Н':'N','О':'O','П':'P','Р':'R','С':'S','Т':'T','У':'U','Ф':'F',
'Х':'H','Ц':'TS','Ч':'CH','Ш':'SH','Щ':'SHCH','Ъ':"'",'Ы':'Y','Ь':"'",'Э':'E','Ю':'YU','Я':'YA',
'Ђ':'Dj','Ѓ':'Gj','Є':'Ye','Ѕ':'Dz','І':'I','Ї':'Yi','Ј':'J','Љ':'Lj','Њ':'Nj','Ћ':'C',
'Ќ':'Kj','Ў':'U','Џ':'Dz','Ґ':'G',
}
CYR_TRANSLIT.update({k.lower():v.lower() for k,v in list(CYR_TRANSLIT.items()) if k.lower()!=k})
# fix some lowercase
CYR_TRANSLIT.update({'ё':'yo','ђ':'dj','ѓ':'gj','є':'ye','ѕ':'dz','і':'i','ї':'yi','ј':'j','љ':'lj','њ':'nj','ћ':'c','ќ':'kj','ў':'u','џ':'dz','ґ':'g'})

def emit_header(name, codec, glyphs, outdir):
    pairs, upper = build_encoding(codec)
    lines=[]
    lines.append(f'// Auto-generated display font table: {name} (5x7, 256 glyphs)')
    lines.append(f'// Base ASCII/icons 0x00-0x7F are shared with yoRadio; 0x80-0xFF follow Windows-{name[2:]}.')
    lines.append('#ifndef YOFONT_TABLE_GENERATED_H')
    lines.append('#define YOFONT_TABLE_GENERATED_H')
    lines.append('')
    lines.append('static const unsigned char yofont_data[1280] PROGMEM = {')
    for b in range(256):
        gl=glyphs[b]
        lines.append('  ' + ', '.join(f'0x{x:02X}' for x in gl) + f', // 0x{b:02X}')
    lines.append('};')
    lines.append('')
    lines.append(f'static const uint16_t yofont_unicode[{len(pairs)}] PROGMEM = {{')
    for i in range(0,len(pairs),8):
        chunk=pairs[i:i+8]
        lines.append('  ' + ', '.join(f'0x{u:04X}' for u,b in chunk) + ',')
    lines.append('};')
    lines.append('')
    lines.append(f'static const uint8_t yofont_code[{len(pairs)}] PROGMEM = {{')
    for i in range(0,len(pairs),16):
        chunk=pairs[i:i+16]
        lines.append('  ' + ', '.join(f'0x{b:02X}' for u,b in chunk) + ',')
    lines.append('};')
    lines.append('')
    lines.append('static const uint8_t yofont_upper[256] PROGMEM = {')
    for i in range(0,256,16):
        lines.append('  ' + ', '.join(f'0x{x:02X}' for x in upper[i:i+16]) + ',')
    lines.append('};')
    lines.append('')
    lines.append('static const char yofont_latin_fallback[192] PROGMEM = {')
    for i in range(0,192,16):
        chunk=LATIN_FALLBACK[i:i+16]
        vals=[]
        for c in chunk:
            if c == '': vals.append('0')
            elif c == "'": vals.append("'\\''")
            elif c == '\\': vals.append("'\\\\'")
            else: vals.append("'" + c + "'")
        lines.append('  ' + ', '.join(vals) + ',')
    lines.append('};')
    lines.append('')
    # emit cyrillic translit table sorted by codepoint
    cyr_sorted=sorted(CYR_TRANSLIT.items(), key=lambda kv: ord(kv[0]))
    lines.append(f'static const uint16_t yofont_cyr_unicode[{len(cyr_sorted)}] PROGMEM = {{')
    for i in range(0,len(cyr_sorted),8):
        chunk=cyr_sorted[i:i+8]
        lines.append('  ' + ', '.join(f'0x{ord(k):04X}' for k,v in chunk) + ',')
    lines.append('};')
    lines.append(f'static const char* const yofont_cyr_translit[{len(cyr_sorted)}] PROGMEM = {{')
    for i in range(0,len(cyr_sorted),8):
        chunk=cyr_sorted[i:i+8]
        lines.append('  ' + ', '.join('"'+v.replace('\\','\\\\').replace('"','\\"')+'"' for k,v in chunk) + ',')
    lines.append('};')
    lines.append('#endif')
    out=Path(outdir)/f'glcd_{name.lower()}.h'
    out.write_text('\n'.join(lines)+'\n')
    return out

def emit_legacy_c(path, glyphs):
    lines=[]
    lines.append('#ifndef FONT5X7_H')
    lines.append('#define FONT5X7_H')
    lines.append('')
    lines.append('#ifdef __AVR__')
    lines.append(' #include <avr/io.h>')
    lines.append(' #include <avr/pgmspace.h>')
    lines.append('#elif defined(ESP8266)')
    lines.append(' #include <pgmspace.h>')
    lines.append('#else')
    lines.append(' #define PROGMEM')
    lines.append('#endif')
    lines.append('')
    lines.append('// Classic 5x7 display font, CP1251 + private icons in control codes 0x01-0x1F')
    lines.append('// Generated by fonts/make_glcd_codepages.py. See src/displays/fonts/ for all codepages.')
    lines.append('')
    lines.append('static const unsigned char font[] PROGMEM = {')
    for b in range(256):
        gl=glyphs[b]
        try: ch=bytes([b]).decode('cp1251')
        except Exception: ch=''
        if not ch.isprintable(): ch=''
        comment=f' // 0x{b:02X} {ch}'.rstrip()
        lines.append('  ' + ', '.join(f'0x{x:02X}' for x in gl) + ',' + comment)
    lines.append('};')
    lines.append('')
    lines.append('static inline void avoid_unused_const_variable_compiler_warning(void) {')
    lines.append('  (void)font;')
    lines.append('}')
    lines.append('#endif // FONT5X7_H')
    path.write_text('\n'.join(lines)+'\n')

if __name__=='__main__':
    outdir=ROOT / 'src' / 'displays' / 'fonts'
    outdir.mkdir(parents=True, exist_ok=True)
    fonts={
        'CP1251':make_cp1251(),
        'CP1252':make_codepage('cp1252'),
        'CP1250':make_codepage('cp1250'),
        'CP1254':make_codepage('cp1254'),
    }
    # Optional hand-tuned glyphs from fonts/glyph-editor.html -> fonts/glyph_overrides.json
    override_path = ROOT / 'fonts' / 'glyph_overrides.json'
    if override_path.exists():
        import json
        overrides = json.loads(override_path.read_text(encoding='utf-8'))
        applied = 0
        for name, glyphs in fonts.items():
            for key, val in overrides.get(name, {}).items():
                idx = int(key, 0) if isinstance(key, str) else int(key)
                if not (0 <= idx < 256) or len(val) != 5:
                    raise ValueError(f'bad glyph override {name}:{key}: {val}')
                glyphs[idx] = bytearray(int(x) & 0xFF for x in val)
                applied += 1
        print(f'fonts/glyph_overrides.json: applied {applied} glyph(s)')
    for name,g in fonts.items():
        out=emit_header(name,CODECS[name],g,outdir)
        print(out.relative_to(ROOT), out.stat().st_size)
    emit_legacy_c(ROOT / 'fonts' / 'glcdfont.c', fonts['CP1251'])
    print('fonts/glcdfont.c (CP1251) updated')
