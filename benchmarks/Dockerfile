FROM docker.io/library/fedora:45

ARG JOBS=12

RUN dnf install -y \
    cargo \
    gcc \
    gcc-c++ \
    git \
    ninja-build \
    python3 \
    tar \
    gzip \
    util-linux \
    && dnf clean all

ARG CMAKE_VERSION=4.5.1
RUN curl -fL https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-x86_64.tar.gz \
    | tar -C /opt -xz
ENV PATH="/opt/cmake-${CMAKE_VERSION}-linux-x86_64/bin:${PATH}"

ARG SENTENCEPIECE_COMMIT=a28cbf07e16d6437e63ad0cf1d3c30ada69a42f8
COPY cpp/encode_lite.cpp cpp/encode_sentencepiece.cpp /opt/
RUN git clone https://github.com/google/sentencepiece.git /opt/sentencepiece \
    && git -C /opt/sentencepiece checkout ${SENTENCEPIECE_COMMIT} \
    && cp /opt/encode_lite.cpp /opt/sentencepiece/lite/encode_lite.cpp \
    && printf '\nadd_executable(encode_lite encode_lite.cpp)\ntarget_link_libraries(encode_lite cached_sentencepiece_lite sentencepiece_lite)\n' \
       >> /opt/sentencepiece/lite/CMakeLists.txt \
    && cp /opt/encode_sentencepiece.cpp /opt/sentencepiece/src/encode_sentencepiece.cpp \
    && printf '\nadd_executable(encode_sentencepiece encode_sentencepiece.cpp)\ntarget_link_libraries(encode_sentencepiece sentencepiece-static ${SPM_LIBS})\n' \
       >> /opt/sentencepiece/src/CMakeLists.txt \
    && cmake -S /opt/sentencepiece -B /opt/sentencepiece/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build /opt/sentencepiece/build -j ${JOBS} --target spm_to_fb encode_lite encode_sentencepiece

COPY rust /opt/rust_benchmarks
RUN cargo build --release --jobs ${JOBS} --manifest-path /opt/rust_benchmarks/Cargo.toml

RUN git config --global --add safe.directory '*'

WORKDIR /workspace
