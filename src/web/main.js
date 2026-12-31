// SPDX-License-Identifier: LGPL-2.1-or-later
// Connects the controls on a page to the solver (worker.js) and the viewer.
// The page describes itself with data-* attributes; see pages.mjs.
import {createViewer, isConstant, rampCss} from './viewer.js';

// pages.mjs adds ?v=... to the script address, so that browsers never mix old
// and new files. The worker passes it on to the solver.
const version = new URL(document.currentScript.src).search;
const $ = id => document.getElementById(id);
const page = document.body.dataset;
const inputs = [...document.querySelectorAll('[data-arg]')];
const darkQuery = matchMedia('(prefers-color-scheme: dark)');
const minRange = page.range ? page.range.split(',').map(Number) : [Infinity, -Infinity];
const isFlat = () => page.kind === 'warp' || (page.kind === 'height' && !$('raised').checked);

let frames = [], current = 0, range = [...minRange];
let requested = 0, shown = 0;    // ids of the newest solve, and of the one on screen
let follow = true, redraw = 0;   // follow: show each new frame as it arrives
let viewer = null;
try { viewer = createViewer($('view'), {kind: page.kind, trueHeight: 'trueheight' in page}); }
catch (e) { console.error(e); $('status').textContent = 'The plot needs WebGL, which is not available in this browser.'; }

// ---- Numbers ----
const minus = s => String(s).replaceAll('-', '−');
// Four significant digits for the largest value on the colour bar.
function fmt(v) {
  const size = Math.max(Math.abs(range[0]), Math.abs(range[1])) || 1;
  const digits = Math.max(0, Math.min(8, 3 - Math.floor(Math.log10(size))));
  return minus((Math.abs(v) < .5 * 10 ** -digits ? 0 : v).toFixed(digits));
}
const formats = {
  count: v => v.toLocaleString('en'),
  fixed: v => minus(v.toFixed(4)),
  short: v => minus(v !== 0 && Math.abs(v) < 1e-3 ? v.toExponential(2) : Number(v.toPrecision(4))),
};
const frameNames = {
  cycle: i => `${i + 1} of ${frames.length}`,
  newton: i => i ? `${frames[i].stats[6]} of ${frames.at(-1).stats[6]}` : 'first guess',
  time: i => frames[i].stats[6].toFixed(2),
};

// Solution at a point, or null outside the mesh. Quads are convex and small, so
// a few Newton steps invert the bilinear map from the reference square.
function valueAt(x, y) {
  const {quads: q, values: u} = frames[current], p = viewer.positions(), eps = 1e-5;
  for (let k = 0; k < q.length; k += 5) {
    const v = [q[k + 1], q[k + 2], q[k + 3], q[k + 4]];
    const X = v.map(i => p[3 * i]), Y = v.map(i => p[3 * i + 1]);
    if (x < Math.min(...X) - eps || x > Math.max(...X) + eps || y < Math.min(...Y) - eps || y > Math.max(...Y) + eps) continue;
    let s = .5, t = .5;
    for (let it = 0; it < 8; it++) {
      const N = [(1 - s) * (1 - t), s * (1 - t), s * t, (1 - s) * t];
      const dot = (a, b) => a.reduce((sum, ai, i) => sum + ai * b[i], 0);
      const ds = [t - 1, 1 - t, t, -t], dt = [s - 1, -s, s, 1 - s];
      const rx = x - dot(N, X), ry = y - dot(N, Y);
      const a = dot(ds, X), b = dot(dt, X), c = dot(ds, Y), d = dot(dt, Y), det = a * d - b * c;
      s += (d * rx - b * ry) / det; t += (a * ry - c * rx) / det;
    }
    if (s > -1e-3 && s < 1.001 && t > -1e-3 && t < 1.001)
      return (1 - s) * (1 - t) * u[v[0]] + s * (1 - t) * u[v[1]] + s * t * u[v[2]] + (1 - s) * t * u[v[3]];
  }
  return null;
}

