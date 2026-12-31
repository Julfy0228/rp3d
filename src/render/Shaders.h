#pragma once

#include "Assets.h"
#include <glad/glad.h>

namespace render
{
    bool load_shader_program(const assets::Asset& vertex, const assets::Asset& fragment, GLuint& out_program);
}
