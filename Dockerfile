FROM debian:bookworm-slim AS build

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        ninja-build \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /source
COPY CMakeLists.txt ./
COPY include ./include
COPY src ./src
COPY tests ./tests

RUN cmake -S . -B build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DELEVATOR_WARNINGS_AS_ERRORS=ON \
    && cmake --build build --parallel \
    && ctest --test-dir build --output-on-failure

FROM debian:bookworm-slim AS runtime

RUN apt-get update \
    && apt-get install -y --no-install-recommends libstdc++6 \
    && rm -rf /var/lib/apt/lists/* \
    && groupadd --gid 10001 elevator \
    && useradd --uid 10001 --gid 10001 --no-create-home --shell /usr/sbin/nologin elevator

COPY --from=build --chown=10001:10001 /source/build/elevator_cli /usr/local/bin/elevator-sim

USER 10001:10001
ENTRYPOINT ["/usr/local/bin/elevator-sim"]
CMD ["--quiet"]