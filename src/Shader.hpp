#pragma once
#include <fstream>
#include <glad/gl.h>
#include <stdexcept>
#include <string>
inline GLuint program(std::string v, std::string f) {
    GLuint id = glCreateProgram();
    try {
        char log[4096];
        int ok;
        for (auto file : {v, f}) {
            std::ifstream in("shaders/" + file);
            if (!in)
                throw std::runtime_error("Missing " + file);
            std::string source((std::istreambuf_iterator<char>(in)), {});
            for (std::string name : {"material.glsl", "shadow.glsl", "water.glsl", "ssr.glsl","air.glsl","clouds.glsl"}) {
                auto token = "#include \"" + name + "\"";
                auto pos = source.find(token);
                if (pos == std::string::npos)
                    continue;
                std::ifstream lib("shaders/" + name);
                if (!lib)
                    throw std::runtime_error("Missing " + name);
                source.replace(pos, token.size(), std::string(std::istreambuf_iterator<char>(lib), {}));
            }
            auto ptr = source.c_str();
            auto s = glCreateShader(file == v ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
            glShaderSource(s, 1, &ptr, nullptr);
            glCompileShader(s);
            glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                glGetShaderInfoLog(s, sizeof log, nullptr, log);
                glDeleteShader(s);
                throw std::runtime_error(file + ": " + log);
            }
            glAttachShader(id, s);
            glDeleteShader(s);
        }
        glLinkProgram(id);
        glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok) {
            glGetProgramInfoLog(id, sizeof log, nullptr, log);
            throw std::runtime_error(log);
        }
        return id;
    } catch (...) {
        glDeleteProgram(id);
        throw;
    }
}
