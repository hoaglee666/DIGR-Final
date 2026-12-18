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
    make \
    libopencv-dev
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

## Run the automated tests

The automated tests check the Dijkstra engine and image-reference coordinate mapping without opening the graphical application.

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
**Enter** to confirm, or **Esc** to cancel. In the Load panel, use **BROWSE**
to open the system file picker (Linux: Zenity or KDialog; if neither is installed,
you can still type the path). Relative paths are resolved from
the directory where the application was launched. The default path is `output/my_graph.txt`. The application creates the `output/` directory automatically when saving if it does not already exist. You can still enter another relative or absolute path.


The **LOAD** action detects the file format from its first header line. It accepts the native format, an adjacency matrix, or an edge list. Imported vertices receive numeric labels (1, 2, 3, ...) and are arranged in a circle on the canvas; the optional `SELECTION` line can set the source and target during import; if it is
omitted, select them after importing. Format keywords are case-insensitive.

### Adjacency matrix format

The first line contains `MATRIX`, the vertex count, and the graph mode. Use `DIRECTED` or `UNDIRECTED`. Then provide an N-by-N matrix of non-negative integer weights. A value of 0 means there is no edge, so this format cannot represent a zero-weight edge. Undirected matrices must be symmetric. Optionally add `SELECTION source target` after the matrix; use 1-based vertex numbers, or `-1 -1` for no selection.

```text
MATRIX 4 UNDIRECTED
0 4 0 8
4 0 2 0
0 2 0 3
8 0 3 0
```

### Edge list format

The first line contains `EDGE_LIST`, the vertex count, edge count, and graph mode. Each following line contains a 1-based start vertex, end vertex, and non-negative weight. A weight of 0 is allowed. Optionally add `SELECTION source target` after all edges; use 1-based vertex numbers, or `-1 -1` for no selection.

```text
EDGE_LIST 4 4 DIRECTED
1 2 4
1 4 8
2 3 2
3 4 3
```

The native `.txt` format is versioned and preserves vertex labels and
positions, edge endpoints and weights, each edge's direction settings, the
graph's directed-mode setting, and the selected source and target. Loading is
validated before replacing the current graph, so an invalid file does not
erase the graph currently on the canvas. Generated files inside `output/` and
local build artifacts are excluded by `.gitignore`.

### Running tests individually on Linux

The test runners can be used without configuring the CMake build:

```bash
bash run_dijkstra_tests.sh
bash run_image_reference_tests.sh
```

Both scripts compile their test executable and run it. They require the Raylib
development library and its Linux dependencies to be installed.

### Running tests through CMake

For a CMake build, configure with the compatibility setting needed by the
bundled Raylib 5.0 source:

