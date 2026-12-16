# How to set up things

## Ubuntu

essential

```plaintext
sudo apt install -y \
    build-essential \
    git \
    cmake \
    pkg-config \
    gdb \
    make
```

raylib

```code
sudo apt install -y \
    libasound2-dev \
    libx11-dev \
    libxrandr-dev \
    libxi-dev \
    libgl1-mesa-dev \
    libglu1-mesa-dev \
    libxcursor-dev \
    libxinerama-dev \
    libwayland-dev \
    libxkbcommon-dev
```

set up raylib dir

```plaintext
mkdir -p ~/development/libraries
cd ~/development/libraries
```

```plaintext
git clone --branch 5.0 --depth 1 \
    https://github.com/raysan5/raylib.git raylib-5.0
```

enter `plaintext cd raylib-5.0/src`
compile `plaintext make PLATFORM=PLATFORM_DESKTOP`
install `plaintext sudo make install`
update shared cache `plaintext sudo ldconfig`

or if use the cmakelists.txt

```plaintext
cd ~/projects/digr/final

cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug

cmake --build build -j$(nproc)
```

run

```plaintext
./build/dijkstra
```

## Windows

after install Cmake and C++ compiler

```plaintext
cd path\to\final

cmake -S . -B build

cmake --build build --config Debug
```

run

```plaintext

.\build\Debug\dijkstra.exe
```

## Run the Dijkstra engine tests

The tests check the algorithm without opening the graphical application.

### Using CMake

After configuring and building the project:

```bash
ctest --test-dir build --output-on-failure
```

### Using the test script (Ubuntu/Linux)

From the repository root:

```bash
bash tests/run_dijkstra_tests.sh
```

The test script requires the same raylib and Linux development libraries as the application.

## Saving and loading graphs

Use **SAVE** or **LOAD** in the top toolbar. Enter a file path and press
**Enter** to confirm, or **Esc** to cancel. Relative paths are resolved from
the directory where the application was launched. For example, entering
`my_graph.txt` saves or loads that file in the current working directory.

The native `.txt` format is versioned and preserves vertex labels and
positions, edge endpoints and weights, each edge's direction settings, the
graph's directed-mode setting, and the selected source and target. Loading is
validated before replacing the current graph, so an invalid file does not
erase the graph currently on the canvas.

## Dijkstra visualization controls

After building and launching the application:

- Select a source with **S + Left Click** and a target with **T + Left Click**.
- Select a vertex and press **F2** to rename it. Labels must be unique and at most 12 characters.
- Press **RUN** to calculate Dijkstra's steps and start playback.
- **PLAY / PAUSE** or **Space** toggles automatic playback.
- **PREV / Left Arrow** moves one recorded step backward.
- **NEXT / Right Arrow** moves one recorded step forward.
- **RESET** returns to the first recorded step and pauses.
- **SPEED** cycles through 0.5x, 1x, and 2x playback speeds.

The right panel shows the current step's distance and predecessor values.
Vertices show their current tentative distance below the node. Green rings
indicate finalized vertices, orange rings indicate the active vertex, and the
final shortest-path edges are highlighted in green.

Editing the graph or changing its source/target selection invalidates the
previous run. Press **RUN** again to calculate a fresh sequence of steps.
