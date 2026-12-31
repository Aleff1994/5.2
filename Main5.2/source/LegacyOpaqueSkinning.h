#pragma once
#include <vector>

namespace LegacyOpaqueSkinning
{
    constexpr int PaletteRows = 240;
    constexpr int BoneCapacity = 56;

    inline bool Enabled()
    {
        static DWORD lastCheck = 0;
        static bool enabled = false;
        const DWORD now = GetTickCount();
        if (lastCheck == 0 || now - lastCheck >= 1000)
        {
            lastCheck = now;
            enabled = GetPrivateProfileIntA("Renderer", "CrowdOpaqueGpu", 0, ".\\config.ini") != 0;
        }
        return enabled;
    }

    struct Pose
    {
        const void* model = nullptr;
        unsigned generation = 0;
        const float (*bones)[3][4] = nullptr;
        int boneCount = 0;
        float rotationScale = 1.f;
        float translationScale = 1.f;
        float origin[3]{};
    };

    struct Mesh
    {
        HGLRC context = nullptr;
        GLuint vao = 0;
        GLuint vertices = 0;
        GLuint indices = 0;
        bool failed = false;
        std::vector<int> bones;

        void Release(HGLRC current)
        {
            if (context && context == current)
            {
                if (vao) glDeleteVertexArrays(1, &vao);
                if (vertices) glDeleteBuffers(1, &vertices);
                if (indices) glDeleteBuffers(1, &indices);
            }
            *this = Mesh{};
        }
    };

    struct Program
    {
        HGLRC context = nullptr;
        GLuint id = 0;
        GLint palette = -1;
        GLint normalBase = -1;
        GLint bodyLight = -1;
        bool attempted = false;

