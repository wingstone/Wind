#pragma once

#include "CoreMinimal.h"
#include "RenderResource.h"
#include "ShaderParameterStruct.h"
#include "RenderUtils.h"
#include "SceneRendering.h"
#include "ScenePrivate.h"

class FDrawHeightMapTextureVS : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FDrawHeightMapTextureVS);
    SHADER_USE_PARAMETER_STRUCT(FDrawHeightMapTextureVS, FGlobalShader);
    
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER(FVector4f, Params0)
    END_SHADER_PARAMETER_STRUCT()
    
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return true;
    }
};
IMPLEMENT_GLOBAL_SHADER(FDrawHeightMapTextureVS, "/Plugin/OfflineHeightMap/Private/DrawHeightMapTexture.usf", "MainVS", SF_Vertex);

class FDrawHeightMapTexturePS : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FDrawHeightMapTexturePS);
    SHADER_USE_PARAMETER_STRUCT(FDrawHeightMapTexturePS, FGlobalShader);

    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_TEXTURE(Texture2D, DrawTexture)
		SHADER_PARAMETER_SAMPLER(SamplerState, DrawTextureSampler)
        RENDER_TARGET_BINDING_SLOTS()
    END_SHADER_PARAMETER_STRUCT()

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return true;
    }
};
IMPLEMENT_GLOBAL_SHADER(FDrawHeightMapTexturePS, "/Plugin/OfflineHeightMap/Private/DrawHeightMapTexture.usf", "MainPS", SF_Pixel);
