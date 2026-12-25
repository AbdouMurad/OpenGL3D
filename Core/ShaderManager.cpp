#include "ShaderManager.h"



ShaderManager& ShaderManager::Get()
{
    static ShaderManager instance;
    return instance;
}

void ShaderManager::SetMaterialShaderFiles(const std::string& vertexFile, const std::string& fragmentFile)
{
    materialVertexFile = vertexFile;
    materialFragmentFile = fragmentFile;
    materialShaders.clear(); //picked again on the next draw
}

ShaderHandle ShaderManager::GetMaterialShader(uint32_t flags)
{
    // Already loaded?
    auto it = materialShaders.find(flags);

    if (it != materialShaders.end())
        return it->second;


    ShaderHandle shader;


    // For now: one universal shader (PBR unless a game picked another)
    shader = AssetManager::Get().LoadShader(
        materialVertexFile,
        materialFragmentFile
    );


    materialShaders[flags] = shader;

    return shader;
}


