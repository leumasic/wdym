FROM docker.io/emscripten/emsdk:7.0.5 AS emsdk

FROM docker.io/library/fedora:45

RUN dnf install -y gcc gcc-c++ git ninja-build patch tar gzip \
    && dnf clean all

ARG CMAKE_VERSION=4.5.1
RUN curl -fL https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-x86_64.tar.gz \
    | tar -C /opt -xz

COPY --from=emsdk /emsdk /emsdk

ENV CC=gcc
ENV CXX=g++
ENV EMSDK=/emsdk
ENV PATH="/opt/cmake-${CMAKE_VERSION}-linux-x86_64/bin:${PATH}:/emsdk/upstream/emscripten"

WORKDIR /workspace
CMD ["bindings/typescript/build-wasm.sh"]
