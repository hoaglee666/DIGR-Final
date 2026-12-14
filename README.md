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
