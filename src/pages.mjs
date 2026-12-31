// SPDX-License-Identifier: LGPL-2.1-or-later
// Writes site/index.html and site/step-*.html. Usage: node pages.mjs <site directory>
//
// kind:   'height'   flat picture that can be raised into a 3D surface
//         'warp'     flat body that is drawn deformed
//         'surface'  mesh that is already three-dimensional
// frames: what the frames of a problem are, and how long Play shows each (ms)
// sliders: [id, label, min, max, step, value], in the order of the C++ arguments
// stats:  [label, index in Frame::Stats, format]
import {createHash} from 'node:crypto';
import {readFileSync, writeFileSync} from 'node:fs';

const CELLS = ['Cells', 0, 'count'], DOFS = ['Unknowns', 1, 'count'], CG = ['CG iterations', 2, 'count'];
const cycles = {name: 'cycle', label: 'Cycle shown', interval: 800};
const time = {name: 'time', label: 'Time shown', interval: 33};

const pages = [
  {step: 3, title: 'Poisson equation', kind: 'height',
    text: 'Solves −Δu = f on the square [−1, 1]², with u = g on the boundary.',
    sliders: [['refinement', 'Mesh refinements', 0, 6, 1, 3], ['degree', 'Polynomial degree', 1, 3, 1, 1],
      ['rhs', 'Right-hand side f', -5, 5, .5, 1], ['boundary', 'Boundary value g', -1, 1, .1, 0]],
    stats: [CELLS, DOFS, CG]},
  {step: 6, title: 'Adaptive mesh', kind: 'height', frames: cycles,
    text: 'Solves −∇·(a∇u) = 1 on a disc, with u = 0 on the boundary. The coefficient a jumps at radius 0.5, which puts a kink in the solution. After each solve, deal.II estimates the error on every cell and refines the cells where it is largest.',
    sliders: [['cycles', 'Refinement cycles', 1, 8, 1, 8], ['degree', 'Polynomial degree', 1, 3, 1, 2],
      ['inner', 'Coefficient a inside radius 0.5', 1, 50, 1, 20]],
    check: ['adaptive', 'Refine adaptively'],
    note: 'Turn this off to refine every cell instead. That run stops before 60,000 unknowns.',
    stats: [CELLS, DOFS, CG, ['Estimated error', 5, 'fixed']]},
  {step: 8, title: 'Elasticity', kind: 'warp', frames: cycles, symbol: '|u|',
    text: 'Solves the equations of linear elasticity for a square body whose edges are held in place. Two forces push it to the right, around (−0.5, 0) and (0.5, 0), and one pushes it upwards at the centre. The colour shows how far each point moves.',
    sliders: [['cycles', 'Refinement cycles', 1, 8, 1, 6], ['lambda', 'Lamé parameter λ', 0, 20, .5, 1],
      ['mu', 'Shear modulus μ', .2, 5, .2, 1]],
    note: 'A larger μ makes the body stiffer. A larger λ makes it harder to compress.',
    stats: [CELLS, DOFS, CG, ['Largest displacement', 4, 'fixed']]},
  {step: 15, title: 'Minimal surface', kind: 'height', trueHeight: true, range: [-1, 1],
    frames: {name: 'newton', label: 'Newton step shown', interval: 300},
    text: 'Finds the surface of least area inside a wavy wire frame, like a soap film. The equation is nonlinear, so Newton’s method improves a first guess step by step. The mesh is refined after every five steps.',
    sliders: [['alpha', 'Newton step length', .1, 1, .1, .3], ['meshes', 'Number of meshes', 1, 6, 1, 4],
      ['waves', 'Waves in the frame', .25, 1.5, .25, 1]],
    note: 'The tutorial uses a step length of 0.1, which is safe but slow. Long steps can fail to converge.',
    stats: [CELLS, DOFS, CG, ['Residual', 5, 'short']]},
  {step: 23, title: 'Wave equation', kind: 'height', range: [-1, 1], frames: time,
    text: 'Solves the wave equation on a square. Waves enter through an opening in the left side, which then closes. After that no energy enters or leaves, and the waves bounce around.',
    sliders: [['refinement', 'Mesh refinements', 3, 6, 1, 6], ['frequency', 'Wave frequency', .5, 4, .5, 2],
      ['width', 'Half-width of the opening', .05, 1, .01, .33], ['duration', 'Opening closes at time', .25, 5, .25, .5]],
    note: 'Fast waves need a fine mesh. On a coarse one they break up into ripples.',
    stats: [CELLS, DOFS, CG, ['Energy', 5, 'short']]},
  {step: 26, title: 'Heat equation', kind: 'height', frames: time,
    text: 'Solves the heat equation on an L-shaped domain. Two heat sources take turns, one at the lower right and one at the top. Every five time steps the mesh is adapted, so the small cells follow the heat.',
    sliders: [['period', 'Period of the sources', .05, .5, .05, .2], ['levels', 'Adaptive mesh levels', 0, 5, 1, 4]],
    stats: [CELLS, DOFS, CG]},
  {step: 38, title: 'Curved surface', kind: 'surface',
    text: 'Solves the Laplace–Beltrami equation, the counterpart of the Poisson equation on a curved surface, on a half sphere. The exact solution is known, so the true error can be measured.',
    sliders: [['refinement', 'Mesh refinements', 0, 5, 1, 4], ['degree', 'Polynomial degree', 1, 3, 1, 2]],
    note: 'The degree applies to the solution and to the shape of the cells.',
    stats: [CELLS, DOFS, CG, ['Error (H¹ norm)', 5, 'short']]},
];

