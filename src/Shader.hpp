#pragma once
#include "ProgramCache.hpp"
#include "ShaderSources.hpp"
#include <glad/gl.h>
#include <stdexcept>
#include <string>
#include <initializer_list>
inline GLuint shaderProgram(std::initializer_list<std::string> files,const std::string &defines) {
    GLuint id = glCreateProgram();
    try {
        auto cache=gaze::ProgramCache::current();
        std::string key;
        if(cache){
            for(const auto &file:files)key+=std::to_string(file.size())+":"+file;
            key+="|"+defines;
            if(cache->restore(id,key))return id;
            glProgramParameteri(id,GL_PROGRAM_BINARY_RETRIEVABLE_HINT,GL_TRUE);
        }
        char log[4096];
        int ok;
        for (const auto &file : files) {
            auto source = gazeShader(file);
            source.insert(source.find('\n') + 1, defines);
            size_t pos = 0;
            while ((pos = source.find("#include \"", pos)) != std::string::npos) {
                auto end = source.find('"', pos + 10);
                if (end == std::string::npos)
                    throw std::runtime_error("Malformed GLSL include in " + file);
                auto module = gazeShader(source.substr(pos + 10, end - pos - 10));
                source.replace(pos, end + 1 - pos, module);
                pos += module.size();
            }
            auto ptr = source.c_str();
            auto s = glCreateShader(file.ends_with(".comp")?GL_COMPUTE_SHADER:
                                    file.ends_with(".vert")?GL_VERTEX_SHADER:GL_FRAGMENT_SHADER);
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
        if(cache)cache->save(id,std::move(key));
        return id;
    } catch (...) {
        glDeleteProgram(id);
        throw;
    }
}
inline GLuint program(const std::string &v,const std::string &f,const std::string &defines={}) {
    return shaderProgram({v,f},defines);
}
inline GLuint computeProgram(const std::string &file,const std::string &defines={}) {
    return shaderProgram({file},defines);
}
