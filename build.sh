#!/bin/bash
# Compile the solver to WebAssembly and bundle the vtk.js viewer.
# Needs Docker, the deal.II sources, and the library from build-dealii.sh.
# Usage: ./build.sh [solver|web]   (default: both, side by side)
set -euo pipefail
cd "$(dirname "$0")"
DEALII_SRC="${DEALII_SRC:-$HOME/projects/dealii}"
IMAGE=emscripten/emsdk:7.0.5

solver() {
  docker run --rm -v "$DEALII_SRC":/dealii:ro -v dealii-wasm:/build \
    -v "$PWD":/demo $IMAGE bash -c '
      set -e
      mkdir -p /build/demo-solver && cd /build/demo-solver
      emcmake cmake -DCMAKE_BUILD_TYPE=Release \
        -Ddeal.II_DIR=/build/dealii/lib/cmake/deal.II /demo/src
      make -j6
      cp solver.js solver.wasm /demo/site/'
}
web() {
  docker run --rm -v "$DEALII_SRC":/dealii:ro -v dealii-wasm:/build \
    -v "$PWD":/demo $IMAGE bash -c '
      set -e
      mkdir -p /build/demo-web && cd /build/demo-web
      cp /demo/src/web/* .
      npm install --ignore-scripts --no-audit --no-fund
      cp package-lock.json /demo/src/web/
      npx esbuild main.js --bundle --minify --format=iife --target=es2022 \
        --legal-comments=linked --outfile=/demo/site/app.js
      node /demo/src/licenses.mjs /demo/site/THIRD-PARTY-LICENSES.txt'
}
case "${1:-all}" in
  solver) solver ;;
  web) web ;;
  all) solver & a=$!; web & b=$!; wait $a; wait $b ;;
  *) echo "usage: $0 [solver|web]" >&2; exit 2 ;;
esac

# Write the pages. They carry a hash of the files they load, so that a browser
# cannot combine a new page with old cached files.
v=$(cat site/app.js site/style.css site/worker.js site/solver.js site/solver.wasm | shasum | cut -c1-10)
docker run --rm -v "$PWD":/demo $IMAGE node /demo/src/pages.mjs /demo/site "$v"
ls -l site