// ---- Display ----
function showError(text) { $('status').textContent = text; }   // empty text hides it
function updateHint() {
  $('hint').textContent = frames.length && isConstant(range) ? 'The solution is constant.'
    : isFlat() ? 'Point at the plot to read values; drag to pan, scroll to zoom.' : 'Drag to rotate, scroll to zoom.';
}
// At full deflection, the largest displacement is drawn 0.3 units long.
function warpFactor() {
  const factor = $('warp') && range[1] > 0 ? $('warp').value * .3 / range[1] : 0;
  if ($('warp')) $('o-warp').textContent = `× ${factor.toFixed(1)}`;
  return factor;
}
function showFrame(i) {
  current = i;
  const frame = frames[i];
  viewer?.setData(frame, range, warpFactor());
  for (const e of document.querySelectorAll('[data-stat]'))
    e.textContent = formats[e.dataset.format](frame.stats[e.dataset.stat]);
  $('stats').hidden = false;
  $('s-min').textContent = fmt(range[0]);
  $('s-max').textContent = isConstant(range) ? '' : fmt(range[1]);
  if ($('frame')) {
    $('frame').max = frames.length - 1;
    $('frame').value = i;
    $('o-frame').textContent = frameNames[page.frames](i);
  }
  $('view').setAttribute('aria-label', `Plot of the solution ${page.symbol}, from ${fmt(range[0])} to ${fmt(range[1])}`);
  $('tip').hidden = true;
}
// Frames can arrive faster than the screen shows them, so only draw the last.
function scheduleRedraw() {
  redraw ||= requestAnimationFrame(() => {
    redraw = 0;
    if (frames.length) showFrame(follow ? frames.length - 1 : current);
  });
}

// The bar only says that work is going on. It waits a moment before it appears,
// so that quick solves do not make it flicker.
let barTimer = 0;
function setBusy(on) {
  $('view').setAttribute('aria-busy', on);
  if (!on) { clearTimeout(barTimer); barTimer = 0; $('progress').hidden = true; }
  else if (!barTimer) barTimer = setTimeout(() => { $('progress').hidden = false; }, 150);
}

// ---- Solving ----
const worker = new Worker('worker.js' + version);
function solve() {
  for (const e of inputs) if ($('o-' + e.id)) $('o-' + e.id).textContent = minus(e.value);
  setBusy(true);
  worker.postMessage({id: ++requested, step: Number(page.step),
    args: Array.from({length: 4}, (_, i) => !inputs[i] ? 0 : inputs[i].type === 'checkbox' ? Number(inputs[i].checked) : Number(inputs[i].value))});
}
worker.onmessage = ({data: {id, frame, ms, done, error}}) => {
  if (id < shown) return;
  if (frame) {
    if (id !== shown) {   // first frame of a new solve
      stop();
      shown = id; frames = []; range = [...minRange]; follow = true;
      showError('');
    }
    if (!frame.points) {
      const {points, quads, lines} = frames.at(-1);
      Object.assign(frame, {points, quads, lines});
    }
    frames.push(frame);
    // One range for all frames, so that colours can be compared between them.
    range = [Math.min(range[0], frame.stats[3]), Math.max(range[1], frame.stats[4])];
    $('r-time').textContent = ms < 1 ? '< 1 ms' : ms < 1000 ? `${Math.round(ms)} ms` : `${(ms / 1000).toFixed(1)} s`;
    scheduleRedraw();
  }
  if (error && id === requested) showError(`The solver stopped: ${error}`);
  if ((done || error) && id === requested) { setBusy(false); updateHint(); }
};
worker.onerror = e => { setBusy(false); showError(location.protocol === 'file:'
  ? 'Open this page through a local web server; browsers block the solver on file:// pages.'
  : `The solver could not start: ${e.message || 'unknown error'}`); };

// ---- Playback ----
let playing = 0;
function stop() {
  cancelAnimationFrame(playing);
  playing = 0;
  if ($('play')) $('play').textContent = 'Play';
}
function play() {
  follow = false;
  $('play').textContent = 'Stop';
  const first = performance.now(), interval = Number(page.interval);
  const from = current + 1 < frames.length ? current : 0;   // start over at the end
  showFrame(from);
  const tick = now => {
    const i = Math.min(frames.length - 1, from + Math.max(0, Math.floor((now - first) / interval)));
    if (i !== current) showFrame(i);
    if (i === frames.length - 1) stop(); else playing = requestAnimationFrame(tick);
  };
  playing = requestAnimationFrame(tick);
}
if ($('frame')) {
  $('frame').addEventListener('input', () => { stop(); follow = false; if (frames.length) showFrame(Number($('frame').value)); });
  $('play').addEventListener('click', () => { if (playing) stop(); else if (frames.length) play(); });
}

