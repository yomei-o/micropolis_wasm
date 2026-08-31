// The one translation unit that compiles stb_image.
//
// Only PNG is enabled: the tile sheets are the only images in the build, they
// are all PNG, and every other decoder stb offers is dead weight in the wasm.

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO_WRITE
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_ASSERT(x) ((void)0)

#include "stb_image.h"
