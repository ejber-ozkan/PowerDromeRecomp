#include "render/gl_loader.hpp"
#include <SDL.h>
#include <cstdio>

namespace pdgl {

#if !defined(__APPLE__)
#define PDGL_DEF(ret, name, args) PFN_gl##name pfn_gl##name = nullptr;
PDGL_LIST(PDGL_DEF)
#undef PDGL_DEF
#endif

bool loadGL() {
#if defined(__APPLE__)
    return true;
#else
    bool ok = true;
#define PDGL_LOAD(ret, name, args) \
    pfn_gl##name = reinterpret_cast<PFN_gl##name>(SDL_GL_GetProcAddress("gl" #name)); \
    if (!pfn_gl##name) { std::fprintf(stderr, "Failed to load OpenGL symbol: gl%s\n", #name); ok = false; }
    PDGL_LIST(PDGL_LOAD)
#undef PDGL_LOAD
    return ok;
#endif
}

} // namespace pdgl
