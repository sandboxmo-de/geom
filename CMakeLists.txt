cmake_minimum_required(VERSION 3.16)
# the version is GEOM_VERSION in include/geom/geom.h
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/include/geom/geom.h" geom_version_line REGEX "^#define GEOM_VERSION \"")
string(REGEX REPLACE "^#define GEOM_VERSION \"([0-9.]+)\".*" "\\1" geom_version "${geom_version_line}")
project(geom VERSION ${geom_version} LANGUAGES C)

# geom's results are only the same everywhere when no compiler fuses a multiply and an add
# (include/geom/geom.h). The flag is PUBLIC, so code that links geom gets it too: anything that
# inlines or reimplements geom's arithmetic then rounds the same way.
if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
  # MSVC contracts only under /fp:contract or /fp:fast, which /fp:precise leaves off
  set(GEOM_FP_FLAGS /fp:precise)
elseif(MSVC)
  set(GEOM_FP_FLAGS /clang:-ffp-contract=off)
else()
  set(GEOM_FP_FLAGS -ffp-contract=off)
endif()

set(GEOM_SOURCES
  src/vec.c
  src/mat4.c
  src/quat.c
  src/shapes.c
  src/query.c
  src/sweep.c
  src/grid.c
  src/mover.c
  src/slide.c
  src/kinds.c
  src/version.c)

# samebits has the trigonometry. A project that has already added it keeps its own; otherwise it
# comes from SAMEBITS_DIR.
if(NOT TARGET samebits)
  set(SAMEBITS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../samebits" CACHE PATH "A samebits checkout, which geom links")
  if(NOT EXISTS "${SAMEBITS_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "geom needs the samebits library, and there's none at ${SAMEBITS_DIR}. Put a samebits "
                        "checkout beside geom, set SAMEBITS_DIR to one, or add samebits to the project before geom.")
  endif()
  add_subdirectory("${SAMEBITS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/samebits")
endif()

# GCC may merge byte reads into a wider load at an odd address; Broadway traps on a float load
# there and Dolphin doesn't.
if(NINTENDO_WII)
  add_compile_options(-mstrict-align)
endif()

add_library(geom STATIC ${GEOM_SOURCES})
target_include_directories(geom PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(geom PUBLIC ${GEOM_FP_FLAGS})
target_link_libraries(geom PUBLIC samebits)
# A faster square root for the Wii with sqrtf's exact results (src/root.h). root_check has passed on a console and in Dolphin.
option(GEOM_WII_ROOT "Wii: work out square roots from the processor's estimate" ON)
if(GEOM_WII_ROOT)
  target_compile_definitions(geom PRIVATE GEOM_WII_ROOT=1)
endif()
set_target_properties(geom PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(NOT MSVC)
  target_compile_options(geom PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()
# sqrtf is the only libm function geom calls; some platforms keep it in libm
find_library(GEOM_LIBM m)
if(GEOM_LIBM)
  target_link_libraries(geom PUBLIC ${GEOM_LIBM})
endif()
add_library(geom::geom ALIAS geom)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(GEOM_TESTS_DEFAULT ON)
else()
  set(GEOM_TESTS_DEFAULT OFF)
endif()
option(GEOM_BUILD_TESTS "Build geom's tests" ${GEOM_TESTS_DEFAULT})

if(GEOM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
