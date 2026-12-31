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
[THIRD-PARTY-LICENSES.txt](https://simfeld.github.io/dealii-demo/THIRD-PARTY-LICENSES.txt).

## Build it

You need Docker, and nothing else:

    ./build.sh
    python3 -m http.server 8123 --bind 127.0.0.1 --directory site

Then open http://127.0.0.1:8123/. The first build downloads an image with the compiler and the deal.II library
compiled to WebAssembly. If that fails, it compiles the library itself, which takes a while.
`./build.sh web` skips the solver, for changes to the pages only.

- `src/step*.cc`: one file per tutorial; `src/main.cc` and `src/common.h` connect them to JavaScript
- `src/test.mjs`: compares the results of every solver with known values
- `src/pages.mjs`: the texts and controls of every page
- `src/web/`: vtk.js viewer and page logic
- `static/`: files that are copied to the site as they are
- `docker/Dockerfile`: the image; the deal.II version is set here
- `site/`: the finished site; generated, and not in the repository

To add a tutorial: write `src/stepN.cc` with a class that returns one `Frame` at a time, declare its
factory in `src/common.h`, add it to `src/main.cc` and `src/CMakeLists.txt`, describe its page in
`src/pages.mjs`, and add its expected results to `src/test.mjs`.

GitHub Actions builds and tests every push and pull request, and publishes `main` to GitHub Pages.

## Licence

[LGPL-2.1-or-later](LICENSE), like the tutorials.
