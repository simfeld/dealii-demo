# deal.II in the browser

Seven small finite element programs that run in your browser: **https://simfeld.github.io/dealii-demo/**

Change a parameter, and the [deal.II](https://dealii.org) C++ library, compiled to WebAssembly, solves the
problem again on your own computer. The site is meant as a playful companion to the
[deal.II tutorial](https://dealii.org/current/doxygen/deal.II/Tutorial.html), which explains the mathematics
and the code.

This is a personal project. It is not an official deal.II site.

| Page | Tutorial | Original authors |
|---|---|---|
| Poisson equation | [step-3](https://dealii.org/current/doxygen/deal.II/step_3.html) | the deal.II authors |
| Adaptive mesh | [step-6](https://dealii.org/current/doxygen/deal.II/step_6.html) | the deal.II authors |
| Elasticity | [step-8](https://dealii.org/current/doxygen/deal.II/step_8.html) | the deal.II authors |
| Minimal surface | [step-15](https://dealii.org/current/doxygen/deal.II/step_15.html) | Sven Wetterauer |
| Wave equation | [step-23](https://dealii.org/current/doxygen/deal.II/step_23.html) | Wolfgang Bangerth |
| Heat equation | [step-26](https://dealii.org/current/doxygen/deal.II/step_26.html) | Wolfgang Bangerth |
| Curved surface | [step-38](https://dealii.org/current/doxygen/deal.II/step_38.html) | Andrea Bonito, Sebastian Pauletti |

The programs are adapted from the tutorials: they take parameters from the page and return arrays instead of
writing files. Some defaults differ, mostly to keep the pages quick.

## Credits

This site is a thin layer on top of other people's work.

| Project | Used for | Licence |
|---|---|---|
| [deal.II](https://dealii.org) by [the deal.II authors](https://dealii.org/authors.html) | The finite element library, and the tutorials the examples come from | Library: Apache-2.0 with LLVM exception, or LGPL-2.1-or-later. Tutorials: LGPL-2.1-or-later |
| [vtk.js](https://kitware.github.io/vtk-js/) by Kitware | Drawing the solutions | BSD-3-Clause |
| [Emscripten](https://emscripten.org) | Compiling C++ to WebAssembly | MIT or NCSA |
| [LLVM](https://llvm.org) (libc++, libc++abi, libunwind, compiler-rt) and [musl](https://musl.libc.org) | The compiler, and the C and C++ standard libraries inside the solver | Apache-2.0 with LLVM exception; MIT |
| [Kokkos](https://kokkos.org) | Used by deal.II | Apache-2.0 with LLVM exception |
| [Boost](https://www.boost.org) | Used by deal.II | BSL-1.0 |
| [D3](https://d3js.org) (array, color, format, interpolate, scale), [glMatrix](https://glmatrix.net), [fast-deep-equal](https://github.com/epoberezkin/fast-deep-equal), [seedrandom](https://github.com/davidbau/seedrandom), [SparkMD5](https://github.com/satazor/js-spark-md5) | Used by vtk.js | ISC; MIT |
| [esbuild](https://esbuild.github.io) | Bundling the JavaScript | MIT |
| [Matplotlib](https://matplotlib.org) | The "plasma" colour map, by Nathaniel J. Smith and Stéfan van der Walt | CC0 |

[femjs](https://github.com/brcolow/femjs) by brcolow compiled deal.II with Emscripten earlier, and showed that
Kokkos needs `KOKKOS_IMPL_32BIT`. No code was taken from it.

The full licence texts of everything inside the published files are in
[`site/THIRD-PARTY-LICENSES.txt`](site/THIRD-PARTY-LICENSES.txt). If you publish results obtained with deal.II,
please [cite it](https://dealii.org/publications.html).

## Run it locally

The finished site is in `site/`, so nothing has to be built:

    python3 -m http.server 8123 --bind 127.0.0.1 --directory site

Then open http://127.0.0.1:8123/.

## Build it

You need Docker and the deal.II sources. The published files were built from deal.II commit
[`2f7322baa3`](https://github.com/dealii/dealii/commit/2f7322baa3) (9.9.0-pre).

    export DEALII_SRC=/path/to/dealii
    ./build-dealii.sh    # the library: once, takes a long time
    ./build.sh           # the site; or one part: ./build.sh solver, ./build.sh web

- `src/step*.cc`: one file per tutorial; `src/main.cc` and `src/common.h` connect them to JavaScript
- `src/pages.mjs`: the texts and controls of every page; writes `site/step-*.html`
- `src/web/`: vtk.js viewer and page logic, bundled into `site/app.js`
- `site/worker.js`, `site/style.css`, `site/index.html`: written by hand; the rest of `site/` is generated

To add a tutorial: write `src/stepN.cc` with a class that returns one `Frame` at a time, declare its
factory in `src/common.h`, add it to `src/main.cc` and `src/CMakeLists.txt`, and describe its page in
`src/pages.mjs`.

Every push to `main` publishes `site/` to GitHub Pages. The build itself does not run there, so commit the
rebuilt files.

## Licence

[LGPL-2.1-or-later](LICENSE), like the tutorials.
