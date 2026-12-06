cmake_minimum_required(VERSION 3.16)
project(campus-nav LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(campus-nav main.cpp
    src/data.cpp
    src/draw.cpp
    src/navigation.cpp
    src/sunset.cpp
    src/window.cpp
)
set_target_properties(campus-nav PROPERTIES
C_STANDARD 11
C_STANDARD_REQUIRED YES
C_EXTENSIONS NO
CXX_STANDARD 20
CXX_STANDARD_REQUIRED YES
CXX_EXTENSIONS NO
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED
    IMPORTED_TARGET gtkmm-4.0)
target_link_libraries(campus-nav PRIVATE PkgConfig::GTKMM)

find_package(yaml-cpp REQUIRED)
target_link_libraries(campus-nav PRIVATE
    yaml-cpp::yaml-cpp
)

target_compile_options(campus-nav PRIVATE
"$<$<COMPILE_LANG_AND_ID:C,GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>"
"$<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>"
)
