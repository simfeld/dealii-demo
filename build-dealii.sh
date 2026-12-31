#!/bin/bash
# Compile the deal.II library to WebAssembly, into the Docker volume
# "dealii-wasm". Needed once, before build.sh; it takes a long time.
# Usage: DEALII_SRC=/path/to/dealii ./build-dealii.sh
set -euo pipefail
DEALII_SRC="${DEALII_SRC:-$HOME/projects/dealii}"
docker run --rm -v "$DEALII_SRC":/dealii:ro -v "${VOLUME:-dealii-wasm}":/build emscripten/emsdk:7.0.5 bash -c '
  set -e
  mkdir -p /build/native /build/dealii
  # This tool runs during the build, so it must be a native program.
  c++ -O2 -std=c++17 /dealii/cmake/scripts/expand_instantiations.cc -o /build/native/expand_instantiations
  export PATH=/build/native:$PATH
  cd /build/dealii
  emcmake cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
    -DCMAKE_CXX_FLAGS="-DKOKKOS_IMPL_32BIT -fwasm-exceptions" -DCMAKE_EXE_LINKER_FLAGS="-fwasm-exceptions" \
    -DDEAL_II_ALLOW_AUTODETECTION=OFF -DDEAL_II_WITH_TASKFLOW=OFF -DDEAL_II_WITH_TBB=OFF \
    -DDEAL_II_WITH_MPI=OFF -DDEAL_II_WITH_LAPACK=OFF -DDEAL_II_WITH_UMFPACK=OFF -DDEAL_II_WITH_ZLIB=OFF \
    -DDEAL_II_FORCE_BUNDLED_BOOST=ON -DDEAL_II_FORCE_BUNDLED_KOKKOS=ON \
    -DDEAL_II_UNITY_BUILD=ON -DDEAL_II_COMPONENT_EXAMPLES=OFF /dealii
  [ -n "'"${CONFIGURE_ONLY:-}"'" ] || make -j6'
