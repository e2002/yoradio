#!/usr/bin/env python3
"""Build fonts/glyph-editor.html with embedded current 5x7 tables.

Edit the generated HTML visually, export glyph_overrides.json into fonts/ and
run fonts/make_glcd_codepages.py to update all headers. Or export a header file
directly.
"""
from pathlib import Path
import json, re

ROOT = Path(__file__).resolve().parent.parent
HEADERS = {
    'CP1250': ROOT / 'src' / 'displays' / 'fonts' / 'glcd_cp1250.h',
    'CP1251': ROOT / 'src' / 'displays' / 'fonts' / 'glcd_cp1251.h',
    'CP1252': ROOT / 'src' / 'displays' / 'fonts' / 'glcd_cp1252.h',
    'CP1254': ROOT / 'src' / 'displays' / 'fonts' / 'glcd_cp1254.h',
}

def parse_header(path):
    text = path.read_text(encoding='utf-8')
    m = re.search(r'yofont_data\[1280\] PROGMEM = \{(.*?)\n\};', text, re.S)
    if not m:
        raise RuntimeError(f'yofont_data not found in {path}')
    vals = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{2}', re.sub(r'//.*', '', m.group(1)))]
    if len(vals) != 1280:
        raise RuntimeError(f'expected 1280 bytes in {path}, got {len(vals)}')
    glyphs = [vals[i*5:(i+1)*5] for i in range(256)]
    m = re.search(r'yofont_unicode\[\d+\][^{]*\{(.*?)\};', text, re.S)
    us = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{4}', m.group(1))] if m else []
    m = re.search(r'yofont_code\[\d+\][^{]*\{(.*?)\};', text, re.S)
    codes = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{2}', m.group(1))] if m else []
    pairs = [[u, b] for u, b in zip(us, codes)]
    return {'glyphs': glyphs, 'pairs': pairs, 'header': text}

def main():
    data = {}
    for name in ['CP1250', 'CP1251', 'CP1252', 'CP1254']:
        data[name] = parse_header(HEADERS[name])
    # default preview samples
    samples = {
        'CP1251': 'Привет, мир! Ёжик ёж 123 №',
        'CP1252': 'Café déjà vu! ŠŽŒœ Straße Øl',
        'CP1250': 'Zażółć gęślą jaźń, Česko, Łódź',
        'CP1254': 'TÜRK MÜZIĞI İstanbul Şeker',
    }
    for k, v in samples.items():
        data[k]['sample'] = v
    html = TEMPLATE.replace('__DATA_JSON__', json.dumps(data, ensure_ascii=False, separators=(',', ':')).replace('</', '<\\/'))
    out = ROOT / 'fonts' / 'glyph-editor.html'
    out.write_text(html, encoding='utf-8')
    print(f'wrote {out.relative_to(ROOT)} ({out.stat().st_size} bytes)')

