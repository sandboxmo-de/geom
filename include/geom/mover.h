/* geom/mover.h: rigid objects that move during a step, such as lifts, doors and turntables.
 *
 * An object has a pose at the start of the step (`from`) and one at the end (`to`), each a
 * rotation and a translation that take its own space to world space. Its triangles stay in its
 * own space, so nothing has to be rebuilt when it moves. The bottom row of a pose is taken to be
 * 0 0 0 1.
 *
 * Records. As for geom_sweep_sphere_list, a triangle is any record that starts with three
 * GeomVec3, and what follows them is the caller's. The hit's tri says which record it was:
 *
 *   typedef struct LevelTri {
 *     GeomVec3 v[3];
 *     uint32_t surface;
 *     uint32_t object;
 *   } LevelTri;
 *
 *   GeomSweepHit hit;
 *   if (geom_sweep_sphere_mover(center, radius, move, &from, &to, tris, sizeof(LevelTri), NULL, count, &hit))
 *     step_on(tris[hit.tri].surface, tris[hit.tri].object);
 *
 * Unusable poses. Carrying works with any `from` that has an inverse, scale and shear
 * included. When it has none, or the answer isn't finite, a point or direction comes back
 * unchanged and a displacement is zero. The sweep takes only rotations and translations
 * (geom_mover_pose_is_rigid), because a sphere isn't a sphere in the space of a scaled object,
 * and finds no hit when either pose is anything else. Apply a scale to the triangles instead. */
#ifndef GEOM_MOVER_H
#define GEOM_MOVER_H

#include "geom/sweep.h"
#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 1 when the upper 3x3 of the pose is a rotation and all of it is finite. The columns' squared
 * lengths have to be within 0.001 of 1 and their dot products within 0.001 of 0, which leaves
 * room for rounding. A mirrored pose isn't a rotation. */
int geom_mover_pose_is_rigid(const GeomMat4* pose);

/* How far the point p, fixed to the object and at p when the step starts, moves during the step:
 * to * inverse(from) * p - p. Over the step's length in seconds that's the average velocity of
 * the ground at p. It's exactly zero when the poses are the same, and exactly the difference of
 * the translations when only those differ. */
GeomVec3 geom_mover_displacement(const GeomMat4* from, const GeomMat4* to, GeomVec3 p);
/* Where that point ends up: p plus the displacement. */
GeomVec3 geom_mover_carry_point(const GeomMat4* from, const GeomMat4* to, GeomVec3 p);
/* The same for a direction, such as the way a character on the object faces. The translations
 * don't matter, and the result isn't normalized. */
GeomVec3 geom_mover_carry_dir(const GeomMat4* from, const GeomMat4* to, GeomVec3 d);

/* geom_sweep_sphere_list against an object that moves from `from` to `to` while the sphere moves
 * by `move`, both over t = 0 to 1. center and move are in world space and the triangles in the
 * object's. A sphere with a zero move is hit when the object runs into it. The rules in
 * geom/sweep.h for starting inside, ties and degenerate triangles hold for the motion relative
 * to the object, so a sphere that touches the object and moves exactly along with it is a hit at
 * t = 0. A center, radius or move that isn't finite never hits.
 *
 * Accuracy. The sphere's center is taken into the object's space at both ends of the step and
 * swept along the straight line between the two. That's exact, apart from rounding, when the
 * object doesn't turn. When it turns, the real path in that space is curved. Take an object that
 * turns at a constant rate by A radians about an axis that itself moves in a straight line. With
 * D the greatest distance of the sphere's center from the axis during the step, and M the length
 * of the center's move relative to the axis, measured square to it, the line is never further
 * from the real path than
 *     A * A * D / 8 + A * M / 4
 * (an eighth of the largest second derivative of the path). A gap or an overlap of up to that
 * much can be missed or reported. For a sphere standing 5 m from the axis of an object that turns
 * 3 degrees in a step it's 1.7 mm. Split the step when that's too much. The ends of the step are exact.
 * The object is taken to turn the short way round, so it can't turn by more than half a circle.
 *
 * The hit. t, tri, feature and started_inside are geom_sweep_sphere_list's. point and normal are
 * in world space at time t, with the sphere at center + t * move and the object turned by the
 * fraction t of the way from `from` to `to`. The object is placed so that its nearest point is where
 * the sweep found it relative to the sphere, which differs from its real place by no more than the
 * distance above. So point + normal * radius is the sphere's center at time t, unless it
 * started inside. */
int geom_sweep_sphere_mover(GeomVec3 center, float radius, GeomVec3 move, const GeomMat4* from, const GeomMat4* to,
                            const void* tris, size_t stride, const uint32_t* list, uint32_t count,
                            GeomSweepHit* out);

#ifdef __cplusplus
}
#endif

#endif
