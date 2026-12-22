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
  src/trig.c
  src/exp.c
  src/shapes.c
  src/query.c
  src/sweep.c
  src/grid.c
  src/version.c)

# gamefloat: a second set of float rules that reproduce a particular engine's arithmetic bit for
# bit (include/geom/gamefloat/gamefloat.h). Off by default; with it off, nothing in the build
# changes.
option(GEOM_GAMEFLOAT "Build the optional gamefloat module" OFF)
if(GEOM_GAMEFLOAT)
  list(APPEND GEOM_SOURCES
    src/gamefloat/gf_float.c
    src/gamefloat/gf_vec.c
    src/gamefloat/gf_mat.c
    src/gamefloat/gf_quat.c
    src/gamefloat/gf_trig.c
    src/gamefloat/gf_units.c)
endif()

# fx: sine, cosine and 2^x in 16.16 fixed point, integer arithmetic only (include/geom/fx/fx.h),
# for builds with no floating point. On by default: it's about 2.5 KB of tables and code with no
# libm and no platform differences, and from a static library it's only linked into programs that
# call it. With it off, nothing in the build changes.
option(GEOM_FX "Build the fx module (16.16 fixed-point sine, cosine and 2^x)" ON)
if(GEOM_FX)
  list(APPEND GEOM_SOURCES src/fx/fx.c)
endif()

# f64: sin, cos, tan, their inverses, exp, exp2, log, log2 and pow in double precision, for any
# double (include/geom/f64/f64.h). On by default for fx's reasons: it's tied to no engine or
# player, it has no platform differences to opt into, and from a static library it's only linked
# into programs that call it. With it off, nothing in the build changes.
option(GEOM_F64 "Build the f64 module (double-precision elementary functions)" ON)
if(GEOM_F64)
  list(APPEND GEOM_SOURCES
    src/f64/f64_trig.c
    src/f64/f64_atan.c
    src/f64/f64_exp.c)
endif()

# GCC may merge byte reads into a wider load at an odd address; Broadway traps on a float load
# there and Dolphin doesn't.
if(NINTENDO_WII)
  add_compile_options(-mstrict-align)
endif()

add_library(geom STATIC ${GEOM_SOURCES})
target_include_directories(geom PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(geom PUBLIC ${GEOM_FP_FLAGS})
# A faster square root for the Wii with sqrtf's exact results (src/root.h). Off until root_check has passed on a console:
# in Dolphin it has.
option(GEOM_WII_ROOT "Wii: work out square roots from the processor's estimate" OFF)
if(GEOM_WII_ROOT)
  target_compile_definitions(geom PRIVATE GEOM_WII_ROOT=1)
endif()
if(GEOM_GAMEFLOAT)
  target_compile_definitions(geom PUBLIC GEOM_GAMEFLOAT=1)
endif()
if(GEOM_FX)
  target_compile_definitions(geom PUBLIC GEOM_FX=1)
endif()
if(GEOM_F64)
  target_compile_definitions(geom PUBLIC GEOM_F64=1)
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
