# dealii-demo

[![The wave equation example: settings on the left, and on the right a wave crossing a square mesh, drawn in 3D](assets/wave-equation.png)](https://simfeld.github.io/dealii-demo/step-23.html)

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

- [deal.II](https://dealii.org) by [the deal.II authors](https://dealii.org/authors.html): the finite element
  library, and the tutorials the examples come from. If you publish results obtained with it, please
  [cite it](https://dealii.org/publications.html).
- [vtk.js](https://kitware.github.io/vtk-js/) by Kitware: drawing the solutions.
- [Emscripten](https://emscripten.org): compiling C++ to WebAssembly.

Thanks also to [femjs](https://github.com/brcolow/femjs) by brcolow, an earlier Emscripten build of deal.II that
showed how to get Kokkos to compile.

These projects bring in others. The licences of everything inside the published files are in
[`site/THIRD-PARTY-LICENSES.txt`](site/THIRD-PARTY-LICENSES.txt).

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
- `src/pages.mjs`: the texts and controls of every page; writes `site/index.html` and `site/step-*.html`
- `src/web/`: vtk.js viewer and page logic, bundled into `site/app.js`
- `site/worker.js`, `site/style.css`: written by hand
- `site/social-preview.png`: the picture shown with links to the site
- everything else in `site/` is generated

To add a tutorial: write `src/stepN.cc` with a class that returns one `Frame` at a time, declare its
factory in `src/common.h`, add it to `src/main.cc` and `src/CMakeLists.txt`, and describe its page in
`src/pages.mjs`.

Every push to `main` publishes `site/` to GitHub Pages. The build itself does not run there, so `main`
must contain the rebuilt files. In pull requests, leave them out: see [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

[LGPL-2.1-or-later](LICENSE), like the tutorials.
