# Livelier impacts

Status: **BUILT** (2026-12-29), v1.5, branch `v15/impacts` (bc72a85), tests pass. Waits for the user's yes to the clip.

User: "there is very little show.. we are exploding a planet after all"; "Lets not go overboard, but lets try to spruce up these kinds of collisions a bit
using the existing systems"; "The trailer camera should behave the same."

- More dust for harder hits, thrown up from the point of contact as a fan, part of it falls back. Only a look: dust has no mass.
- Not now: a glowing scar at the point of impact.
- Trailer shot 5 is filmed again with the same camera.
- Found on the way, an old bug: bodies in a save file without `id` all get the same one, and a dying star there can make the game hang.

## Collisions slightly inside (user, 2026-12-30)

"maybe reduce the collision radius slightly, (a fixed dist) so collisions happen inside.." after the asteroid of the trailer seemed to explode in the air.
Bodies collide a fixed distance (at most the radius of the smaller one) inside each other. Being built on `v15/planets`.
