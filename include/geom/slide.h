/* geom/slide.h: moving a sphere-shaped character through a world, sliding along what it hits.
 *
 * geom_slide_sphere takes one step's move. It sweeps the sphere, stops it short of the first
 * thing it meets, turns what's left of the move along that surface and sweeps again. The world
 * is a callback, so it can be any mix of triangles, grids and moving objects:
 *
 *   static int world_sweep(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out) {
 *     const World* w = (const World*)user;
 *     GeomSweepHit h;
 *     int hit = geom_grid_sweep_sphere(&w->grid, center, radius, move, 0, out);
 *     if (geom_sweep_sphere_mover(center, radius, move, &w->door, &w->door, w->door_tris, sizeof(GeomTri), NULL,
 *                                 w->num_door_tris, &h) && (!hit || h.t < out->t)) {
 *       *out = h;
 *       out->tri += FIRST_DOOR_TRI;
 *       hit = 1;
 *     }
 *     return hit;
 *   }
 *
 * The callback answers as geom_sweep_sphere_list does: the earliest hit, and for a surface the
 * sphere already touches or overlaps, a hit at t = 0 unless the move leads away from it.
 *
 * Moving objects. A slide makes several sweeps from different places, and the callback isn't told
 * what part of the step each one covers. So give it each object at its pose at the end of the step, as
 * above. Before the slide, add geom_mover_displacement for the object the character stands on,
 * and find objects that run into it with geom_sweep_sphere_mover and a zero move.
 *
 * What it guarantees, apart from rounding, when the callback keeps to those rules:
 *   - The distance moved is never more than the length of the move, and the result never goes
 *     back against it: dot(moved, move) >= 0.
 *   - No surface ends up closer to the center than radius + skin, or than it was at the start if
 *     that was closer. So the sphere never goes through a surface, and one that starts out
 *     touching or overlapping gets no deeper. It isn't pushed out, but it drifts out to the
 *     usual distance as it slides, by at most 1/64 of the distance it slides.
 *   - A sphere pushed into a corner that can hold it comes to rest, and then the same call leaves
 *     its center exactly where it is. */
#ifndef GEOM_SLIDE_H
#define GEOM_SLIDE_H

#include "geom/sweep.h"
#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns 1 and fills in out when the sphere hits something on its way, else 0. */
typedef int (*GeomSlideSweepFn)(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out);

/* GeomSlideParams::flags. Slide along walls as if they were vertical: a wall never changes the height
 * the move asks for, except to hold back a rise or a fall that it's in the way of. Without
 * it, a character running at an angle into a wall that leans away climbs it. Floors and ceilings
 * still raise and lower the character. */
#define GEOM_SLIDE_VERTICAL_WALLS 1u

#define GEOM_SLIDE_DEFAULT_FLOOR_COS 0.70710678f    /* 45 degrees */
#define GEOM_SLIDE_DEFAULT_CEILING_COS -0.70710678f /* 135 degrees */
#define GEOM_SLIDE_DEFAULT_SKIN 0.002f
#define GEOM_SLIDE_DEFAULT_SWEEPS 8u

/* Zero in any field means its default, so for a limit of exactly 0 use a tiny number. A NaN means the
 * default too. */
typedef struct GeomSlideParams {
  uint32_t struct_size; /* sizeof(GeomSlideParams); 0 for the size it had in geom 3.1 */
  uint32_t flags;       /* GEOM_SLIDE_* */
  GeomVec3 up;          /* any length; +y by default */
  /* A surface with the unit normal n is a floor when dot(n, up) >= floor_cos, a ceiling when
   * dot(n, up) <= ceiling_cos, and otherwise a wall. Floor is tried first. */
  float floor_cos;
  float ceiling_cos;
  /* The least distance to keep between the sphere and a surface. It normally stops 1.5 times
   * this far away. The spare half absorbs rounding, so this should be at least ten times the
   * spacing of floats at the largest coordinates in use (0.0006 at 1 km). A negative skin means
   * the default. */
  float skin;
  uint32_t max_sweeps; /* the most calls of the callback; what's left of the move after them is dropped */
} GeomSlideParams;

/* GeomSlideContact::kind and GeomSlideResult::touched */
#define GEOM_SLIDE_FLOOR 1u
#define GEOM_SLIDE_WALL 2u
#define GEOM_SLIDE_CEILING 4u

typedef struct GeomSlideContact {
  GeomSweepHit hit; /* as the callback gave it; t is within its own sweep */
  GeomVec3 center;  /* the sphere's center at the hit, radius + skin from hit.point */
  uint32_t kind;    /* one of GEOM_SLIDE_FLOOR, _WALL and _CEILING, by hit.normal */
} GeomSlideContact;

typedef struct GeomSlideResult {
  GeomVec3 center;        /* where the sphere ends up */
  GeomVec3 moved;         /* center minus the center it started from */
  GeomVec3 left;          /* the wanted move minus moved */
  uint32_t touched;       /* GEOM_SLIDE_FLOOR, _WALL and _CEILING bits for everything hit */
  uint32_t sweeps;        /* how many times the callback was called */
  uint32_t num_contacts;  /* how many contacts there were, even when they didn't all fit */
  GeomSlideContact floor; /* the floor whose normal is nearest up, the first one in a tie; all zero
                             when GEOM_SLIDE_FLOOR isn't in touched */
} GeomSlideResult;

/* Moves the sphere by `move`, sliding. params may be NULL for all defaults. contacts gets the
 * first cap contacts in the order they were hit, one for each sweep that hit something, so
 * the same surface can come more than once. Returns num_contacts, so a result above cap means
 * contacts was too small. contacts may be NULL when cap is 0, and out may be NULL.
 *
 * A zero move, or one so short that its square is zero, doesn't move the sphere. It makes one zero
 * sweep with the radius grown by twice the skin, which reaches the surfaces a slide stops at, and
 * reports the one surface the callback gives for it, even when the sphere touches several.
 *
 * When center or move isn't finite, the move is too long to square, or radius is negative or not
 * finite, nothing is swept: the center is returned as it was with moved and left zero. A hit
 * whose normal isn't finite or is zero stops the slide where it is. */
uint32_t geom_slide_sphere(const GeomSlideParams* params, GeomVec3 center, float radius, GeomVec3 move,
                           GeomSlideSweepFn sweep, void* user, GeomSlideContact* contacts, uint32_t cap,
                           GeomSlideResult* out);

#ifdef __cplusplus
}
#endif

#endif
