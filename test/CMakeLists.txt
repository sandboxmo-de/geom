# geom's tests. On the host they run under ctest. For the Wii (devkitPro's Wii.cmake) only the
# determinism digest (with its fx, f64 and dtab sections when those are on) and the grid timing are
# built, as DOLs, plus the gamefloat vectors when GEOM_GAMEFLOAT is on; scripts/run_wii.sh
# runs them in Dolphin.

if(NINTENDO_WII)
  add_executable(geom_determinism_wii wii/wii_main.c determinism.c)
  target_link_libraries(geom_determinism_wii PRIVATE geom)
  ogc_create_dol(geom_determinism_wii)
  add_executable(geom_bench_grid_wii wii/bench_main.c bench_grid.c)
  target_link_libraries(geom_bench_grid_wii PRIVATE geom fat wiiuse bte ogc m)
  ogc_create_dol(geom_bench_grid_wii)
  if(GEOM_GAMEFLOAT)
    add_executable(geom_gamefloat_wii gamefloat/wii_gf_main.c gamefloat/gf_vectors.c)
    target_link_libraries(geom_gamefloat_wii PRIVATE geom fat ogc m)
    ogc_create_dol(geom_gamefloat_wii)
  endif()
  return()
endif()


function(geom_test name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE geom)
  set_target_properties(${name} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

geom_test(test_vec_mat_quat test_vec_mat_quat.c)
geom_test(test_trig test_trig.c)
geom_test(test_exp test_exp.c)
geom_test(test_query_sweep test_query_sweep.c)
geom_test(test_grid test_grid.c)
geom_test(test_determinism test_determinism.c determinism.c)
geom_test(test_version test_version.c)
# the full error sweep takes a few seconds; give slow emulated runs room
set_tests_properties(test_trig test_exp test_determinism PROPERTIES TIMEOUT 1200)

# gamefloat (GEOM_GAMEFLOAT=ON): unit checks, and the clean-room spec's vector files when the
# folder is there.
if(GEOM_GAMEFLOAT)
  geom_test(test_gamefloat gamefloat/test_gamefloat.c)
  set(GEOM_GF_VECTORS "${PROJECT_SOURCE_DIR}/../cleanroom-spec/vectors"
      CACHE PATH "The clean-room spec's vectors folder, for test_gf_vectors")
  if(EXISTS "${GEOM_GF_VECTORS}/a1/fdiv.bin")
    add_executable(test_gf_vectors gamefloat/test_gf_vectors.c gamefloat/gf_vectors.c)
    target_link_libraries(test_gf_vectors PRIVATE geom)
    set_target_properties(test_gf_vectors PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    if(EMSCRIPTEN)
      # node reads the vector files straight from the host's file system
      target_link_options(test_gf_vectors PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1)
    endif()
    add_test(NAME test_gf_vectors COMMAND test_gf_vectors "${GEOM_GF_VECTORS}")
    set_tests_properties(test_gf_vectors PROPERTIES TIMEOUT 1200)
  else()
    message(STATUS "geom: no vectors at ${GEOM_GF_VECTORS}; test_gf_vectors not built")
  endif()
endif()

# dtab (GEOM_DTAB=ON): the pins, the generator's values, the functions, where the _or_libm
# functions take each value from, and the libm option's differences when that's on.
if(GEOM_DTAB)
  geom_test(test_dtab dtab/test_dtab.c)
endif()

# fx (GEOM_FX=ON, the default): every input against the correctly rounded digests, and the
# properties the header promises.
if(GEOM_FX)
  geom_test(test_fx fx/test_fx.c)
endif()

# f64 (GEOM_F64=ON, the default): the generator's cases to the bit, the special values, the exact
# results and the symmetries.
if(GEOM_F64)
  geom_test(test_f64 f64/test_f64.c)
  # the timing against the C library, built but not one of the tests
  add_executable(bench_f64 f64/bench_f64.c)
  target_link_libraries(bench_f64 PRIVATE geom)
  set_target_properties(bench_f64 PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
  # f64 against the dtab tables, which are correctly rounded
  if(GEOM_DTAB)
    geom_test(test_f64_dtab f64/test_f64_dtab.c)
  endif()
endif()

# The grid timing; built with the tests but not one of them. Run it by hand.
add_executable(bench_grid bench_grid_main.c bench_grid.c)
target_link_libraries(bench_grid PRIVATE geom)
set_target_properties(bench_grid PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)

# The layout check needs the framework's headers. Nothing of the framework is built or linked.
set(GEOM_SANDBOX_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/../../../os/sandbox/include"
    CACHE PATH "The Sandbox framework's include folder, for test_layout")
if(EXISTS "${GEOM_SANDBOX_INCLUDE}/sbx/base.h")
  geom_test(test_layout test_layout.c)
  target_include_directories(test_layout PRIVATE "${GEOM_SANDBOX_INCLUDE}")
else()
  message(STATUS "geom: no framework headers at ${GEOM_SANDBOX_INCLUDE}; test_layout not built")
endif()

# C++: every source compiled as C++ into its own library, and a C++ program against it.
include(CheckLanguage)
check_language(CXX)
if(CMAKE_CXX_COMPILER)
  enable_language(CXX)
  set(cxx_sources "")
  foreach(src ${GEOM_SOURCES})
    get_filename_component(stem ${src} NAME_WE)
    set(wrapper "${CMAKE_CURRENT_BINARY_DIR}/cxx/${stem}.cpp")
    file(WRITE "${wrapper}.tmp" "#include \"${PROJECT_SOURCE_DIR}/${src}\"\n")
    configure_file("${wrapper}.tmp" "${wrapper}" COPYONLY)
    list(APPEND cxx_sources "${wrapper}")
  endforeach()
  add_library(geom_cxx STATIC ${cxx_sources})
  target_include_directories(geom_cxx PUBLIC ${PROJECT_SOURCE_DIR}/include PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_compile_options(geom_cxx PUBLIC ${GEOM_FP_FLAGS})
  if(GEOM_FX)
    target_compile_definitions(geom_cxx PUBLIC GEOM_FX=1)
  endif()
  if(GEOM_F64)
    target_compile_definitions(geom_cxx PUBLIC GEOM_F64=1)
  endif()
  if(GEOM_DTAB)
    target_compile_definitions(geom_cxx PUBLIC GEOM_DTAB=1)
    if(GEOM_DTAB_LIBM)
      target_compile_definitions(geom_cxx PUBLIC GEOM_DTAB_LIBM=1)
    endif()
    if(GEOM_DTAB_EXTENDED)
      target_compile_definitions(geom_cxx PUBLIC GEOM_DTAB_EXTENDED=1)
    endif()
  endif()
  set_target_properties(geom_cxx PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  if(NOT MSVC)
    target_compile_options(geom_cxx PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  if(GEOM_LIBM)
    target_link_libraries(geom_cxx PUBLIC ${GEOM_LIBM})
  endif()
  add_executable(test_cxx test_cxx.cpp)
  target_link_libraries(test_cxx PRIVATE geom_cxx)
  set_target_properties(test_cxx PROPERTIES CXX_STANDARD 11)
  add_test(NAME test_cxx COMMAND test_cxx)
else()
  message(STATUS "geom: no C++ compiler; test_cxx not built")
endif()