```bash
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_TESTING=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Importing a graph reference image

Use **IMAGE** in the top toolbar to load a PNG or JPG file. You can choose a
file with **BROWSE**, or type/paste its path into the field and press **Enter**.
The image is fitted inside the graph canvas without being stretched. It appears
behind the graph at reduced opacity, so you can trace it by adding vertices,
moving them, and connecting them with weighted edges using the normal editor
controls.

Use **HIDE BG / SHOW BG** to temporarily hide or show the reference image
without deleting the graph. Importing another image replaces the current
reference. The reference image is kept for the current application session;
it is not written into graph files and is not part of the graph data.

The image-reference module also provides conversions between original image
pixel coordinates and canvas coordinates. These shared conversions are the
foundation for the later automatic-recognition stage, where detected vertex
positions can be placed accurately over the displayed image.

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


## Built-in sample graphs and random generation

Select **LOAD SAMPLE** to open the graph chooser. It includes:
- **Weighted detour**: the original four-vertex directed example.
- **Undirected network**: a six-vertex weighted undirected graph.
- **Directed network**: a six-vertex weighted directed graph.
- **Random graph**: generates 5-50 vertices and a random number of edges (at least n-1, up to the 150-edge program limit). Every generation randomly chooses directed or undirected mode, scatters vertices across the canvas, selects distinct random source and target vertices, and assigns weights from 1 to 20. A randomized path is created between the endpoints first, guaranteeing that Dijkstra has a route to calculate. Graph size, layout, connections, weights, direction, and endpoints can all change between runs.

The application explicitly enables the normal system mouse cursor at startup.


## Vertex and edge colors

Every new vertex receives a distinct color automatically, whether created
manually with a left-click or generated as part of a random graph. Edges use
a blend of their endpoint colors, and their weight markers use the same color
family. The source and target keep their special green and red fills. Imported
vertices also receive colors when displayed.


## Automatic graph recognition (Stage 2)

Stage 2 begins with image preprocessing and circular vertex candidate detection.
The recognition module reads an image with OpenCV, converts it to grayscale,
reduces noise, improves local contrast, and detects likely circular vertices using a more selective accumulator threshold to reduce partial-circle false positives.
Detected centers and radii are reported in the original image's pixel
coordinates. At this stage they are candidates only: this module does not
create or replace graph vertices.

### OpenCV dependency

On Ubuntu, install OpenCV's development package:

```bash
sudo apt update
sudo apt install -y libopencv-dev libtesseract-dev tesseract-ocr
```

On Windows, install an OpenCV development build and make sure CMake can locate
its package configuration (for example, by setting `OpenCV_DIR` to the
directory containing `OpenCVConfig.cmake`). OpenCV must be available before
configuring the project.

Then configure and build as usual:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

The CMake build now includes `graph_recognition_tests`, which checks circular
vertex detection, straight and broad curved edge detection, disconnected marks, and
invalid input handling.

### Recognition stages

Recognition is divided into independent passes:

1. **Vertices (V):** detect circular geometry only. Interior letters are
   allowed; standalone text, edge shafts, arrowheads, and weight labels are
   not interpreted as vertices.
2. **Edges (E):** find straight and curved connections between reviewed
   vertices. This stage determines topology only (which vertices connect).
3. **Direction:** inspect only existing edge corridors for arrowheads.
4. **Weights:** run optional numeric OCR and associate labels with existing
   edges. OCR cannot create vertices or connections. Without Tesseract,
   weights retain the default value of 1.

The separation is intentional: vertex detection does not run OCR or inspect
arrowheads, and edge topology does not depend on direction or weight recognition.
Each result remains reviewable before it is imported.

### Vertex and edge review workflow

After importing the reference image, press **V** to detect circular vertex
candidates. Review the orange markers: click a marker to remove a false
detection, click elsewhere on the image to add a missing vertex, then press
**Enter** to replace the current graph with the reviewed vertices. Press
**Esc** to cancel without changing the graph.

Once vertices have been imported, press **E** to detect possible straight or
curved connections between them. Orange lines are proposed edges; each label
shows the suggested direction and weight. A question mark means the weight
could not be read confidently. Click a proposed line to remove a false
detection. Press **Enter** to import the remaining suggestions, or **Esc** to
cancel. Detected directions and readable weights are applied to imported edges.

Edge recognition first uses Canny edge detection and the probabilistic Hough
line transform for straight segments. A full-path support check then verifies
that a proposed straight connection has enough continuous edge evidence
between both vertex boundaries; short unrelated segments are rejected. A
second pass uses a distance transform to compare quadratic Bezier paths against
the detected edge pixels. This supports common arch-like curves in either
direction while requiring stronger coverage to reduce accidental connections.
Straight and curved detections share the same candidate format, so imported
graph edges retain the application's normal graph representation. Filled
arrowheads are detected by checking for a widening triangular shape along the
visible edge while ignoring marks too close to vertex outlines. If Tesseract is available, the importer OCRs sparse numeric text across the
image instead of assuming that a weight is placed at the midpoint of an edge.
Detected circular regions are masked before OCR, so numbers inside outlined or
filled circles are treated as vertex labels rather than edge weights. Each
remaining numeric label is assigned to the closest plausible edge corridor,
which supports weights placed above, below, or beside an edge. Only numeric
results with adequate OCR confidence are accepted; uncertain or unavailable
readings keep the safe default weight of 1.

