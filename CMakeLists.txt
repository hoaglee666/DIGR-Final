cmake_minimum_required(VERSION 3.16)

project(DijkstraVisualization LANGUAGES C CXX)

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Download raylib 5.0 automatically
include(FetchContent)

# Raylib 5.0 uses older CMake policy compatibility declarations.
# Keep its build compatible with newer CMake releases.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.0
    GIT_SHALLOW TRUE
    GIT_PROGRESS TRUE
)

FetchContent_MakeAvailable(raylib)


# Application source files
add_executable(dijkstra
    source/main.cpp
    source/graph.cpp
    source/graph_io.cpp
    source/editor.cpp
    source/renderer.cpp
    source/dijkstra.cpp
    source/playback.cpp
)

# Include our own header files
target_include_directories(dijkstra PRIVATE source)

# Link raylib.
target_link_libraries(dijkstra PRIVATE raylib)

if(WIN32)
    target_link_libraries(dijkstra PRIVATE comdlg32)
endif()

# Automated tests for the Dijkstra engine (no window is opened).
include(CTest)

if(BUILD_TESTING)
    add_executable(dijkstra_tests
        tests/dijkstra_tests.cpp
        source/graph.cpp
        source/graph_io.cpp
        source/dijkstra.cpp
    )

    target_include_directories(dijkstra_tests PRIVATE source)
    target_link_libraries(dijkstra_tests PRIVATE raylib)

    add_test(NAME dijkstra_engine_tests COMMAND dijkstra_tests)
endif()

# Note: Experimental bonus image-reference and OpenCV/Tesseract graph-recognition
# prototypes (source/image_reference.*, source/graph_recognition.*) are kept out
# of the core build and documented under Future Work in the project report.