        bool Prepare(HGLRC current)
        {
            if (!current || !GLEW_VERSION_3_3) return false;
            if (context != current)
            {
                *this = Program{};
                context = current;
            }
            if (attempted) return id != 0;
            attempted = true;
            // A compatibility vertex shader leaves texture composition and
            // fog to the same fixed-function fragment pipeline as the CPU path.
            const char* vertexSource = R"glsl(#version 330 compatibility
layout(location=0) in vec3 localPosition;
layout(location=1) in vec2 materialUV;
layout(location=2) in vec2 boneAndNormal;
uniform vec4 palette[240];
uniform int normalBase;
uniform vec3 bodyLight;
void main()
{
    int row = int(boneAndNormal.x) * 3;
    vec4 p = vec4(localPosition, 1.0);
    vec4 world = vec4(dot(palette[row], p), dot(palette[row + 1], p), dot(palette[row + 2], p), 1.0);
    gl_Position = gl_ModelViewProjectionMatrix * world;
    gl_TexCoord[0] = gl_TextureMatrix[0] * vec4(materialUV, 0.0, 1.0);
    int normal = int(boneAndNormal.y);
    float intensity = palette[normalBase + (normal >> 2)][normal & 3];
    gl_FrontColor = vec4(clamp(bodyLight * intensity, 0.0, 1.0), 1.0);
    gl_BackColor = gl_FrontColor;
    gl_FogFragCoord = abs((gl_ModelViewMatrix * world).z);
}
)glsl";
            const GLuint shader = glCreateShader(GL_VERTEX_SHADER);
            if (!shader) return false;
            glShaderSource(shader, 1, &vertexSource, nullptr);
            glCompileShader(shader);
            GLint compiled = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
            if (compiled)
            {
                id = glCreateProgram();
                if (id)
                {
                    glAttachShader(id, shader);
                    glLinkProgram(id);
                    GLint linked = GL_FALSE;
                    glGetProgramiv(id, GL_LINK_STATUS, &linked);
                    if (linked)
                    {
                        palette = glGetUniformLocation(id, "palette[0]");
                        normalBase = glGetUniformLocation(id, "normalBase");
                        bodyLight = glGetUniformLocation(id, "bodyLight");
                    }
                    if (palette < 0 || normalBase < 0 || bodyLight < 0)
                    {
                        glDeleteProgram(id);
                        id = 0;
                    }
                }
            }
            glDeleteShader(shader);
            if (FILE* log = fopen("CrowdOpaqueGpu.log", "a"))
            {
                fprintf(log, "Compatibility vertex shader: %s\n", id ? "linked" : "legacy fallback");
                fclose(log);
            }
            return id != 0;
        }
    };

    struct Corner
    {
        float position[3];
        float uv[2];
        float boneAndNormal[2];
    };

    template<class Vertex, class Index>
    bool Upload(Mesh& gpu, const Vertex* source, int normalCount,
        const std::vector<int>& vertexMap, const std::vector<int>& normalMap,
        const std::vector<float>& uv, const std::vector<Index>& indices)
    {
        int localBone[MAX_BONES];
        for (int& id : localBone) id = -1;
        std::vector<Corner> corners;
        corners.reserve(vertexMap.size());
        for (size_t i = 0; i < vertexMap.size(); ++i)
        {
            const auto& vertex = source[vertexMap[i]];
            const int bone = vertex.Node;
            const int normal = normalMap[i];
            if (bone < 0 || bone >= MAX_BONES || normal < 0 || normal >= normalCount)
                return false;
            if (localBone[bone] < 0)
            {
                if (gpu.bones.size() == BoneCapacity) return false;
                localBone[bone] = static_cast<int>(gpu.bones.size());
                gpu.bones.push_back(bone);
            }
            corners.push_back({{vertex.Position[0], vertex.Position[1], vertex.Position[2]},
                {uv[i * 2], uv[i * 2 + 1]}, {static_cast<float>(localBone[bone]), static_cast<float>(normal)}});
        }
        if (gpu.bones.size() * 3 + (normalCount + 3) / 4 > PaletteRows) return false;

        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vertices);
        glGenBuffers(1, &gpu.indices);
        if (!gpu.vao || !gpu.vertices || !gpu.indices) return false;
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vertices);
        const GLint vertexBytes = static_cast<GLint>(corners.size() * sizeof(Corner));
        const GLint indexBytes = static_cast<GLint>(indices.size() * sizeof(Index));
        glBufferData(GL_ARRAY_BUFFER, vertexBytes, corners.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.indices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexBytes, indices.data(), GL_STATIC_DRAW);
        GLint storedVertices = 0, storedIndices = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &storedVertices);
        glGetBufferParameteriv(GL_ELEMENT_ARRAY_BUFFER, GL_BUFFER_SIZE, &storedIndices);
        if (storedVertices != vertexBytes || storedIndices != indexBytes) return false;
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Corner), nullptr);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), reinterpret_cast<void*>(offsetof(Corner, uv)));
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), reinterpret_cast<void*>(offsetof(Corner, boneAndNormal)));
        return true;
    }

    template<class Vertex, class Index>
    bool Draw(Mesh& gpu, HGLRC context, const Pose& pose, const Vertex* vertices,
        const std::vector<int>& vertexMap, const std::vector<int>& normalMap,
        const std::vector<float>& uv, const std::vector<Index>& indices,
        const float* intensities, int normalCount, const float* bodyLight)
    {
        if (!pose.bones || vertexMap.empty() || indices.empty() || normalCount <= 0 || normalCount > PaletteRows * 4)
            return false;
        static Program program;
        if (!program.Prepare(context)) return false;

        GLint previousProgram = 0, previousVao = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
        if (previousProgram) return false;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
        if (gpu.context != context)
        {
            gpu.Release(context);
            gpu.context = context;
        }
        if (gpu.failed) return false;
        if (!gpu.vao)
        {
            GLint previousBuffer = 0;
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
            const bool uploaded = Upload(gpu, vertices, normalCount, vertexMap, normalMap, uv, indices);
            glBindVertexArray(previousVao);
            glBindBuffer(GL_ARRAY_BUFFER, previousBuffer);
            if (!uploaded)
            {
                gpu.Release(context);
                gpu.context = context;
                gpu.failed = true;
                return false;
            }
        }

        float rows[PaletteRows * 4];
        size_t offset = 0;
        for (int bone : gpu.bones)
        {
            if (bone >= pose.boneCount) return false;
            for (int axis = 0; axis < 3; ++axis)
            {
                const auto& row = pose.bones[bone][axis];
                rows[offset++] = row[0] * pose.rotationScale;
                rows[offset++] = row[1] * pose.rotationScale;
                rows[offset++] = row[2] * pose.rotationScale;
                rows[offset++] = row[3] * pose.translationScale + pose.origin[axis];
            }
        }
        const GLint normalBase = static_cast<GLint>(offset / 4);
        for (int normal = 0; normal < normalCount; ++normal) rows[offset++] = intensities[normal];
        while (offset % 4) rows[offset++] = 0.f;

        glUseProgram(program.id);
        glUniform4fv(program.palette, static_cast<GLsizei>(offset / 4), rows);
        glUniform1i(program.normalBase, normalBase);
        glUniform3fv(program.bodyLight, 1, bodyLight);
        glBindVertexArray(gpu.vao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()),
            sizeof(Index) == sizeof(GLushort) ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(previousVao);
        glUseProgram(0);
        return true;
    }
}
