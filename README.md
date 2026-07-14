# Elevator Simulator

## What it does

- Picks up and drops off multiple passengers.
- Keeps moving in the current direction while useful requests remain ahead.
- Does not pick up a passenger traveling in the opposite direction until the elevator reverses.
- Pauses at its current floor during a maintenance window.
- Validates requests before the simulation starts.
- Records a timeline that can be printed by the command-line app.
- Reads request scenarios from a small CSV file.

The scheduler is a basic **LOOK-style** policy. It is not meant to model every detail of a commercial elevator controller.

## Project layout

```text
include/ECElevatorSim.h       public request and simulator API
src/ECElevatorSim.cpp         state machine and scheduling logic
src/main.cpp                  command-line demo and CSV parser
tests/ECElevatorSimTests.cpp  dependency-free test executable
examples/requests.csv         sample scenario
.github/workflows             build/test and container publishing
```

## Build and run

You need a C++17 compiler and CMake 3.20 or newer.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/elevator_cli
```

Run a custom scenario:

```bash
./build/elevator_cli --floors 8 --ticks 24 --input examples/requests.csv
```

CSV format:

```text
time,source,destination
0,1,6
8,-1,-1
11,0,0
```

`-1,-1` starts maintenance and `0,0` ends it. Lines beginning with `#` are ignored. Inline comments are not supported.

## Tests

The tests use plain C++ and CTest, so the build does not download a test framework.

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

To run the same memory and undefined-behavior checks used by CI:

```bash
cmake -S . -B build-sanitized \
  -DCMAKE_BUILD_TYPE=Debug \
  -DELEVATOR_ENABLE_SANITIZERS=ON
cmake --build build-sanitized
ctest --test-dir build-sanitized --output-on-failure
```

## Docker

The image is built in two stages, runs as a non-root user, and executes the tests before the runtime image is produced. Both stages use Debian 12 so the compiled binary and runtime C/C++ libraries stay compatible.

```bash
docker build -t elevator-sim .
docker run --rm elevator-sim
```

The default container command is quiet so it works as a smoke test. To see the built-in simulation:

```bash
docker run --rm elevator-sim --ticks 24
```

## GitHub Actions

`ci.yml` runs on pushes and pull requests. It:

1. builds with warnings treated as errors,
2. runs the unit tests,
3. repeats the tests with address and undefined-behavior sanitizers,
4. builds the Docker image, and
5. runs the container with a read-only filesystem, no Linux capabilities, and `no-new-privileges`.

`release.yml` uses exact action release versions and publishes to GitHub Container Registry only when a version tag such as `v1.0.0` is pushed. Pull requests never receive package write permission, and the release workflow uses the repository-scoped `GITHUB_TOKEN` rather than a long-lived registry secret.
