#pragma once
#include <atomic>
#include <memory>
#include "gpu/backend.h"
namespace gpu {
struct NullStats { std::atomic<uint32_t> draws{0}, verts{0}, clears{0}, copies{0}, presents{0}; };
extern NullStats g_null;
std::unique_ptr<Backend> CreateNull();
}