// ---- Download: the mesh as an unstructured grid for ParaView and VisIt ----
function toVtu({points, values, vectors, quads}) {
  const n = quads.length / 5, cells = [];
  for (let k = 0; k < quads.length; k += 5) cells.push(quads.subarray(k + 1, k + 5).join(' '));
  const triples = a => { const rows = []; for (let i = 0; i < a.length; i += 3) rows.push(a.subarray(i, i + 3).join(' ')); return rows.join('\n'); };
  const array = (attributes, text) => `<DataArray ${attributes} format="ascii">\n${text}\n</DataArray>`;
  return `<?xml version="1.0"?>
<VTKFile type="UnstructuredGrid" version="0.1" byte_order="LittleEndian">
<UnstructuredGrid><Piece NumberOfPoints="${values.length}" NumberOfCells="${n}">
<PointData Scalars="solution">${array('type="Float32" Name="solution"', values.join('\n'))}${vectors ? '\n' + array('type="Float32" Name="displacement" NumberOfComponents="3"', triples(vectors)) : ''}</PointData>
<Points>${array('type="Float32" NumberOfComponents="3"', triples(points))}</Points>
<Cells>${array('type="Int32" Name="connectivity"', cells.join('\n'))}
${array('type="Int32" Name="offsets"', cells.map((_, i) => 4 * (i + 1)).join('\n'))}
${array('type="UInt8" Name="types"', cells.map(() => 9).join('\n'))}</Cells>
</Piece></UnstructuredGrid></VTKFile>
`;
}
$('download').addEventListener('click', () => {
  if (!frames.length) return;
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([toVtu(frames[current])], {type: 'application/xml'}));
  a.download = `step-${page.step}${frames.length > 1 ? `-${page.frames}-${current + 1}` : ''}.vtu`;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
});

// ---- Controls ----
for (const e of inputs) e.addEventListener('input', solve);
$('controls').addEventListener('submit', e => e.preventDefault());
$('mesh').addEventListener('change', () => viewer?.setMesh($('mesh').checked));
$('raised')?.addEventListener('change', () => {
  viewer?.setRaised($('raised').checked);
  $('tip').hidden = true;
  updateHint();
});
$('warp')?.addEventListener('input', () => { if (frames.length) showFrame(current); });
$('reset').addEventListener('click', () => viewer?.resetCamera());

function setPanel(open) {
  $('panel').hidden = !open;
  $('app').classList.toggle('collapsed', !open);
  $('toggle').setAttribute('aria-expanded', open);
  $('toggle').title = open ? 'Hide settings' : 'Show settings';
}
$('toggle').addEventListener('click', () => {
  const open = $('panel').hidden;
  setPanel(open);
  try { localStorage.setItem('panel', open ? 'open' : 'closed'); } catch { /* storage may be blocked */ }
});
try { setPanel(localStorage.getItem('panel') !== 'closed'); } catch { /* keep it open */ }

const plot = $('view');
plot.addEventListener('pointermove', e => {
  const tip = $('tip');
  if (!frames.length || !viewer || !isFlat() || playing || e.buttons) { tip.hidden = true; return; }
  const [x, y] = viewer.toWorld(e.clientX, e.clientY), u = valueAt(x, y);
  tip.hidden = u === null;
  if (u === null) return;
  // In a deformed body, the position under the pointer is not a coordinate.
  tip.textContent = `${page.symbol} = ${fmt(u)}` + (page.kind === 'warp' ? '' : minus(` at (${x.toFixed(2)}, ${y.toFixed(2)})`));
  const box = plot.getBoundingClientRect(), px = e.clientX - box.left, py = e.clientY - box.top;
  tip.style.left = Math.max(0, Math.min(px + 12, box.width - tip.offsetWidth)) + 'px';
  tip.style.top = (py > 48 ? py - 40 : py + 16) + 'px';
});
plot.addEventListener('pointerleave', () => { $('tip').hidden = true; });

// Browsers may restore old settings on reload, so read the controls first.
function theme() { viewer?.setDark(darkQuery.matches); }
darkQuery.addEventListener('change', theme);
viewer?.setMesh($('mesh').checked);
if ($('raised')) viewer?.setRaised($('raised').checked);
theme();
updateHint();
$('bar').style.background = rampCss;
solve();