const site = process.argv[2];

// The pages carry a hash of the files they load, so that a browser cannot
// combine a new page with old cached files.
const hash = createHash('sha1');
for (const f of ['app.js', 'style.css', 'worker.js', 'solver.js', 'solver.wasm']) hash.update(readFileSync(`${site}/${f}`));
const version = hash.digest('hex').slice(0, 10);

const address = 'https://simfeld.github.io/dealii-demo/';

// What chat programs and social networks show for a link. They need full addresses.
const preview = (title, description, file) => `<meta name="description" content="${description}">
<meta property="og:type" content="website">
<meta property="og:site_name" content="dealii-demo">
<meta property="og:title" content="${title}">
<meta property="og:description" content="${description}">
<meta property="og:url" content="${address}${file}">
<meta property="og:image" content="${address}social-preview.png">
<meta property="og:image:width" content="1280">
<meta property="og:image:height" content="640">
<meta property="og:image:alt" content="The wave equation example: a wave crossing a square mesh, drawn in 3D">
<meta name="twitter:card" content="summary_large_image">`;

const slider = ([id, label, min, max, step, value]) =>
  `    <label class="field"><span>${label} <output id="o-${id}"></output></span><input type="range" id="${id}" data-arg min="${min}" max="${max}" step="${step}" value="${value}"></label>\n`;
const toggle = (id, label) =>
  `      <label class="switch"><input type="checkbox" role="switch" id="${id}" checked> ${label}</label>\n`;

