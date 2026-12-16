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
)

FetchContent_MakeAvailable(raylib)


# Tesseract is optional. When its development package is present, image import
# can OCR printed numeric edge labels; otherwise weights safely default to 1.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(TESSERACT QUIET IMPORTED_TARGET tesseract)
endif()

if(TESSERACT_FOUND)
    message(STATUS "Tesseract OCR found: printed edge-weight recognition enabled")
else()
    message(WARNING
        "Tesseract OCR development files were not found. "
        "Printed edge weights will default to 1. "
        "On Ubuntu install libtesseract-dev and tesseract-ocr, then reconfigure.")
endif()

# Application source files
add_executable(dijkstra
    source/main.cpp
    source/graph.cpp
    source/graph_io.cpp
    source/editor.cpp
    source/renderer.cpp
    source/image_reference.cpp
    source/graph_recognition.cpp
    source/dijkstra.cpp
    source/playback.cpp
)

# Include our own header files
target_include_directories(dijkstra PRIVATE source)

# OpenCV is used for image preprocessing and automatic vertex candidate detection.
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs)

# Link raylib and OpenCV.
target_include_directories(dijkstra PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(dijkstra PRIVATE raylib ${OpenCV_LIBS})

if(TESSERACT_FOUND)
    target_compile_definitions(dijkstra PRIVATE DIGR_HAS_TESSERACT=1)
    target_link_libraries(dijkstra PRIVATE PkgConfig::TESSERACT)
endif()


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

    add_executable(image_reference_tests
        tests/image_reference_tests.cpp
        source/image_reference.cpp
    )

    target_include_directories(image_reference_tests PRIVATE source)
    target_link_libraries(image_reference_tests PRIVATE raylib)

    add_test(NAME image_reference_tests COMMAND image_reference_tests)

    add_executable(graph_recognition_tests
        tests/graph_recognition_tests.cpp
        source/graph_recognition.cpp
    )
    target_include_directories(graph_recognition_tests PRIVATE source ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(graph_recognition_tests PRIVATE raylib ${OpenCV_LIBS})

    if(TESSERACT_FOUND)
        target_compile_definitions(graph_recognition_tests PRIVATE DIGR_HAS_TESSERACT=1)
        target_link_libraries(graph_recognition_tests PRIVATE PkgConfig::TESSERACT)
    endif()

    add_test(NAME graph_recognition_tests COMMAND graph_recognition_tests)
endif()
