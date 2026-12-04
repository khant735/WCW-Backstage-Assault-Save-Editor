#pragma once
#include "mesh_data.hpp"
#include <meshoptimizer.h>
namespace wcw {
// Preserve triangle order (including coplanar surfaces) and all vertex attributes.
// Cache reordering is deliberately not enabled until visual equivalence is tested.
inline void optimizeVertexFetch(MeshData& mesh){
 if(mesh.indices.empty()||mesh.vertices.empty())return;
 for(auto i:mesh.indices)if(i>=mesh.vertices.size())throw std::invalid_argument("index outside mesh");
 std::vector<MeshVertex> output(mesh.vertices.size());
 auto count=meshopt_optimizeVertexFetch(output.data(),mesh.indices.data(),mesh.indices.size(),mesh.vertices.data(),mesh.vertices.size(),sizeof(MeshVertex));
 output.resize(count);
 mesh.vertices.swap(output);
}
}
