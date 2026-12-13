# KGB Archiver 2 - Modernized: top level CMake project. Only the Linux programs (the command line "kgb" and the Qt GUI "kgb-archiver") are built with CMake
# (the Windows version is built with the Visual Studio solution in src/). See linux/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
project(kgb VERSION 2.3.0 LANGUAGES C CXX)
enable_testing()
add_subdirectory(linux)
