#!/bin/bash
# Builds the site into site/. Needs only Docker.
# Usage: ./build.sh          build and test everything
#        ./build.sh web      only the JavaScript and the pages
#        ./build.sh image    only make sure that the deal.II image is there
set -euo pipefail
cd "$(dirname "$0")"

# The image holds the compiler and the compiled deal.II library. Its tag comes
# from the Dockerfile, so that a changed Dockerfile leads to a new image.
IMAGE=ghcr.io/simfeld/dealii-demo:$(git hash-object docker/Dockerfile | cut -c1-12)

image() {
  docker image inspect "$IMAGE" > /dev/null 2>&1 && return
  docker pull -q "$IMAGE" && return
  echo "Could not download the deal.II image, so building it. This takes a while."
  docker build -t "$IMAGE" docker
}
run() {
  docker run --rm -v "$PWD":/demo -v dealii-demo-build:/build "$IMAGE" bash -euc "$1"
}
solver() {
  run 'emcmake cmake -S /demo/src -B /build/solver -DCMAKE_BUILD_TYPE=Release -Ddeal.II_DIR=/opt/dealii/lib/cmake/deal.II
       cmake --build /build/solver -j 4
       node /demo/src/test.mjs /build/solver/solver.js
       cp /build/solver/solver.js /build/solver/solver.wasm /demo/site/'
}
web() {
  run 'mkdir -p /build/web && cd /build/web
       cp /demo/src/web/* .
       npm ci --ignore-scripts --no-audit --no-fund
       npx esbuild main.js --bundle --minify --format=iife --target=es2022 --outfile=/demo/site/app.js
       node /demo/src/licenses.mjs /demo/site/THIRD-PARTY-LICENSES.txt
       cp /demo/static/* /demo/site/'
}

mkdir -p site
case "${1:-all}" in
  image) image; exit ;;
  web) image; web ;;
  all) image; solver & a=$!; web & b=$!; wait $a; wait $b ;;
  *) echo "usage: $0 [web|image]" >&2; exit 2 ;;
esac
run 'node /demo/src/pages.mjs /demo/site'
