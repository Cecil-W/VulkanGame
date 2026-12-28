module;

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

export module stb_image;

// Only declarations; the implementation is compiled in ThirdPartyImpl.cpp.
export {
    using ::stbi_failure_reason;
    using ::stbi_image_free;
    using ::stbi_load;
    using ::stbi_set_flip_vertically_on_load;
    using ::stbi_uc;

    using ::STBI_default;
    using ::STBI_grey;
    using ::STBI_grey_alpha;
    using ::STBI_rgb;
    using ::STBI_rgb_alpha;
}
