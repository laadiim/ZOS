cmake_minimum_required(VERSION 3.16)

project(ZOS
    VERSION 1.0
    DESCRIPTION "INode-based filesystem (ZOS semestralka)"
    LANGUAGES CXX
)

# =========================
# C++ standard
# =========================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# =========================
# Sources
# =========================
set(SOURCES
    src/Bitmap.cpp
    src/DataBlock.cpp
    src/DirectoryHandler.cpp
    src/FileHandler.cpp
    src/FileIO.cpp
    src/Filesystem.cpp
    src/FilesystemInterface.cpp
    src/INode.cpp
    src/Shell.cpp
    src/Superblock.cpp
    main.cpp
)

# =========================
# Executable
# =========================
add_executable(zos ${SOURCES})

# =========================
# Include directories
# =========================
target_include_directories(zos
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/helperStructs
)

# =========================
# Warnings (recommended)
# =========================
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(zos PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
elseif (MSVC)
    target_compile_options(zos PRIVATE
        /W4
    )
endif()

# =========================
# Filesystem library (needed on some older GCC)
# =========================
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_libraries(zos stdc++fs)
endif()
