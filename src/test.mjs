// SPDX-License-Identifier: LGPL-2.1-or-later
// Runs every solver and compares the last frame with known results. With these
// settings, the numbers for steps 3, 6, 15, 26 and 38 are those of the original
// tutorial programs. Steps 8 and 23 use coarser meshes than the originals.
// Usage: node test.mjs path/to/solver.js
import {createRequire} from 'node:module';
import {resolve} from 'node:path';

// step, arguments, cells, unknowns, [index in Frame::Stats, value]
const cases = [
  [3, [5, 1, 1, 0], 1024, 1089, [4, .29491]],
  [6, [8, 2, 20, 1], 2507, 11916],
  [8, [6, 1, 1, 0], 6271, 13048, [4, .0328]],
  [15, [.1, 3, 1, 0], 287, 1340, [5, .250327]],
  [23, [6, 2, .33, .5], 4096, 4225, [5, 21.91]],
  [26, [.2, 4, 0, 0], 1938, 2210],
  [38, [4, 2, 0, 0], 1280, 5185, [5, .0212436]],
];

const M = await createRequire(import.meta.url)(resolve(process.argv[2]))();
const check = code => { if (code < 0) throw new Error(M.UTF8ToString(M._error_text())); return code; };
let failed = false;
for (const [step, args, cells, unknowns, [index, value] = []] of cases) {
  let stats, ok = false, text;
  try {
    check(M._start(step, ...args));
    while (check(M._next())) stats = M.HEAPF64.slice(M._stats() / 8, M._stats() / 8 + M._stats_size());
    ok = stats[0] === cells && stats[1] === unknowns && (value === undefined || Math.abs(stats[index] / value - 1) < 1e-3);
    text = `${stats[0]} cells, ${stats[1]} unknowns` + (value === undefined ? '' : `, ${stats[index].toPrecision(6)} (expected ${value})`);
  } catch (e) { text = e.message; }
  console.log(`${ok ? 'ok    ' : 'FAILED'} step-${step}: ${text}`);
  failed ||= !ok;
}
process.exit(failed ? 1 : 0);
