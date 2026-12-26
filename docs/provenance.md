# Where geom's code comes from

geom is original work under the MIT license (LICENSE). It was written from standard
mathematics, textbook algorithms and the Sandbox framework's own MIT code. No code from game
decompilations or from any other project with an incompatible license was opened, read or copied
while writing it, and geom uses no constants or names from such sources. The trigonometry it calls
is in the samebits library, which has a provenance document of its own.

| Module | Written from |
| --- | --- |
| `vec` | Ordinary vector algebra. |
| `mat4` | Ordinary linear algebra. The general inverse is the cofactor (adjugate) expansion by 2x2 minors of the top and bottom row pairs, as in any linear algebra text. The affine inverse uses the identity that the rows of a 3x3 inverse are cross products of the columns over the determinant. `look_at` and `perspective` are the usual right-handed view and projection matrices, as documented for OpenGL's `gluLookAt` and `glFrustum`, with the zero-to-one depth variant derived from the same equations. `from_trs` follows the arithmetic of the framework's `sbx_transform_matrix` (its src/transform.c, MIT) operation for operation, so the two should agree bit for bit. The exception is a quaternion with a NaN in it, which gives geom the identity rotation. |
| `quat` | Hamilton's quaternion product and the standard rotation formulas. `from_mat4` is Shepperd's method (1978). `slerp` is Shoemake's (1985), with the angle taken from chord lengths by `atan2`. |
| `shapes` | Ordinary geometry. |
| `query` | Möller and Trumbore's ray-triangle test (1997), with the determinant tolerance of the framework's world.c. The slab test for rays and boxes. Ericson's closest point on a triangle by Voronoi regions (*Real-Time Collision Detection*, 2005, section 5.1.5). |
| `sweep` | The face, edge and vertex sweep of a sphere against a triangle as described by Ericson (section 5.5.6) and in Fauerby's paper *Improved Collision Detection and Response* (2003). The edge quadratic is derived again here in cross-product form. The sphere-sphere sweep is the textbook relative-motion quadratic. |
| `grid` | The uniform grid in the framework's world.c (MIT, offered by its owner for this purpose): its cell layout, extent rules, build and box-query semantics. The stateless de-duplication and the row-clipped path traversal are new here. |
| `mover` | Rigid motion from ordinary linear algebra. The sweep in the object's own space is relative motion, as for `sweep`, and its error bound is the standard one for linear interpolation (an eighth of the largest second derivative), worked out here for a turning frame. The turn is spread over the step with `quat`'s slerp. |
| `slide` | Sliding along the planes of the contacts, as in Fauerby's paper (2003). The direction is worked out here as the projection of the move onto the convex cone that the contact planes leave open, found by trying each set of active constraints (the Karush-Kuhn-Tucker conditions, as in any text on convex optimization). |
| `kinds` | A plain loop over pairs of spheres. |
| Tests | Written for geom. |