TEMPLATE = r'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>yoRadio 5×7 glyph editor</title>
<style>
  :root { --bg:#0e0e0e; --panel:#171717; --border:#333; --fg:#ddd; --dim:#888; --accent:#e3d25f; --changed:#e3aa5f; --baseline:#4a3a20; --below:#231a10; }
  * { box-sizing: border-box; }
  body { margin:0; background:var(--bg); color:var(--fg); font-family: system-ui, sans-serif; font-size:14px; }
  header { position:sticky; top:0; z-index:10; background:#111; border-bottom:1px solid var(--border); padding:10px 16px; display:flex; flex-wrap:wrap; gap:10px 16px; align-items:center; }
  h1 { margin:0; font-size:18px; color:var(--accent); white-space:nowrap; }
  button, select, input[type=text] { background:#222; color:var(--fg); border:1px solid #555; border-radius:5px; padding:5px 9px; font:inherit; }
  button { cursor:pointer; }
  button:hover { border-color:var(--accent); color:var(--accent); }
  button.primary { border-color:var(--accent); color:var(--accent); }
  label { color:var(--dim); display:inline-flex; align-items:center; gap:5px; }
  #status { color:var(--accent); font-size:12px; }
  main { display:flex; flex-wrap:wrap; gap:16px; padding:16px; align-items:flex-start; }
  section { background:var(--panel); border:1px solid var(--border); border-radius:8px; padding:12px; }
  #palettePanel { flex:0 1 auto; }
  #editorPanel { flex:1 1 520px; min-width:480px; max-width:900px; }
  .palette-head { display:flex; flex-wrap:wrap; gap:8px; align-items:center; margin-bottom:8px; }
  #palette { display:grid; grid-template-columns:repeat(16, 40px); gap:4px; max-height:72vh; overflow:auto; padding-right:4px; }
  .cell { width:40px; min-height:54px; padding:2px 1px; display:flex; flex-direction:column; align-items:center; justify-content:flex-start; border:1px solid #303030; border-radius:4px; background:#101010; }
  .cell canvas { width:25px; height:40px; image-rendering:pixelated; display:block; }
  .cell .lab { font-family:monospace; font-size:10px; line-height:11px; color:#aaa; white-space:nowrap; }
  .cell .ch { font-size:11px; color:var(--accent); }
  .cell.changed { border-color:var(--changed); }
  .cell.changed .lab { color:var(--changed); }
  .cell.selected { outline:2px solid var(--accent); outline-offset:-1px; }
  .hint { color:var(--dim); font-size:12px; margin-top:8px; line-height:1.5; }
  .glyph-header { display:flex; gap:12px; align-items:center; margin-bottom:10px; }
  #glyphTitle { font-size:20px; font-weight:bold; color:var(--accent); }
  #dirtyBadge { color:var(--changed); font-size:12px; }
  .editor-row { display:flex; gap:18px; flex-wrap:wrap; align-items:flex-start; }
  #pixelGrid { display:grid; grid-template-columns:22px repeat(5, 38px); grid-auto-rows:30px; gap:2px; user-select:none; }
  #pixelGrid .rl { color:var(--dim); font-family:monospace; font-size:12px; display:flex; align-items:center; justify-content:center; }
  .px { border:1px solid #444; border-radius:3px; background:#0b0b0b; cursor:pointer; touch-action:none; }
  .px.on { background:var(--accent); border-color:#fff3a0; }
  .px.row-baseline { box-shadow: inset 0 -2px 0 #8c6a25; }
  .px.row-below { background:#1b140c; }
  .px.row-below.on { background:#e3aa5f; }
  .controls { display:flex; flex-direction:column; gap:8px; min-width:150px; }
  .controls .row { display:flex; gap:6px; flex-wrap:wrap; }
  .shift-grid { display:grid; grid-template-columns:1fr 1fr 1fr; gap:4px; width:138px; }
  .shift-grid button { padding:3px 0; }
  #hexInput { width:210px; font-family:monospace; }
  .preview-block { margin-top:16px; padding-top:12px; border-top:1px solid var(--border); }
  .preview-controls { display:flex; flex-wrap:wrap; gap:8px 12px; align-items:center; margin-bottom:8px; }
  #sampleInput { width:min(420px, 100%); }
  #previewCanvas { background:#000; border:1px solid #444; border-radius:4px; max-width:100%; image-rendering:pixelated; }
  .note { color:var(--dim); font-size:12px; margin-top:10px; line-height:1.45; }
</style>
</head>
<body>
<header>
  <h1>yoRadio 5×7 glyph editor</h1>
  <label>Codepage <select id="cpSelect"></select></label>
  <button id="btnLoadHeader" title="Open an existing glcd_cpXXXX.h">Load .h…</button>
  <input type="file" id="fileHeader" accept=".h,.c,.txt" hidden>
  <button id="btnLoadJson" title="Load previously saved glyph_overrides.json">Load overrides…</button>
  <input type="file" id="fileJson" accept=".json" hidden>
  <button id="btnExportHeader" class="primary" title="Download updated glcd_cpXXXX.h">Download .h</button>
  <button id="btnExportJson" class="primary" title="Download changed glyphs as fonts/glyph_overrides.json">Download overrides</button>
  <button id="btnResetAll" title="Restore all glyphs to the loaded tables">Reset all</button>
  <span id="status"></span>
</header>
<main>
  <section id="palettePanel">
    <div class="palette-head">
      <label>Show <select id="filterSelect">
        <option value="ext">0x80–0xFF (letters/punctuation)</option>
        <option value="all">all 0x00–0xFF</option>
        <option value="changed">changed only</option>
      </select></label>
      <input type="text" id="jumpInput" placeholder="char or 0xNN" maxlength="8">
      <button id="btnJump">Go</button>
    </div>
    <div id="palette"></div>
    <div class="hint">Click a glyph to edit. Row 6 = baseline; row 7 = below baseline. Orange = changed.</div>
  </section>
  <section id="editorPanel">
    <div class="glyph-header">
      <span id="glyphTitle"></span>
      <span id="dirtyBadge"></span>
    </div>
    <div class="editor-row">
      <div id="pixelGrid"></div>
      <div class="controls">
        <div class="row">
          <button id="btnClear">Clear</button>
          <button id="btnResetGlyph">Reset glyph</button>
        </div>
        <div class="row">
          <button id="btnCopy">Copy C++</button>
          <button id="btnPaste">Paste bytes</button>
        </div>
        <div class="shift-grid">
          <span></span><button data-move="up">↑</button><span></span>
          <button data-move="left">←</button><button data-move="down">↓</button><button data-move="right">→</button>
        </div>
        <label>Bytes <input type="text" id="hexInput" maxlength="40"></label>
      </div>
    </div>
    <div class="preview-block">
      <div class="preview-controls">
        <label>Sample <input type="text" id="sampleInput"></label>
        <label>Scale
          <select id="scaleSelect">
            <option value="2">2×</option>
            <option value="3" selected>3×</option>
            <option value="4">4×</option>
            <option value="6">6×</option>
            <option value="8">8×</option>
          </select>
        </label>
        <label><input type="checkbox" id="guidesCheck" checked> baseline guide</label>
      </div>
      <canvas id="previewCanvas" width="600" height="80"></canvas>
    </div>
    <div class="note">Workflow: edit → <b>Download overrides</b> → save as <code>fonts/glyph_overrides.json</code> → run <code>python3 fonts/make_glcd_codepages.py</code>. Or use <b>Download .h</b> to replace a single <code>src/displays/fonts/glcd_cpXXXX.h</code> directly.</div>
  </section>
</main>
<script>
const DATA = __DATA_JSON__;
const CP_LIST = ['CP1250','CP1251','CP1252','CP1254'];
const state = {};
for (const cp of CP_LIST) {
  const d = DATA[cp];
  const map = {};
  const byteChar = new Array(256).fill('');
  for (let b=0; b<0x80; b++) {
    byteChar[b] = (b>=0x20 && b!==0x7F) ? String.fromCharCode(b) : '';
  }
  for (const [u,b] of d.pairs) {
    map[u] = b;
    byteChar[b] = String.fromCodePoint(u);
  }
  state[cp] = {
    codec: cp === 'CP1250' ? 'windows-1250' : cp === 'CP1251' ? 'windows-1251' : cp === 'CP1252' ? 'windows-1252' : 'windows-1254',
    glyphs: d.glyphs.map(g => g.slice()),
    original: d.glyphs.map(g => g.slice()),
    header: d.header,
    map,
    byteChar,
    sample: d.sample,
  };
}
let curCp = 'CP1250';
let curGlyph = 0xDC; // Ü on CP1250? may be 0xDC in CP1250 too; safe default
let drag = null;
let dragValue = 0;

const $ = id => document.getElementById(id);
const cpSelect = $('cpSelect'), palette = $('palette'), pixelGrid = $('pixelGrid');
const glyphTitle = $('glyphTitle'), dirtyBadge = $('dirtyBadge'), hexInput = $('hexInput');
const sampleInput = $('sampleInput'), previewCanvas = $('previewCanvas');
const filterSelect = $('filterSelect'), scaleSelect = $('scaleSelect'), guidesCheck = $('guidesCheck');
const statusEl = $('status');
const ctx = previewCanvas.getContext('2d');

function hex2(n){ return n.toString(16).toUpperCase().padStart(2,'0'); }
function glyphBytes(g){ return g.map(x => '0x' + hex2(x)).join(', '); }
function sameGlyph(a,b){ for(let i=0;i<5;i++) if(a[i]!==b[i]) return false; return true; }
function isChanged(cp, idx){ return !sameGlyph(state[cp].glyphs[idx], state[cp].original[idx]); }
function glyphPixel(g,x,y){ return (g[x] >> y) & 1; }
function setGlyphPixel(g,x,y,on){ if(on) g[x] |= (1<<y); else g[x] &= ~(1<<y); }
function byteToChar(cp,b){
  if (b >= 0x80) return state[cp].byteChar[b] || '?';
  if (b === 0x20) return '␠';
  if (b < 0x20 || b === 0x7F) return '';
  return String.fromCharCode(b);
}
function charLabel(cp,b){
  const ch = byteToChar(cp,b);
  if (!ch || ch === '␠') return ch === '␠' ? '␠' : '';
  return ch;
}
function encodeText(cp,text){
  const st = state[cp];
  const bytes = [];
  for (const ch of text) {
    const cpv = ch.codePointAt(0);
    if (cpv < 0x80) bytes.push(cpv);
    else if (st.map[cpv] !== undefined) bytes.push(st.map[cpv]);
    else bytes.push(0x3F);
  }
  return bytes;
}
function setStatus(msg){ statusEl.textContent = msg || ''; }

function drawGlyphCanvas(canvas, glyph, scale=5, fg='#e3d25f', bg='#000') {
  const ctx2 = canvas.getContext('2d');
  const w=5*scale, h=8*scale;
  if (canvas.width !== w) canvas.width = w;
  if (canvas.height !== h) canvas.height = h;
  ctx2.fillStyle = bg; ctx2.fillRect(0,0,w,h);
  ctx2.fillStyle = fg;
  for (let y=0;y<8;y++) for (let x=0;x<5;x++) {
    if (glyphPixel(glyph,x,y)) ctx2.fillRect(x*scale, y*scale, scale, scale);
  }
}

function visibleGlyphIndexes(cp){
  const mode = filterSelect.value;
  const list = [];
  for (let i=0;i<256;i++) {
    if (mode==='ext' && i<0x80) continue;
    if (mode==='changed' && !isChanged(cp,i)) continue;
    list.push(i);
  }
  return list;
}

function renderPalette(){
  palette.innerHTML = '';
  const st = state[curCp];
  const list = visibleGlyphIndexes(curCp);
  for (const i of list) {
    const btn = document.createElement('button');
    btn.className = 'cell' + (i===curGlyph?' selected':'') + (isChanged(curCp,i)?' changed':'');
    btn.title = `0x${hex2(i)} ${byteToChar(curCp,i)}`;
    btn.dataset.i = i;
    const cv = document.createElement('canvas');
    drawGlyphCanvas(cv, st.glyphs[i], 5, isChanged(curCp,i)?'#e3aa5f':'#e3d25f');
    const lab = document.createElement('span');
    lab.className = 'lab'; lab.textContent = '0x'+hex2(i);
    const ch = document.createElement('span');
    ch.className = 'ch'; ch.textContent = charLabel(curCp,i);
    btn.append(cv, lab, ch);
    btn.addEventListener('click', () => { selectGlyph(i); });
    palette.appendChild(btn);
  }
}

function renderEditor(){
  const st = state[curCp];
  const g = st.glyphs[curGlyph];
  const ch = byteToChar(curCp, curGlyph);
  glyphTitle.textContent = `0x${hex2(curGlyph)} ${ch}`;
  dirtyBadge.textContent = isChanged(curCp,curGlyph) ? 'modified' : '';
  pixelGrid.innerHTML = '';
  for (let y=0;y<8;y++) {
    const rl = document.createElement('div');
    rl.className='rl'; rl.textContent = y;
    rl.title = y===6 ? 'baseline' : y===7 ? 'below baseline' : `row ${y}`;
    pixelGrid.appendChild(rl);
    for (let x=0;x<5;x++) {
      const el = document.createElement('div');
      el.className = 'px' + (glyphPixel(g,x,y)?' on':'') + (y===6?' row-baseline':'') + (y===7?' row-below':'');
      el.dataset.x = x; el.dataset.y = y;
      el.addEventListener('pointerdown', e => {
        e.preventDefault();
        drag = true; dragValue = glyphPixel(state[curCp].glyphs[curGlyph], x, y) ? 0 : 1;
        applyEdit(x, y, dragValue);
      });
      el.addEventListener('pointerenter', e => {
        if (drag) applyEdit(x, y, dragValue);
      });
      pixelGrid.appendChild(el);
    }
  }
  hexInput.value = glyphBytes(g);
  renderPreview();
}

function applyEdit(x,y,val){
  const st = state[curCp];
  setGlyphPixel(st.glyphs[curGlyph], x, y, val);
  // update just this grid cell + preview/palette dirty marker
  const el = pixelGrid.querySelector(`.px[data-x="${x}"][data-y="${y}"]`);
  if (el) {
    el.classList.toggle('on', !!val);
  }
  hexInput.value = glyphBytes(st.glyphs[curGlyph]);
  dirtyBadge.textContent = isChanged(curCp,curGlyph) ? 'modified' : '';
  updatePaletteCell(curGlyph);
  renderPreview();
  saveSample();
}

function updatePaletteCell(i){
  const btn = palette.querySelector(`.cell[data-i="${i}"]`);
  if (!btn) return;
  const st = state[curCp];
  btn.classList.toggle('changed', isChanged(curCp,i));
  const cv = btn.querySelector('canvas');
  if (cv) drawGlyphCanvas(cv, st.glyphs[i], 5, isChanged(curCp,i)?'#e3aa5f':'#e3d25f');
}

function selectGlyph(i){
  curGlyph = i;
  renderPalette();
  renderEditor();
}

function renderPreview(){
  const st = state[curCp];
  const text = sampleInput.value;
  const bytes = encodeText(curCp, text);
  const scale = parseInt(scaleSelect.value, 10);
  const charW = 6*scale, charH = 8*scale;
  const pad = 4*scale;
  const w = Math.max(120, pad*2 + Math.max(bytes.length,1)*charW);
  const h = charH + pad*2;
  previewCanvas.width = w;
  previewCanvas.height = h;
  ctx.fillStyle = '#000'; ctx.fillRect(0,0,w,h);
  if (guidesCheck.checked) {
    // baseline is row 6 bottom edge => y = pad + 7*scale
    ctx.fillStyle = '#3a3020';
    ctx.fillRect(0, pad + 7*scale, w, Math.max(1, Math.floor(scale/2)));
    // top line guide
    ctx.fillStyle = '#241f15';
    ctx.fillRect(0, pad, w, 1);
  }
  bytes.forEach((b, idx) => {
    const g = st.glyphs[b] || st.glyphs[0x3F];
    const ox = pad + idx*charW;
    for (let y=0;y<8;y++) for (let x=0;x<5;x++) {
      if (glyphPixel(g,x,y)) {
        ctx.fillStyle = '#e3d25f';
        ctx.fillRect(ox + x*scale, pad + y*scale, scale, scale);
      }
    }
  });
}

function saveSample(){
  state[curCp].sample = sampleInput.value;
}

function switchCp(cp){
  if (!state[cp]) return;
  curCp = cp;
  cpSelect.value = cp;
  // pick a reasonable default glyph: first changed or a diacritic/letter
  if (!isChanged(curCp, curGlyph) && !visibleGlyphIndexes(curCp).includes(curGlyph)) {
    const list = visibleGlyphIndexes(curCp);
    curGlyph = list.length ? list[0] : 0;
  }
  if (curGlyph < 0x80 && filterSelect.value === 'ext') curGlyph = 0x80;
  sampleInput.value = state[curCp].sample;
  renderPalette();
  renderEditor();
  setStatus('Loaded ' + cp);
}

function fillCpSelect(){
  cpSelect.innerHTML = '';
  for (const cp of CP_LIST) {
    const o = document.createElement('option');
    o.value = cp; o.textContent = cp;
    cpSelect.appendChild(o);
  }
}

function findGlyphByText(txt){
  txt = txt.trim();
  const st = state[curCp];
  let idx = -1;
  if (/^0x[0-9a-f]+$/i.test(txt)) idx = parseInt(txt, 16);
  else if (/^[0-9]+$/.test(txt) && txt.length <= 3) idx = parseInt(txt, 10);
  else if (txt.length === 1) {
    const cpv = txt.codePointAt(0);
    if (cpv < 0x80) idx = cpv;
    else if (st.map[cpv] !== undefined) idx = st.map[cpv];
  }
  if (idx >= 0 && idx < 256) selectGlyph(idx);
  else setStatus('Glyph not found: ' + txt);
}

function parseHeaderText(text){
  const m = text.match(/yofont_data\[1280\][\s\S]*?=\s*\{([\s\S]*?)\n\};/);
  if (!m) throw new Error('yofont_data not found');
  const cleaned = m[1].replace(/\/\/.*$/gm, '');
  const vals = [...cleaned.matchAll(/0x([0-9a-fA-F]{2})/g)].map(x => parseInt(x[1],16));
  if (vals.length !== 1280) throw new Error('expected 1280 bytes, got ' + vals.length);
  const glyphs = [];
  for (let i=0;i<256;i++) glyphs.push(vals.slice(i*5,i*5+5));
  return glyphs;
}

function buildHeader(cp){
  const st = state[cp];
  const lines = ['static const unsigned char yofont_data[1280] PROGMEM = {'];
  for (let i=0;i<256;i++) {
    lines.push('  ' + st.glyphs[i].map(v => '0x'+hex2(v)).join(', ') + ', // 0x' + hex2(i));
  }
  lines.push('};');
  const block = lines.join('\n');
  const re = /static const unsigned char yofont_data\[1280\] PROGMEM = \{[\s\S]*?\n\};/;
  if (!re.test(st.header)) return st.header.replace(/static const unsigned char yofont_data\[1280\][\s\S]*?\n\};/, block);
  return st.header.replace(re, block);
}

function downloadText(filename, text){
  const blob = new Blob([text], {type:'text/plain;charset=utf-8'});
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  setTimeout(()=>{ URL.revokeObjectURL(a.href); a.remove(); }, 1000);
}

function buildOverrides(){
  const out = {};
  let count = 0;
  for (const cp of CP_LIST) {
    const st = state[cp];
    const o = {};
    for (let i=0;i<256;i++) {
      if (!sameGlyph(st.glyphs[i], st.original[i])) {
        o['0x'+hex2(i)] = st.glyphs[i].slice();
        count++;
      }
    }
    if (Object.keys(o).length) out[cp] = o;
  }
  return {json: JSON.stringify(out, null, 2) + '\n', count};
}

function moveGlyph(dx,dy){
  const g = state[curCp].glyphs[curGlyph];
  const old = g.slice();
  for (let x=0;x<5;x++) g[x]=0;
  for (let y=0;y<8;y++) for (let x=0;x<5;x++) {
    if (glyphPixel(old,x,y)) {
      const nx=x+dx, ny=y+dy;
      if (nx>=0 && nx<5 && ny>=0 && ny<8) setGlyphPixel(g,nx,ny,1);
    }
  }
  renderEditor();
  updatePaletteCell(curGlyph);
  setStatus('Moved glyph');
}

function applyBytesFromHex(){
  const raw = hexInput.value.trim();
  const tokens = raw.split(/[^0-9a-fA-FxX]+/).filter(Boolean);
  const vals = [];
  if (tokens.length === 5) {
    for (const t of tokens) {
      if (/^0x[0-9a-f]+$/i.test(t)) vals.push(parseInt(t,16));
      else if (/^[0-9a-f]{2}$/i.test(t)) vals.push(parseInt(t,16));
      else if (/^[0-9]+$/.test(t)) vals.push(parseInt(t,10));
      else vals.push(NaN);
    }
  } else if (/^[0-9a-fA-F]{10}$/.test(raw)) {
    for (let i=0;i<5;i++) vals.push(parseInt(raw.substr(i*2,2),16));
  }
  if (vals.length===5 && vals.every(v=>Number.isInteger(v)&&v>=0&&v<=255)) {
    state[curCp].glyphs[curGlyph] = vals;
    renderEditor();
    updatePaletteCell(curGlyph);
    setStatus('Applied bytes');
  } else {
    hexInput.value = glyphBytes(state[curCp].glyphs[curGlyph]);
    setStatus('Enter 5 bytes, e.g. 0x7E 0x11 0x11 0x11 0x7E');
  }
}

function bindEvents(){
  cpSelect.addEventListener('change', () => switchCp(cpSelect.value));
  filterSelect.addEventListener('change', () => {
    if (filterSelect.value === 'ext' && curGlyph < 0x80) curGlyph = 0x80;
    renderPalette();
    renderEditor();
  });
  $('btnJump').addEventListener('click', () => findGlyphByText($('jumpInput').value));
  $('jumpInput').addEventListener('keydown', e => { if(e.key==='Enter') findGlyphByText(e.target.value); });
  $('btnClear').addEventListener('click', () => {
    state[curCp].glyphs[curGlyph] = [0,0,0,0,0];
    renderEditor(); updatePaletteCell(curGlyph);
  });
  $('btnResetGlyph').addEventListener('click', () => {
    state[curCp].glyphs[curGlyph] = state[curCp].original[curGlyph].slice();
    renderEditor(); updatePaletteCell(curGlyph);
  });
  $('btnResetAll').addEventListener('click', () => {
    if (!confirm('Reset all glyph changes in all codepages?')) return;
    for (const cp of CP_LIST) state[cp].glyphs = state[cp].original.map(g=>g.slice());
    renderPalette(); renderEditor(); setStatus('All changes reset');
  });
  $('btnCopy').addEventListener('click', () => {
    navigator.clipboard.writeText(glyphBytes(state[curCp].glyphs[curGlyph])).then(()=>setStatus('Copied bytes'), ()=>setStatus('Clipboard unavailable'));
  });
  $('btnPaste').addEventListener('click', () => {
    navigator.clipboard.readText().then(t => { hexInput.value=t; applyBytesFromHex(); }, ()=>setStatus('Clipboard unavailable'));
  });
  document.querySelectorAll('[data-move]').forEach(b => b.addEventListener('click', () => {
    const mv = b.dataset.move;
    moveGlyph(mv==='left'?-1:mv==='right'?1:0, mv==='up'?-1:mv==='down'?1:0);
  }));
  hexInput.addEventListener('change', applyBytesFromHex);
  sampleInput.addEventListener('input', () => { saveSample(); renderPreview(); });
  scaleSelect.addEventListener('change', renderPreview);
  guidesCheck.addEventListener('change', renderPreview);

  $('btnExportHeader').addEventListener('click', () => {
    const text = buildHeader(curCp);
    downloadText('glcd_' + curCp.toLowerCase() + '.h', text);
    setStatus('Downloaded glcd_' + curCp.toLowerCase() + '.h');
  });
  $('btnExportJson').addEventListener('click', () => {
    const {json,count} = buildOverrides();
    downloadText('glyph_overrides.json', json);
    setStatus(count ? `Downloaded glyph_overrides.json (${count} glyph(s))` : 'No changes to export');
  });
  $('btnLoadHeader').addEventListener('click', () => $('fileHeader').click());
  $('fileHeader').addEventListener('change', e => {
    const f = e.target.files[0]; if (!f) return;
    const r = new FileReader();
    r.onload = () => {
      try {
        const glyphs = parseHeaderText(r.result);
        const m = f.name.toLowerCase().match(/cp125[0-9]/);
        const cp = m ? m[0].toUpperCase() : curCp;
        state[cp].glyphs = glyphs.map(g=>g.slice());
        state[cp].original = glyphs.map(g=>g.slice());
        state[cp].header = r.result;
        curCp = cp; cpSelect.value = cp;
        sampleInput.value = state[curCp].sample;
        renderPalette(); renderEditor(); setStatus('Loaded ' + f.name + ' as ' + cp);
      } catch (err) { setStatus('Load error: ' + err.message); }
      e.target.value = '';
    };
    r.readAsText(f);
  });
  $('btnLoadJson').addEventListener('click', () => $('fileJson').click());
  $('fileJson').addEventListener('change', e => {
    const f = e.target.files[0]; if (!f) return;
    const r = new FileReader();
    r.onload = () => {
      try {
        const obj = JSON.parse(r.result);
        let n=0;
        for (const cp of Object.keys(obj)) {
          if (!state[cp]) continue;
          for (const [k,v] of Object.entries(obj[cp])) {
            const idx = parseInt(k, 0);
            if (idx>=0 && idx<256 && Array.isArray(v) && v.length===5) {
              state[cp].glyphs[idx] = v.map(x=>x&255);
              n++;
            }
          }
        }
        renderPalette(); renderEditor(); setStatus(`Applied ${n} override(s)`);
      } catch (err) { setStatus('JSON error: ' + err.message); }
      e.target.value = '';
    };
    r.readAsText(f);
  });

  document.addEventListener('pointerup', () => { drag = null; });
  document.addEventListener('pointercancel', () => { drag = null; });
}

function init(){
  fillCpSelect();
  cpSelect.value = curCp;
  // choose a nice starting glyph: Ü in CP1250/1252/1254, Ё in CP1251
  curGlyph = curCp === 'CP1251' ? 0xA8 : 0xDC;
  sampleInput.value = state[curCp].sample;
  bindEvents();
  renderPalette();
  renderEditor();
}
init();
</script>
</body>
</html>
'''

if __name__ == '__main__':
    main()
