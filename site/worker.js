// SPDX-License-Identifier: LGPL-2.1-or-later
// Runs the deal.II solver off the main thread, so the page stays responsive.
importScripts('solver.js' + location.search);
const ready = createSolver({locateFile: name => name + location.search});
const pause = () => new Promise(resolve => setTimeout(resolve));
let latest = 0;

onmessage = async ({data: {id, step, args}}) => {
  latest = id;
  try {
    const M = await ready;
    const check = code => {
      if (code < 0) throw new Error(M.UTF8ToString(M._error_text()));
      return code;
    };
    // slice() copies out of WASM memory, which the next frame will reuse.
    const copy = (heap, name) => {
      const at = M['_' + name]() / heap.BYTES_PER_ELEMENT;
      return heap.slice(at, at + M[`_${name}_size`]());
    };
    await pause();   // let newer settings arrive first, if there are any
    if (id !== latest) return;

    let ms = 0, paused = performance.now();
    const timed = f => { const t = performance.now(), result = f(); ms += performance.now() - t; return result; };
    check(timed(() => M._start(step, ...args)));
    while (check(timed(() => M._next()))) {
      const frame = {values: copy(M.HEAPF32, 'values'), stats: copy(M.HEAPF64, 'stats')};
      if (M._vectors_size()) frame.vectors = copy(M.HEAPF32, 'vectors');
      if (M._points_size())   // otherwise the mesh is that of the frame before
        Object.assign(frame, {points: copy(M.HEAPF32, 'points'), quads: copy(M.HEAPU32, 'quads'), lines: copy(M.HEAPU32, 'lines')});
      postMessage({id, frame, ms}, Object.values(frame).map(a => a.buffer));
      if (performance.now() - paused > 20) {
        await pause();
        if (id !== latest) return;
        paused = performance.now();
      }
    }
    postMessage({id, done: true});
  } catch (e) {
    postMessage({id, error: String(e.message || e)});
  }
};
