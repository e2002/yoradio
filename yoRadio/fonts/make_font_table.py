import re, html, os, base64
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

SRC = Path('/home/dmitry/ABT/ai/yoRadio/fonts/glcdfont.c')
text = SRC.read_text()
glyphs = []
comments = []
for line in text.splitlines():
    vals = re.findall(r'0x([0-9A-Fa-f]{2})', line)
    if len(vals) == 5:
        glyphs.append([int(v, 16) for v in vals])
        m = re.search(r'//\s*(.*)$', line)
        comments.append(m.group(1).strip() if m else '')
assert len(glyphs) == 256, len(glyphs)

# CP437 printable mapping (approximate standard GLCD/CP437 display names for labels)
def cp437_char(n):
    if 32 <= n <= 126:
        return chr(n)
    try:
        return bytes([n]).decode('cp437')
    except Exception:
        return ''

def control_name(n):
    names = {0:'NUL',1:'SOH',2:'STX',3:'ETX',4:'EOT',5:'ENQ',6:'ACK',7:'BEL',8:'BS',9:'TAB',10:'LF',11:'VT',12:'FF',13:'CR',14:'SO',15:'SI',16:'DLE',17:'DC1',18:'DC2',19:'DC3',20:'DC4',21:'NAK',22:'SYN',23:'ETB',24:'CAN',25:'EM',26:'SUB',27:'ESC',28:'FS',29:'GS',30:'RS',31:'US'}
    return names.get(n, '')

rows = []
for n, g in enumerate(glyphs):
    c = comments[n]
    if 32 <= n <= 126:
        label = repr(chr(n))[1:-1]
    elif n < 32:
        label = control_name(n)
    else:
        label = cp437_char(n) or ''
    rows.append((n, g, c, label))

# HTML
html_parts = ['''<!doctype html><html lang="ru"><head><meta charset="utf-8">
<title>fonts/glcdfont.c — все 256 символов</title>
<style>
:root{color-scheme:dark}
body{margin:0;background:#111;color:#ddd;font:14px/1.35 system-ui,sans-serif}
header{position:sticky;top:0;z-index:2;background:#181818;border-bottom:1px solid #333;padding:10px 14px}
h1{font-size:18px;margin:0 0 6px}
input{background:#222;color:#eee;border:1px solid #444;border-radius:4px;padding:6px 8px;width:280px}
button{background:#2a2a2a;color:#ddd;border:1px solid #444;border-radius:4px;padding:6px 10px;cursor:pointer;margin-left:6px}
.meta{color:#999;margin-left:10px}
#grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:6px;padding:10px}
.cell{background:#1b1b1b;border:1px solid #333;border-radius:5px;padding:5px;display:flex;flex-direction:column;align-items:center;min-height:92px}
.cell.hide{display:none}
.code{font:12px ui-monospace,monospace;color:#9cf;align-self:flex-start}
.glyph{display:grid;grid-template-columns:repeat(5,4px);grid-template-rows:repeat(8,4px);gap:0;background:#000;padding:2px;margin:3px 0}
.px{width:4px;height:4px;background:#000}
.px.on{background:#f4e04d}
.label{font:11px ui-monospace,monospace;color:#aaa;text-align:center;word-break:break-word;line-height:1.15}
.label b{color:#fff;font-size:13px}
.cell.custom{border-color:#7a5a18}
.cell.custom .code{color:#ffb74d}
</style></head><body>
<header><h1>fonts/glcdfont.c — 256 глифов 5×8 (5 байт по столбцам, bit0 = верхняя строка)</h1>
<input id="q" placeholder="поиск: 0x41, A, rssi, pause..." oninput="filter()">
<button onclick="document.getElementById('q').value='';filter()">Сброс</button>
<span class="meta">оранжевая рамка = нестандартный/переопределённый комментарий в файле</span>
</header><div id="grid">''']

for n, g, c, label in rows:
    # glyph pixels: for each row y 0..7, col x 0..4 -> byte glyphs[x], bit y
    px = []
    for y in range(8):
        for x in range(5):
            on = (g[x] >> y) & 1
            px.append('<span class="px%s"></span>' % (' on' if on else ''))
    shown = ''
    if 32 <= n <= 126:
        shown = '&#39;%s&#39;' % html.escape(html.escape(chr(n)))
    elif label:
        shown = html.escape(label)
    comment_html = ''
    if c:
        comment_html = '<div class="label">%s</div>' % html.escape(c)
    custom = ' custom' if c else ''
    search = ('%d %d 0x%02x %02x %s %s' % (n, n, n, n, label, c)).lower()
    html_parts.append(f'''<div class="cell{custom}" data-s="{html.escape(search)}"><div class="code">0x{n:02X} · {n}</div><div class="glyph">{''.join(px)}</div><div class="label"><b>{shown}</b></div>{comment_html}</div>''')

html_parts.append('''</div><script>
function filter(){const q=document.getElementById('q').value.trim().toLowerCase();document.querySelectorAll('.cell').forEach(c=>c.classList.toggle('hide', q && !c.dataset.s.includes(q)));}
</script></body></html>''')
out_html = Path('/home/dmitry/ABT/ai/yoRadio/fonts/glcdfont_table.html')
out_html.write_text(''.join(html_parts), encoding='utf-8')

# PNG sheet 16x16
cell_w, cell_h = 108, 86
scale = 4
W, H = cell_w * 16, cell_h * 16
img = Image.new('RGB', (W, H), (15, 15, 15))
d = ImageDraw.Draw(img)
try:
    font_small = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf', 11)
    font_bold = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf', 12)
except Exception:
    font_small = ImageFont.load_default()
    font_bold = font_small
for n, g, c, label in rows:
    x0 = (n % 16) * cell_w
    y0 = (n // 16) * cell_h
    custom = bool(c)
    bg = (32, 26, 14) if custom else (26, 26, 26)
    border = (180, 130, 30) if custom else (60, 60, 60)
    d.rectangle([x0+1, y0+1, x0+cell_w-2, y0+cell_h-2], fill=bg, outline=border)
    d.text((x0+6, y0+4), f'{n:02X} {n:3d}', fill=(255,190,80) if custom else (150,200,255), font=font_small)
    gx0 = x0 + 8
    gy0 = y0 + 20
    for y in range(8):
        for x in range(5):
            if (g[x] >> y) & 1:
                d.rectangle([gx0 + x*scale, gy0 + y*scale, gx0 + x*scale + scale - 1, gy0 + y*scale + scale - 1], fill=(245,225,80))
    # character/label + comment
    if 32 <= n <= 126:
        ch = chr(n)
        txt = f"'{ch}'" if n != 32 else "space"
        d.text((x0+38, y0+20), txt, fill=(230,230,230), font=font_bold)
    if c:
        d.text((x0+6, y0+58), c[:17], fill=(220,180,100), font=font_small)
img.save('/tmp/opencode/glcdfont_table.png')

# Summary of custom/control glyphs
print('glyphs', len(rows))
for n,g,c,label in rows:
    if n < 32 or c:
        print(f'{n:3d} 0x{n:02X} {c}')