for (const p of pages) {
  const nav = pages.map(q => `    <a href="step-${q.step}.html"${q === p ? ' aria-current="page"' : ''}>${q.title}</a>`).join('\n');
  const data = {step: p.step, kind: p.kind, symbol: p.symbol || 'u', ...(p.trueHeight && {trueheight: ''}),
    ...(p.range && {range: p.range.join()}), ...(p.frames && {frames: p.frames.name, interval: p.frames.interval})};
  writeFileSync(`${site}/step-${p.step}.html`, `<!DOCTYPE html>
<html lang="en">
<!-- Written by src/pages.mjs: edit that file instead. -->
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>${p.title} – dealii-demo</title>
${preview(p.title, `${p.text.split('. ')[0].replace(/\.$/, '')}. Runs in your browser with deal.II and WebAssembly.`, `step-${p.step}.html`)}
<link rel="icon" href="data:,">
<link rel="stylesheet" href="style.css?v=${version}">
</head>
<body ${Object.entries(data).map(([k, v]) => `data-${k}="${v}"`).join(' ')}>
<main class="app" id="app">
<div id="panel">
  <header>
    <p class="site"><a href="index.html">dealii-demo</a></p>
    <p class="note">FEM in your browser</p>
    <p class="about">The <a href="https://dealii.org">deal.II</a> C++ library, compiled to WebAssembly, solves each example in your browser. Change a setting and it solves again.</p>
  </header>
  <nav aria-label="Examples">
${nav}
  </nav>
  <h1>${p.title}</h1>
  <p>${p.text}</p>
  <p>Based on the <a href="https://dealii.org/current/doxygen/deal.II/step_${p.step}.html">step-${p.step} tutorial</a>.</p>
  <form id="controls" class="group">
    <h2>Problem</h2>
${p.sliders.map(slider).join('')}${p.check ? `    <label class="check"><input type="checkbox" id="${p.check[0]}" data-arg checked> ${p.check[1]}</label>\n` : ''}${p.note ? `    <p class="note">${p.note}</p>\n` : ''}  </form>
  <section class="group">
    <h2>View</h2>
${p.frames ? `    <div class="frames"><label class="field"><span>${p.frames.label} <output id="o-frame"></output></span><input type="range" id="frame" min="0" max="0" value="0"></label><button type="button" id="play">Play</button></div>\n` : ''}${p.kind === 'warp' ? '    <label class="field"><span>Deformation drawn <output id="o-warp"></output></span><input type="range" id="warp" min="0" max="1" step="0.01" value="0.6"></label>\n' : ''}    <div class="row">
${p.kind === 'height' ? toggle('raised', '3D view') : ''}${toggle('mesh', 'Mesh')}    </div>
    <div class="row">
      <button type="button" id="reset">Reset view</button>
      <button type="button" id="download">Download .vtu</button>
    </div>
    <p id="hint" class="note"></p>
  </section>
  <p class="note">A personal project, not an official deal.II site. <a href="https://github.com/simfeld/dealii-demo">Source</a> · <a href="THIRD-PARTY-LICENSES.txt">Licences</a></p>
</div>
<div class="plot">
  <button type="button" id="toggle" aria-controls="panel" aria-expanded="true" aria-label="Settings panel" title="Hide settings"><svg width="18" height="18" viewBox="0 0 18 18" fill="none" stroke="currentColor" stroke-width="1.5" aria-hidden="true"><rect x="1.75" y="2.75" width="14.5" height="12.5" rx="2"/><path d="M6.75 3v12"/></svg></button>
  <div id="progress" role="progressbar" aria-label="Solving"></div>
  <div id="view" role="img" aria-busy="true" aria-label="Plot of the solution ${p.symbol || 'u'}"></div>
  <p id="status" role="status"></p>
  <dl id="stats" aria-label="Computation" hidden>
${p.stats.map(([label, index, format]) => `    <dt>${label}</dt><dd data-stat="${index}" data-format="${format}"></dd>\n`).join('')}    <dt>Compute time</dt><dd id="r-time"></dd>
  </dl>
  <div class="scale"><span id="s-max"></span><div id="bar"></div><span id="s-min"></span></div>
  <div id="tip" hidden></div>
</div>
</main>
<script src="app.js?v=${version}"></script>
</body>
</html>
`);
}

// The start page only forwards to the first example, but links to it need a preview too.
writeFileSync(`${site}/index.html`, `<!DOCTYPE html>
<html lang="en">
<!-- Written by src/pages.mjs: edit that file instead. -->
<head>
<meta charset="utf-8">
<title>dealii-demo</title>
${preview('dealii-demo: FEM in your browser', 'Seven finite element examples, solved in your browser by the deal.II C++ library and WebAssembly.', '')}
<meta http-equiv="refresh" content="0; url=step-${pages[0].step}.html">
</head>
<body><a href="step-${pages[0].step}.html">${pages[0].title}</a></body>
</html>
`);
