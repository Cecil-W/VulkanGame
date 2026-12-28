module;

#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

export module tinyobj;

// Only declarations; the implementation is compiled in ThirdPartyImpl.cpp.
export namespace tinyobj {
using tinyobj::attrib_t;
using tinyobj::index_t;
using tinyobj::LoadObj;
using tinyobj::material_t;
using tinyobj::mesh_t;
using tinyobj::ObjReader;
using tinyobj::ObjReaderConfig;
using tinyobj::shape_t;
} // namespace tinyobj
