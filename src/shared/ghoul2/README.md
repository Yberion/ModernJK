# Ghoul2's test of the traces

Ghoul2's test of the traces, written once for the engines: one static library, `modernjk_ghoul2`, which reads no engine header but the models' file format (`src/shared/rd-common/mdx_format.h`, the three games' one definition) for the skinning. The multiplayer's two renderers (the dedicated server's `rd-dedicated` and the client's `rd-vanilla`) call it from `G2API_CollisionDetect`; the single player's will at plan step 24's part 4.

## In the game

When a saber's damage trace, a shot or a missile meets the box of an entity with a Ghoul2 model (a player, an NPC, a vehicle, a body when the trace asks for them), the game tests the model's triangles as they stand at that instant: the trace becomes a sphere of its radius (the saber's damage traces 3, a shot with `G2TRFLAG_THICK` at least 1, a point 0) moved along the segment, and the hit is the first place it touches the mesh, exactly: the body part it touches, its point on the mesh, its normal towards where the trace came from, how far along the trace. A model tested again in the same pose (the saber's traces test the same target many times an instant) is not skinned again.

## Files

| file | what it does |
|---|---|
| `vertex.h` | a skinned vertex as the traces read it, `FLOATS_PER_VERTEX` floats (its position in the model's frame, then its texture coordinates) |
| `skin.h` | a surface skinned for the traces (`SkinSurface`): each vertex moved by the bones that weigh on it, as the engines' `R_TransformEachSurface` moved it, in floats, to the bit; the bones asked of the caller, which evaluates each when first asked; the normals, which no trace reads, not computed |
| `skin_cache.h`, `skin_cache.cpp` | an entity's skinned models kept for one pose (`SkinCache`): the pose's key, which the caller makes from everything the skinning depends on, and the storage the caller lays its surfaces out in |
| `trace.h`, `trace.cpp` | the sweep of a sphere against a surface's triangles (`SweepTriangles`), in `double` from the floats, as Jolt Physics casts a sphere against triangles (`CastSphereVsTriangles.cpp`) after Ericson's Real-Time Collision Detection (5.1.5 the closest point of a triangle, 5.3.7 a segment against a cylinder): the start already touching, the face reached by its plane moved out by the radius, the edges' cylinders, the corners' spheres; the nearest contact kept over the triangles and the surfaces, whatever their number, the first of two at the same fraction |

The engines' side (`src/codemp/ghoul2/G2_skin_cache.cpp`, compiled by both renderers): the pose's key of an entity's models (the instant, the scale and the level of detail asked, each model, its root, bias, new origin, bolt link and flags, and the bytes of its lists of bones', surfaces' and bolts' overrides) and its cache by the models' handle; a skeleton smoothed over the frames (the client's) and Raven's vehicles' cache (`G2API_CollisionDetectCache`) are skinned at every test. The surfaces' walk (`G2_TraceSurfaces`, the overrides of each surface) and the record written from the nearest contact (`CollisionRecord_t`, its `mFraction` along the ray) stay in each renderer's `G2_misc.cpp`.

## Rules

- The skinning is the engines' arithmetic to the bit: its test compares it with the code before, written again in the test; the cache only avoids the same computation (a test it serves gives the bytes a new skinning gives).
- The sweep's result does not depend on the order of the triangles beyond the rule for two contacts at the same fraction (the first in the surfaces' order).
- The library throws no exception of its own and is clean under its own clang-tidy checks (`.clang-tidy` here, the collision's), every finding an error in the `windows-clang-tidy` preset.

## Tests

`test/ghoul2` (`modernjk.ghoul2` in `ctest`): the skinning of 2,000 vertices drawn at random (1 to 4 weights each, 20 bone references), scaled and not, against the engines' code before the library, to the bit; the cache's one pose (held, replaced, forgotten); the sweep against one triangle (a point onto the face from both sides, beside it, short of it; a sphere onto the face, past an edge and past a corner at their exact fractions, starting across the face, moving away) and against several (the nearest, a nearer contact kept, two triangles in the same place).
