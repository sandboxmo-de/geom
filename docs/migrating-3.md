# Moving from geom 2 to geom 3

geom 2 was four things in one library. In 3.0.0 they're three libraries, each with its own prefix:

| Library | What's in it | Prefix | Target |
| --- | --- | --- | --- |
| geom | types, vectors, matrices, quaternions, shapes, queries, sweeps, the grid | `geom_`, `GEOM_`, `Geom` | `geom::geom` |
| samebits | the float functions, `fx` and `f64` | `sb_`, `SB_` | `samebits::samebits` |
| goalmath | the gamefloat module | `gm_`, `GM_`, `Gm` | `goalmath::goalmath` |

Every function returns the same bits as in 2.1.0, every struct has the same layout, and the
revision numbers for the moved functions keep their values. The names, headers and build options
are what changes.

## What to do

goalmath isn't published yet. A project that uses gamefloat and doesn't have it can stay on geom 2.1.

1. Put samebits beside geom, and goalmath too if you used gamefloat. A project that links geom only
   for the moved functions can link samebits or goalmath and drop geom.
2. Run `python3 -I scripts/migrate3.py --dry-run FOLDER` from geom, and then without `--dry-run`. It
   renames everything in the tables below in C and C++ files, and adds the
   `samebits/samebits.h` include where a file calls the float functions. It leaves folders named
   `local`, `.git`, `_deps` and `build*` alone.
3. Change the build files by hand. The script lists the lines that need it, along with anything in
   the C files it couldn't settle.
   geom adds samebits itself when no `samebits` target exists yet, so CMake then builds `libsamebits.a`
   in geom's part of the build folder. A script that links that file by its path has to follow it.

| If your code uses | It needs |
| --- | --- |
| only vectors, matrices, shapes, sweeps or the grid | samebits beside geom, and nothing else |
| `geom_sinf`, `geom_exp2f` and the like | the renames, and `samebits/samebits.h`, which `geom/geom.h` doesn't include. Linking geom is enough |
| `geom_fx_*` or `geom_f64_*` | the renames. Link samebits; geom isn't needed for these |
| `src/f64/*.c` compiled directly | the same files in samebits, with samebits's `include` folder on the include path |
| gamefloat | the renames. Link goalmath, and take out the `GEOM_GAMEFLOAT` option and any check for it |

## Headers

| geom 2 | Now |
| --- | --- |
| `geom/geom.h` | `geom/geom.h`, without the trigonometry and exponential |
| `geom/types.h`, `vec.h`, `mat4.h`, `quat.h`, `shapes.h`, `query.h`, `sweep.h`, `grid.h` | the same |
| `geom/trig.h`, `geom/exp.h` | `samebits/samebits.h` |
| `geom/fx/fx.h` | `samebits/fx.h` |
| `geom/f64/f64.h` | `samebits/f64.h` |
| `geom/gamefloat/gamefloat.h` | `goalmath/goalmath.h` |
| `geom/gamefloat/types.h`, `float.h`, `vec.h`, `mat.h`, `quat.h`, `trig.h`, `units.h` | `goalmath/` and the same name |

`geom/gamefloat/types.h` included `geom/types.h`, and `goalmath/types.h` doesn't. A file that got
`GeomVec3` or `GEOM_STATIC_ASSERT` that way has to include `geom/types.h` itself. If the assert was
all it used from geom, goalmath has `GM_STATIC_ASSERT`.

## Names

