#pragma once
// CPU-side procedural low-poly meshes for the ship, flora, resources, fauna,
// landmarks and basic shapes. Vertex colour conventions used by the shader:
//   * negative components  -> "tintable" part, multiplied by the per-draw tint
//   * components above 1.0 -> emissive glow (excess over 1.0 is added unlit)
#include "../game/world.h"

namespace sg {

void buildPrefabMesh(int meshId, MeshData& out);

}  // namespace sg
