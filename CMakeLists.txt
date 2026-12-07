# KGB Archiver 2 - Modernized: top level CMake project. Only the Linux command line program "kgb" is built with CMake
# (the Windows version is built with the Visual Studio solution in src/). See linux/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)
project(kgb VERSION 2.2.1 LANGUAGES C CXX)
add_subdirectory(linux)