| geom 2 | Now |
| --- | --- |
| `GEOM_PI` | `SB_PI` |
| `GEOM_TAU` | `SB_TAU` |
| `GEOM_HALF_PI` | `SB_HALF_PI` |
| `geom_sinf` | `sb_sinf` |
| `geom_cosf` | `sb_cosf` |
| `geom_sincosf` | `sb_sincosf` |
| `geom_tanf` | `sb_tanf` |
| `geom_atanf` | `sb_atanf` |
| `geom_atan2f` | `sb_atan2f` |
| `geom_asinf` | `sb_asinf` |
| `geom_acosf` | `sb_acosf` |
| `geom_exp2f` | `sb_exp2f` |
| `GEOM_FX_REVISION` | `SB_FX_REVISION` |
| `GEOM_FX_TURN` | `SB_FX_TURN` |
| `GEOM_FX_QUARTER` | `SB_FX_QUARTER` |
| `GEOM_FX_ONE` | `SB_FX_ONE` |
| `GEOM_FX_EXP2_MIN` | `SB_FX_EXP2_MIN` |
| `GEOM_FX_EXP2_MAX` | `SB_FX_EXP2_MAX` |
| `geom_fx_sin` | `sb_fx_sin` |
| `geom_fx_cos` | `sb_fx_cos` |
| `geom_fx_sincos` | `sb_fx_sincos` |
| `geom_fx_exp2` | `sb_fx_exp2` |
| `GEOM_F64_NAN_BITS` | `SB_F64_NAN_BITS` |
| `GEOM_F64_REVISION` | `SB_F64_REVISION` |
| `geom_f64_sin` | `sb_f64_sin` |
| `geom_f64_cos` | `sb_f64_cos` |
| `geom_f64_sincos` | `sb_f64_sincos` |
| `geom_f64_tan` | `sb_f64_tan` |
| `geom_f64_asin` | `sb_f64_asin` |
| `geom_f64_acos` | `sb_f64_acos` |
| `geom_f64_atan` | `sb_f64_atan` |
| `geom_f64_atan2` | `sb_f64_atan2` |
| `geom_f64_exp` | `sb_f64_exp` |
| `geom_f64_exp2` | `sb_f64_exp2` |
| `geom_f64_log` | `sb_f64_log` |
| `geom_f64_log2` | `sb_f64_log2` |
| `geom_f64_pow` | `sb_f64_pow` |
| `GeomGfVec4` | `GmVec4` |
| `GeomGfQuat` | `GmQuat` |
| `GeomGfMat4` | `GmMat4` |
| `GeomGfTransformQ` | `GmTransformQ` |
| `GEOM_GF_ALIGN` | `GM_ALIGN` |
| `GEOM_GF_FLOAT_MAX_BITS` | `GM_FLOAT_MAX_BITS` |
| `geom_gf_checked_div` | `gm_checked_div` |
| `geom_gf_to_int` | `gm_to_int` |
| `geom_gf_to_float` | `gm_to_float` |
| `geom_gf_negate` | `gm_negate` |
| `geom_gf_nan_x86` | `gm_nan_x86` |
| `geom_gf_max2` | `gm_max2` |
| `geom_gf_min2` | `gm_min2` |
| `geom_gf_abs_cmp` | `gm_abs_cmp` |
| `geom_gf_sqrt_abs` | `gm_sqrt_abs` |
| `geom_gf_seek` | `gm_seek` |
| `geom_gf_lerp` | `gm_lerp` |
| `geom_gf_lerp_clamp` | `gm_lerp_clamp` |
| `geom_gf_lerp_scale` | `gm_lerp_scale` |
| `geom_gf_itof_nonzero` | `gm_itof_nonzero` |
| `geom_gf_bits_to_float` | `gm_bits_to_float` |
| `geom_gf_float_bits` | `gm_float_bits` |
| `geom_gf_rsqrt_plain` | `gm_rsqrt_plain` |
| `geom_gf_rsqrt_or_zero` | `gm_rsqrt_or_zero` |
| `geom_gf_isnan` | `gm_isnan` |
| `geom_gf_v_zero` | `gm_v_zero` |
| `geom_gf_v_reset` | `gm_v_reset` |
| `geom_gf_v_length` | `gm_v_length` |
| `geom_gf_v_distance` | `gm_v_distance` |
| `geom_gf_v_xz_distance` | `gm_v_xz_distance` |
| `geom_gf_v_dot` | `gm_v_dot` |
| `geom_gf_v_add` | `gm_v_add` |
| `geom_gf_v_sub` | `gm_v_sub` |
| `geom_gf_v_mul` | `gm_v_mul` |
| `geom_gf_v_scale` | `gm_v_scale` |
| `geom_gf_v_div_scalar` | `gm_v_div_scalar` |
| `geom_gf_v_add_scaled` | `gm_v_add_scaled` |
| `geom_gf_v_integrate` | `gm_v_integrate` |
| `geom_gf_v_sub_scaled` | `gm_v_sub_scaled` |
| `geom_gf_v_negate` | `gm_v_negate` |
| `geom_gf_v_normalize` | `gm_v_normalize` |
| `geom_gf_v_normalize_len` | `gm_v_normalize_len` |
| `geom_gf_v_normalize_copy` | `gm_v_normalize_copy` |
| `geom_gf_v_xz_normalize` | `gm_v_xz_normalize` |
| `geom_gf_v_cross` | `gm_v_cross` |
| `geom_gf_v_cross3` | `gm_v_cross3` |
| `geom_gf_v_flatten` | `gm_v_flatten` |
| `geom_gf_v_reflect_flat` | `gm_v_reflect_flat` |
| `geom_gf_v_seek` | `gm_v_seek` |
| `geom_gf_v_seek_smooth` | `gm_v_seek_smooth` |
| `geom_gf_v_lerp` | `gm_v_lerp` |
| `geom_gf_v_lerp_clamp` | `gm_v_lerp_clamp` |
| `geom_gf_v_rows_combine` | `gm_v_rows_combine` |
| `geom_gf_v_transform` | `gm_v_transform` |
| `geom_gf_ray_plane` | `gm_ray_plane` |
| `geom_gf_m_identity` | `gm_m_identity` |
| `geom_gf_m_transpose` | `gm_m_transpose` |
| `geom_gf_m_mul` | `gm_m_mul` |
| `geom_gf_quat_rows` | `gm_quat_rows` |
| `geom_gf_m_from_quat` | `gm_m_from_quat` |
| `geom_gf_m_from_tq` | `gm_m_from_tq` |
| `geom_gf_q_axis_x` | `gm_q_axis_x` |
| `geom_gf_q_axis_y` | `gm_q_axis_y` |
| `geom_gf_q_axis_z` | `gm_q_axis_z` |
| `geom_gf_m_axis_sin_cos` | `gm_m_axis_sin_cos` |
| `geom_gf_m_axis_angle` | `gm_m_axis_angle` |
| `geom_gf_m_rotate_x` | `gm_m_rotate_x` |
| `geom_gf_m_align` | `gm_m_align` |
| `geom_gf_m_align_max` | `gm_m_align_max` |
| `geom_gf_m_align_max_partial` | `gm_m_align_max_partial` |
| `geom_gf_m_align_partial_linear` | `gm_m_align_partial_linear` |
| `geom_gf_m_align_smooth` | `gm_m_align_smooth` |
| `geom_gf_m_basis_fwd_down` | `gm_m_basis_fwd_down` |
| `geom_gf_m_basis_fwd_down_flat` | `gm_m_basis_fwd_down_flat` |
| `geom_gf_m_basis_fwd_up_flat` | `gm_m_basis_fwd_up_flat` |
| `geom_gf_m_get_trans` | `gm_m_get_trans` |
| `geom_gf_m_get_scale` | `gm_m_get_scale` |
| `geom_gf_m_set_scale` | `gm_m_set_scale` |
| `geom_gf_m_get_quat` | `gm_m_get_quat` |
| `geom_gf_m_set_quat` | `gm_m_set_quat` |
| `geom_gf_v_warp_to_surface` | `gm_v_warp_to_surface` |
| `geom_gf_q_identity` | `gm_q_identity` |
| `geom_gf_q_negate` | `gm_q_negate` |
| `geom_gf_q_conjugate` | `gm_q_conjugate` |
| `geom_gf_q_scale` | `gm_q_scale` |
| `geom_gf_q_dot` | `gm_q_dot` |
| `geom_gf_q_mul` | `gm_q_mul` |
| `geom_gf_q_normalize` | `gm_q_normalize` |
| `geom_gf_q_from_matrix` | `gm_q_from_matrix` |
| `geom_gf_q_slerp` | `gm_q_slerp` |
| `geom_gf_q_nlerp` | `gm_q_nlerp` |
| `geom_gf_q_from_axis_angle` | `gm_q_from_axis_angle` |
| `geom_gf_q_rotate_local_y` | `gm_q_rotate_local_y` |
| `geom_gf_q_rotate_y` | `gm_q_rotate_y` |
| `geom_gf_q_rotate_about_row` | `gm_q_rotate_about_row` |
| `geom_gf_q_rotate_x` | `gm_q_rotate_x` |
| `geom_gf_q_from_two_vectors` | `gm_q_from_two_vectors` |
| `geom_gf_q_basis_fwd_up_flat` | `gm_q_basis_fwd_up_flat` |
| `geom_gf_q_yaw` | `gm_q_yaw` |
| `geom_gf_q_turn_toward` | `gm_q_turn_toward` |
| `geom_gf_v_rotate_by_quat` | `gm_v_rotate_by_quat` |
| `geom_gf_v_angle_between` | `gm_v_angle_between` |
| `geom_gf_v_slerp_dir` | `gm_v_slerp_dir` |
| `geom_gf_ang_wrap` | `gm_ang_wrap` |
| `geom_gf_ang_diff` | `gm_ang_diff` |
| `geom_gf_ang_sub` | `gm_ang_sub` |
| `geom_gf_ang_seek` | `gm_ang_seek` |
| `geom_gf_tsin` | `gm_tsin` |
| `geom_gf_tcos` | `gm_tcos` |
| `geom_gf_ttan` | `gm_ttan` |
| `geom_gf_tsincos` | `gm_tsincos` |
| `geom_gf_sin_poly` | `gm_sin_poly` |
| `geom_gf_v_sin_rad` | `gm_v_sin_rad` |
| `geom_gf_tatan_oct` | `gm_tatan_oct` |
| `geom_gf_tatan2` | `gm_tatan2` |
| `geom_gf_tasin` | `gm_tasin` |
| `geom_gf_tacos` | `gm_tacos` |
| `geom_gf_atan_rad_series` | `gm_atan_rad_series` |
| `geom_gf_v_yaw` | `gm_v_yaw` |
| `geom_gf_v_pitch` | `gm_v_pitch` |
| `geom_gf_v_rotate_y` | `gm_v_rotate_y` |
| `GeomGfRngHostFn` | `GmRngHostFn` |
| `GeomGfRngReplayFn` | `GmRngReplayFn` |
| `GeomGfRng` | `GmRng` |
| `GeomGfOsc` | `GmOsc` |
| `GEOM_GF_UNITS_PER_METER` | `GM_UNITS_PER_METER` |
| `GEOM_GF_UNITS_PER_TURN` | `GM_UNITS_PER_TURN` |
| `GEOM_GF_TICKS_PER_SECOND` | `GM_TICKS_PER_SECOND` |
| `GEOM_GF_FRAMES_PER_SECOND` | `GM_FRAMES_PER_SECOND` |
| `GEOM_GF_TICKS_PER_FRAME` | `GM_TICKS_PER_FRAME` |
| `geom_gf_meters` | `gm_meters` |
| `geom_gf_to_meters` | `gm_to_meters` |
| `geom_gf_rad_to_turn` | `gm_rad_to_turn` |
| `geom_gf_turn_to_rad` | `gm_turn_to_rad` |
| `geom_gf_rng_seed` | `gm_rng_seed` |
| `geom_gf_rng_next` | `gm_rng_next` |
| `geom_gf_rng_range` | `gm_rng_range` |
| `geom_gf_osc_active` | `gm_osc_active` |
| `geom_gf_osc_clear` | `gm_osc_clear` |
| `geom_gf_osc_sample` | `gm_osc_sample` |
| `geom_gf_osc_update` | `gm_osc_update` |
| `geom_gf_osc_stop_soon` | `gm_osc_stop_soon` |
| `geom_gf_osc_start` | `gm_osc_start` |

