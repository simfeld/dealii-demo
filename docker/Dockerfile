# deal.II compiled to WebAssembly, together with the compiler that built it.
# Any change to this file makes GitHub Actions build a new image, which takes a while.
FROM emscripten/emsdk:7.0.5 AS build
ARG JOBS=4
# 9.9.0-pre
ARG DEALII_COMMIT=2f7322baa3571cb878ab591530d13b4433295db9
RUN git init -q /dealii && cd /dealii \
 && git fetch -q --depth 1 https://github.com/dealii/dealii.git $DEALII_COMMIT \
 && git checkout -q FETCH_HEAD
# This tool runs during the build, so it must be a native program.
RUN mkdir /native && c++ -O2 -std=c++17 /dealii/cmake/scripts/expand_instantiations.cc -o /native/expand_instantiations
ENV PATH="/native:${PATH}"
# KOKKOS_IMPL_32BIT: Kokkos otherwise insists on 64-bit pointers.
RUN emcmake cmake -S /dealii -B /build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
    -DCMAKE_CXX_FLAGS="-DKOKKOS_IMPL_32BIT -fwasm-exceptions" -DCMAKE_EXE_LINKER_FLAGS="-fwasm-exceptions" \
    -DDEAL_II_ALLOW_AUTODETECTION=OFF -DDEAL_II_WITH_TASKFLOW=OFF -DDEAL_II_WITH_TBB=OFF \
    -DDEAL_II_WITH_MPI=OFF -DDEAL_II_WITH_LAPACK=OFF -DDEAL_II_WITH_UMFPACK=OFF -DDEAL_II_WITH_ZLIB=OFF \
    -DDEAL_II_FORCE_BUNDLED_BOOST=ON -DDEAL_II_FORCE_BUNDLED_KOKKOS=ON \
    -DDEAL_II_UNITY_BUILD=ON -DDEAL_II_COMPONENT_EXAMPLES=OFF -DCMAKE_INSTALL_PREFIX=/opt/dealii
RUN cmake --build /build -j $JOBS && cmake --install /build > /dev/null
RUN mkdir /opt/dealii/licenses && cd /dealii/bundled \
 && cp boost-*/LICENSE_1_0.txt /opt/dealii/licenses/boost.txt \
 && cp kokkos-*/LICENSE /opt/dealii/licenses/kokkos.txt

FROM emscripten/emsdk:7.0.5
LABEL org.opencontainers.image.source=https://github.com/simfeld/dealii-demo
LABEL org.opencontainers.image.description="deal.II compiled to WebAssembly, for dealii-demo"
COPY --from=build /opt/dealii /opt/dealii
