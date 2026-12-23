// Copyright TADemo. All Rights Reserved.

#include "Fluid2DFieldSceneExtension.h"
#include "Fluid2DDensityVolumeComponent.h"
#include "MaterialDomain.h"
#include "MaterialShader.h"
#include "Materials/MaterialRenderProxy.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"
#include "SceneUniformBuffer.h"
#include "ShaderCompilerCore.h"

DEFINE_LOG_CATEGORY_STATIC(LogFluid2DDensity, Log, All);

class FFluid2DDensityMaterialCS : public FMaterialShader
{
	DECLARE_SHADER_TYPE(FFluid2DDensityMaterialCS, Material);

public:
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_UNIFORM_BUFFER(FSceneUniformParameters, Scene)
		SHADER_PARAMETER(FMatrix44f, Fluid2DWorldToBox)
		SHADER_PARAMETER(FMatrix44f, Fluid2DBoxToWorld)
		SHADER_PARAMETER(FVector3f, Fluid2DGridOrigin)
		SHADER_PARAMETER(FVector3f, Fluid2DCellSize)
		SHADER_PARAMETER(FIntVector, Fluid2DStart)
		SHADER_PARAMETER(FIntVector, Fluid2DSize)
		SHADER_PARAMETER(FVector4f, Fluid2DSettings)
		SHADER_PARAMETER(uint32, Fluid2DMode)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>, Fluid2DOutput)
	END_SHADER_PARAMETER_STRUCT()

	FFluid2DDensityMaterialCS() = default;
	FFluid2DDensityMaterialCS(const FMaterialShaderType::CompiledShaderInitializerType& Init)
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

IMPLEMENT_MATERIAL_SHADER_TYPE(, FFluid2DDensityMaterialCS, TEXT("/Plugin/Fluid2DSystem/Private/Fluid2DDensityMaterial.usf"), TEXT("MainCS"), SF_Compute);

void AddFluid2DDensityPasses(FRDGBuilder& Graph, const FSceneView& View, FSceneUniformBuffer& Uniforms, FRDGTextureRef Field,
	const FNSFluidConfig& Config, FVector2f Origin, float StepTime, const TArray<FFluid2DDensitySource>& Sources)
{
	const FIntVector Resolution = Field->Desc.GetSize();
	const float Cell = Config.WorldSize / Resolution.X;
	const FVector GridOrigin(Origin.X, Origin.Y, Config.Fluid2DLevel);
	if (Cell <= 0)
	{
		return;
	}

	for (const FFluid2DDensitySource& Source : Sources)
	{
		const bool bImpulse = Source.Mode == uint32(EFluid2DDensityInjectionMode::Impulse);
		if (!Source.Proxy || (bImpulse && *Source.Consumed == Source.Serial))
		{
			continue;
		}

		FTransform Box = Source.Transform;
		Box.SetScale3D(Box.GetScale3D() * Source.Extent);
		const FBox Bounds = FBox(-FVector::OneVector, FVector::OneVector).TransformBy(Box);
		if (GridOrigin.Z < Bounds.Min.Z || GridOrigin.Z > Bounds.Max.Z)
		{
			continue;
		}
		const FVector Min = (Bounds.Min - GridOrigin) / Cell;
		const FVector Max = (Bounds.Max - GridOrigin) / Cell;
		FIntVector Start(0), Size(1);
		for (int32 Axis = 0; Axis < 2; ++Axis)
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
			UE_LOG(LogFluid2DDensity, VeryVerbose, TEXT("Volume material unavailable"));
			continue;
		}
		// 请求材质着色器，等待编辑器完成按需编译。
		FMaterialShaderTypes Types;
		Types.AddShaderType<FFluid2DDensityMaterialCS>();
		FMaterialShaders Shaders;
		TShaderRef<FFluid2DDensityMaterialCS> Shader;
		if (!Material->TryGetShaders(Types, nullptr, Shaders) || !Shaders.TryGetComputeShader(Shader))
		{
			UE_LOG(LogFluid2DDensity, VeryVerbose, TEXT("Material shader unavailable"));
			continue;
		}

		auto* Params = Graph.AllocParameters<FFluid2DDensityMaterialCS::FParameters>();
		// 注入体没有图元，使用场景 uniform buffer 提供视图参数
		Params->Scene = Uniforms.GetBuffer(Graph);
		Params->Fluid2DWorldToBox = FMatrix44f(Box.ToInverseMatrixWithScale());
		Params->Fluid2DBoxToWorld = FMatrix44f(Box.ToMatrixWithScale());
		Params->Fluid2DGridOrigin = FVector3f(GridOrigin);
		Params->Fluid2DCellSize = FVector3f(Cell, Cell, 0);
		Params->Fluid2DStart = Start;
		Params->Fluid2DSize = Size;
		Params->Fluid2DSettings = FVector4f(Source.Rate, Source.Fade, StepTime, FMath::Clamp(Config.MaxDensity, 0.f, 65000.f));
		Params->Fluid2DMode = Source.Mode;
		Params->Fluid2DOutput = Graph.CreateUAV(Field);
		const FIntVector Groups = FComputeShaderUtils::GetGroupCount(Size, FIntVector(8, 8, 1));
		UE_LOG(LogFluid2DDensity, VeryVerbose, TEXT("Density dispatch %dx%d"), Size.X, Size.Y);
		Graph.AddPass(RDG_EVENT_NAME("Fluid2D.NS.Density %dx%d", Size.X, Size.Y), Params,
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