These stay as they are: `GEOM_VERSION` and the rest of the version macros, `geom_version`,
`GEOM_STATIC_ASSERT`, and everything that begins with `geom_v3`, `geom_v4`, `geom_mat4_`,
`geom_quat`, `geom_aabb`, `geom_sphere`, `geom_plane_`, `geom_tri`, `geom_ray`, `geom_segment`,
`geom_closest_point_tri`, `geom_sweep_` or `geom_grid_`, with their types and constants.

`GEOM_F32_REVISION` stays too, at 1, but covers only the functions still in geom. A program that
compares it should compare `SB_F32_REVISION` as well. The numbers in a replay or a handshake made
with geom 2 still mean the same results: 1 for the float functions of both libraries, 1 for fx and
2 for f64.

## Build options and targets

| geom 2 | Now |
| --- | --- |
| target `geom`, `geom::geom` | the same; links samebits, so its headers and flags come along |
| option `GEOM_FX`, macro `GEOM_FX=1` | `SB_FX`, on by default |
| option `GEOM_F64`, macro `GEOM_F64=1` | `SB_F64`, on by default |
| option `GEOM_GAMEFLOAT`, macro `GEOM_GAMEFLOAT=1` | none: link goalmath |
| option `GEOM_BUILD_TESTS` | the same, and `SB_BUILD_TESTS` and `GM_BUILD_TESTS` for the others |
| path `GEOM_GF_VECTORS` | `GM_VECTORS`, in goalmath |
| path `GEOM_SANDBOX_INCLUDE` | the same |
| | path `SAMEBITS_DIR`: where geom finds samebits, `samebits` beside geom's folder unless set |

A project that adds samebits itself should do it before geom, which then uses that target:

```cmake
add_subdirectory(lib/samebits)
add_subdirectory(lib/geom)
target_link_libraries(app PRIVATE geom::geom)
```

## Files

| geom 2 | Now |
| --- | --- |
| `src/trig.c`, `src/exp.c`, `src/fx/`, `src/f64/` | the same paths in samebits |
| `src/gamefloat/gf_*.c` | `src/gm_*.c` in goalmath |
| `docs/f64.md`, `scripts/gen_*.py`, `scripts/f64_search.c` | the same paths in samebits |
| `test/f64/`, `test/fx/`, `test/test_trig.c`, `test/test_exp.c` | the same paths in samebits |
| `test/gamefloat/` | `test/` in goalmath |
