// SPDX-License-Identifier: LGPL-2.1-or-later
// Collects the licences of everything that is compiled into the site.
// build.sh runs this in the container, in the folder with node_modules.
import {existsSync, readdirSync, readFileSync, writeFileSync} from 'node:fs';

const lib = '/emsdk/upstream/emscripten/system/lib/', read = f => readFileSync(f, 'utf8').trim();
const parts = [
  ['deal.II (solver.wasm)', '/dealii/LICENSE.md'],
  ['Boost (solver.wasm)', '/dealii/bundled/boost-1.84.0/LICENSE_1_0.txt'],
  ['Kokkos (solver.wasm)', '/dealii/bundled/kokkos-4.5.01/LICENSE'],
  ['Emscripten (solver.js, solver.wasm)', '/emsdk/upstream/emscripten/LICENSE'],
  ['musl (solver.wasm)', lib + 'libc/musl/COPYRIGHT'],
  ...['libcxx', 'libcxxabi', 'libunwind', 'compiler-rt'].map(n => [`LLVM ${n} (solver.wasm)`, lib + n + '/LICENSE.TXT']),
].map(([name, file]) => [name, read(file)]);
parts.push(['GNU Lesser General Public License 2.1 (deal.II and this site)', read('/demo/LICENSE')]);

// The packages that end up in app.js: vtk.js and what it imports.
for (const name of ['@kitware/vtk.js', 'gl-matrix', 'd3-array', 'd3-color', 'd3-format', 'd3-interpolate', 'd3-scale',
  'fast-deep-equal', 'seedrandom', 'spark-md5']) {
  const dir = `node_modules/${name}/`, file = readdirSync(dir).find(f => /^licen[sc]e/i.test(f));
  let text = file && read(dir + file);
  if (!text && existsSync(dir + 'README.md')) text = read(dir + 'README.md').match(/^LICENSE[\s\S]*/m)?.[0];
  if (!text) throw new Error(`No licence found for ${name}`);
  parts.push([`${name} ${JSON.parse(read(dir + 'package.json')).version} (app.js)`, text]);
}
const line = '='.repeat(78);
writeFileSync(process.argv[2], parts.map(([name, text]) => `${line}\n${name}\n${line}\n\n${text}\n`).join('\n\n'));
