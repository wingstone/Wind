// Copyright TADemo. All Rights Reserved.

#include "WindFieldSceneExtension.h"
#include "MaterialDomain.h"
#include "MaterialShader.h"
#include "Materials/MaterialRenderProxy.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"
#include "SceneUniformBuffer.h"
#include "ShaderCompilerCore.h"

DEFINE_LOG_CATEGORY_STATIC(LogWindDensity, Log, All);

class FWindDensityMaterialCS : public FMaterialShader
{
	DECLARE_SHADER_TYPE(FWindDensityMaterialCS, Material);

public:
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_UNIFORM_BUFFER(FSceneUniformParameters, Scene)
		SHADER_PARAMETER(FMatrix44f, WindWorldToBox)
		SHADER_PARAMETER(FMatrix44f, WindBoxToWorld)
		SHADER_PARAMETER(FVector3f, WindGridOrigin)
		SHADER_PARAMETER(FVector3f, WindCellSize)
		SHADER_PARAMETER(FIntVector, WindStart)
		SHADER_PARAMETER(FIntVector, WindSize)
		SHADER_PARAMETER(FVector4f, WindSettings)
		SHADER_PARAMETER(uint32, WindMode)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture3D<float4>, WindOutput)
	END_SHADER_PARAMETER_STRUCT()

	FWindDensityMaterialCS() = default;
	FWindDensityMaterialCS(const FMaterialShaderType::CompiledShaderInitializerType& Init)
		: FMaterialShader(Init)
	{
		Bindings.BindForLegacyShaderParameters(this, Init.PermutationId, Init.ParameterMap,
			*FParameters::FTypeInfo::GetStructMetadata(), false);
	}

	static bool ShouldCompilePermutation(const FMaterialShaderPermutationParameters& P)
	{
		return P.MaterialParameters.MaterialDomain == MD_Volume && IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5);
	}

	static void ModifyCompilationEnvironment(const FMaterialShaderPermutationParameters& P, FShaderCompilerEnvironment& Env)
	{
		FMaterialShader::ModifyCompilationEnvironment(P, Env);
		Env.CompilerFlags.Add(CFLAG_AllowTypedUAVLoads);
		Env.SetDefine(TEXT("GET_PRIMITIVE_DATA_OVERRIDE"), 1);
	}
};

IMPLEMENT_MATERIAL_SHADER_TYPE(, FWindDensityMaterialCS, TEXT("/Plugin/WindSystem/Private/WindDensityMaterial.usf"), TEXT("MainCS"), SF_Compute);

void AddWindDensityPasses(FRDGBuilder& Graph, const FSceneView& View, FSceneUniformBuffer& Uniforms, FRDGTextureRef Field,
	const FWindFieldConfig& Config, FVector3f Origin, const TArray<FWindDensitySource>& Sources)
{
	const FIntVector Resolution = Field->Desc.GetSize();
	const FVector Cell = Config.WorldExtent / FVector(Resolution);
	if (Cell.GetMin() <= 0)
	{
		return;
	}

	for (const FWindDensitySource& Source : Sources)
	{
		const bool bImpulse = Source.Mode == 3;
		if (!Source.Proxy || (bImpulse && *Source.Consumed == Source.Serial))
		{
			continue;
		}

		FTransform Box = Source.Transform;
		Box.SetScale3D(Box.GetScale3D() * Source.Extent);
		const FBox Bounds = FBox(-FVector::OneVector, FVector::OneVector).TransformBy(Box);
		const FVector Min = (Bounds.Min - FVector(Origin)) / Cell;
		const FVector Max = (Bounds.Max - FVector(Origin)) / Cell;
		FIntVector Start, Size;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			Start[Axis] = FMath::Clamp(FMath::FloorToInt(Min[Axis]), 0, Resolution[Axis]);
			Size[Axis] = FMath::Clamp(FMath::CeilToInt(Max[Axis]), 0, Resolution[Axis]) - Start[Axis];
		}
		if (Size.GetMin() <= 0)
		{
			continue;
		}

		const FMaterial* Material = Source.Proxy->GetMaterialNoFallback(View.GetFeatureLevel());
		const auto* Map = Material ? Material->GetRenderingThreadShaderMap() : nullptr;
		if (!Map || Material->GetMaterialDomain() != MD_Volume)
		{
			UE_LOG(LogWindDensity, VeryVerbose, TEXT("Volume material unavailable"));
			continue;
		}
		// 体积材质没有对应的 WindDensityMaterialCS 着色器
		FMaterialShaderTypes Types;
		Types.AddShaderType<FWindDensityMaterialCS>();
		FMaterialShaders Shaders;
		TShaderRef<FWindDensityMaterialCS> Shader;
		if (!Material->TryGetShaders(Types, nullptr, Shaders) || !Shaders.TryGetComputeShader(Shader))
		{
			UE_LOG(LogWindDensity, VeryVerbose, TEXT("Material shader unavailable"));
			continue;
		}

		auto* Params = Graph.AllocParameters<FWindDensityMaterialCS::FParameters>();
		// 注入体没有图元，使用场景 uniform buffer 提供视图参数
		Params->Scene = Uniforms.GetBuffer(Graph);
		Params->WindWorldToBox = FMatrix44f(Box.ToInverseMatrixWithScale());
		Params->WindBoxToWorld = FMatrix44f(Box.ToMatrixWithScale());
		Params->WindGridOrigin = Origin;
		Params->WindCellSize = FVector3f(Cell);
		Params->WindStart = Start;
		Params->WindSize = Size;
		Params->WindSettings = FVector4f(Source.Rate, Source.Fade, Config.TimeStep, FMath::Clamp(Config.MaxDensity, 0.f, 65000.f));
		Params->WindMode = Source.Mode;
		Params->WindOutput = Graph.CreateUAV(Field);
		const FIntVector Groups = FComputeShaderUtils::GetGroupCount(Size, FIntVector(4));
		UE_LOG(LogWindDensity, VeryVerbose, TEXT("Density dispatch %dx%dx%d"), Size.X, Size.Y, Size.Z);
		Graph.AddPass(RDG_EVENT_NAME("WindField.Density %dx%dx%d", Size.X, Size.Y, Size.Z), Params,
			ERDGPassFlags::Compute, [Shader, Params, Groups, &View, Proxy = Source.Proxy, Material, Owner = Source.MaterialOwner](FRHIComputeCommandList& Cmd)
			{
				(void)Owner;
				auto* RHI = Shader.GetComputeShader();
				SetComputePipelineState(Cmd, RHI);
				auto& Batch = Cmd.GetScratchShaderParameters();
				Shader->SetViewParameters(Batch, View, View.ViewUniformBuffer);
				Shader->SetParameters(Batch, Proxy, *Material, View);
				SetShaderParameters(Batch, Shader, *Params);
				Cmd.SetBatchedShaderParameters(RHI, Batch);
				Cmd.DispatchComputeShader(Groups.X, Groups.Y, Groups.Z);
				UnsetShaderUAVs(Cmd, Shader, RHI);
			});
		if (bImpulse)
		{
			*Source.Consumed = Source.Serial;
		}
	}
}
