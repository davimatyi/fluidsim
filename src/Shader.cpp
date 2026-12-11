#include "Shader.hpp"

#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <iostream>
#include <sstream>

Shader::Shader(const std::string& vertexPath, const std::string& fragmentPath)
{
    loadFromFiles(vertexPath, fragmentPath);
}

Shader::~Shader()
{
    if (programId_ != 0)
    {
        glDeleteProgram(programId_);
    }
}

Shader::Shader(Shader&& other) noexcept
    : programId_(other.programId_)
{
    other.programId_ = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept
{
    if (this != &other)
    {
        if (programId_ != 0)
        {
            glDeleteProgram(programId_);
        }
        programId_ = other.programId_;
        other.programId_ = 0;
    }
    return *this;
}

bool Shader::loadFromFiles(const std::string& vertexPath, const std::string& fragmentPath)
{
    const std::string vertSource = readTextFile(vertexPath);
    const std::string fragSource = readTextFile(fragmentPath);
    if (vertSource.empty() || fragSource.empty())
    {
        return false;
    }

    const GLuint vertShader = compileStage(GL_VERTEX_SHADER, vertSource, vertexPath);
    const GLuint fragShader = compileStage(GL_FRAGMENT_SHADER, fragSource, fragmentPath);
    if (vertShader == 0 || fragShader == 0)
    {
        if (vertShader != 0) glDeleteShader(vertShader);
        if (fragShader != 0) glDeleteShader(fragShader);
        return false;
    }

    const GLuint newProgram = glCreateProgram();
    glAttachShader(newProgram, vertShader);
    glAttachShader(newProgram, fragShader);
    glLinkProgram(newProgram);

    glDeleteShader(vertShader);
    glDeleteShader(fragShader);

    GLint success = 0;
    glGetProgramiv(newProgram, GL_LINK_STATUS, &success);
    if (!success)
    {
        char infoLog[1024];
        glGetProgramInfoLog(newProgram, sizeof(infoLog), nullptr, infoLog);
        std::cerr << "[Shader] Program link error:\n" << infoLog << '\n';
        glDeleteProgram(newProgram);
        return false;
    }

    if (programId_ != 0)
    {
        glDeleteProgram(programId_);
    }
    programId_ = newProgram;
    return true;
}

void Shader::use() const
{
    glUseProgram(programId_);
}

void Shader::setBool(const std::string& name, bool value) const
{
    glUniform1i(glGetUniformLocation(programId_, name.c_str()), static_cast<int>(value));
}

void Shader::setInt(const std::string& name, int value) const
{
    glUniform1i(glGetUniformLocation(programId_, name.c_str()), value);
}

void Shader::setFloat(const std::string& name, float value) const
{
    glUniform1f(glGetUniformLocation(programId_, name.c_str()), value);
}

void Shader::setVec3(const std::string& name, const glm::vec3& value) const
{
    glUniform3fv(glGetUniformLocation(programId_, name.c_str()), 1, glm::value_ptr(value));
}

void Shader::setVec4(const std::string& name, const glm::vec4& value) const
{
    glUniform4fv(glGetUniformLocation(programId_, name.c_str()), 1, glm::value_ptr(value));
}

void Shader::setMat4(const std::string& name, const glm::mat4& value) const
{
    glUniformMatrix4fv(glGetUniformLocation(programId_, name.c_str()), 1, GL_FALSE, glm::value_ptr(value));
}

std::string Shader::readTextFile(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        std::cerr << "[Shader] Failed to open file: " << path << '\n';
        return {};
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

GLuint Shader::compileStage(GLenum type, const std::string& source, const std::string& label)
{
    const GLuint shader = glCreateShader(type);
    const char* srcPtr = source.c_str();
    glShaderSource(shader, 1, &srcPtr, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char infoLog[1024];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        std::cerr << "[Shader] Compilation failed (" << label << "):\n" << infoLog << '\n';
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}
