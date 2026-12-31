#include "Shaders.h"

#include <iostream>
#include <string>

namespace
{
    GLuint compile_shader(GLenum shader_type, const assets::Asset& source)
    {
        GLuint shader = glCreateShader(shader_type);
        const auto* text = reinterpret_cast<const GLchar*>(source.data);
        glShaderSource(shader, 1, &text, &source.size);
        glCompileShader(shader);

        GLint success = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (success == GL_TRUE)
            return shader;

        GLint log_length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_length);
        std::string log(static_cast<size_t>(log_length), '\0');
        glGetShaderInfoLog(shader, log_length, nullptr, log.data());
        std::cerr << "Shader compilation failed (" << source.name << "): " << log << std::endl;
        glDeleteShader(shader);
        return 0;
    }
}

bool render::load_shader_program(const assets::Asset& vertex, const assets::Asset& fragment, GLuint& out_program)
{
    GLuint vertex_shader = compile_shader(GL_VERTEX_SHADER, vertex);
    GLuint fragment_shader = compile_shader(GL_FRAGMENT_SHADER, fragment);
    if (vertex_shader == 0 || fragment_shader == 0)
    {
        if (vertex_shader != 0)
            glDeleteShader(vertex_shader);
        if (fragment_shader != 0)
            glDeleteShader(fragment_shader);
        return false;
    }

    out_program = glCreateProgram();
    glAttachShader(out_program, vertex_shader);
    glAttachShader(out_program, fragment_shader);
    glLinkProgram(out_program);

    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    GLint success = GL_FALSE;
    glGetProgramiv(out_program, GL_LINK_STATUS, &success);
    if (success == GL_TRUE)
        return true;

    GLint log_length = 0;
    glGetProgramiv(out_program, GL_INFO_LOG_LENGTH, &log_length);
    std::string log(static_cast<size_t>(log_length), '\0');
    glGetProgramInfoLog(out_program, log_length, nullptr, log.data());
    std::cerr << "Program link failed (" << vertex.name << " + " << fragment.name << "): " << log << std::endl;
    glDeleteProgram(out_program);
    out_program = 0;
    return false;
}
