// Copyright Epic Games, Inc. All Rights Reserved.

#include "Fluid2DInteractionComponent.h"
#include "Fluid2DSubsystem.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#if WITH_EDITOR
#include "Editor.h"
#include "EditorViewportClient.h"
#endif

#if ENABLE_DRAW_DEBUG
static TAutoConsoleVariable<int32> CVarFluid2DDrawDebug(
	TEXT("r.Fluid2D.DrawDebug"), 0,
	TEXT("Fluid2D interaction sources: -1 hidden, 0 editor only, 1 editor and game."));

static bool ShouldDrawFluid2DInteraction(const UWorld* World)
{
	const int32 Mode = CVarFluid2DDrawDebug.GetValueOnGameThread();
	if (!IsValid(World) || Mode < 0)
	{
		return false;
	}
#if WITH_EDITOR
	if (World->WorldType == EWorldType::Editor || World->WorldType == EWorldType::EditorPreview)
	{
		// 同一世界的所有视口共用调试线，游戏视图开启时统一隐藏。
		if (GEditor)
		{
			for (const FEditorViewportClient* Client : GEditor->GetAllViewportClients())
			{
				if (Client && Client->GetWorld() == World && Client->IsInGameView())
				{
					return false;
				}
			}
		}
		return true;
	}
#endif
	return Mode > 0 && World->IsGameWorld();
}
#endif

UFluid2DInteractionComponent::UFluid2DInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
#if WITH_EDITOR
	bTickInEditor = true;
#endif
	bAutoActivate = true;
	bIsInteractionUseful = false;
}

void UFluid2DInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	LastPosition = GetComponentLocation();
	RegisterWithSubsystem();
}

void UFluid2DInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterFromSubsystem();
	Super::EndPlay(EndPlayReason);
}

void UFluid2DInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if WITH_EDITOR
	if (!GetWorld()->IsGameWorld())
	{
#if ENABLE_DRAW_DEBUG
		if (bEnableInteraction && ShouldDrawFluid2DInteraction(GetWorld()))
		{
			DrawDebug();
		}
#endif
		return;
	}
#endif

	if (!bEnableInteraction || DeltaTime <= SMALL_NUMBER)
	{
		bIsInteractionUseful = false;
		LastPosition = GetComponentLocation();
		return;
	}

	UpdateInteraction(DeltaTime);

#if ENABLE_DRAW_DEBUG
	if (ShouldDrawFluid2DInteraction(GetWorld()))
	{
		DrawDebug();
	}
#endif

	LastPosition = GetComponentLocation();
}

void UFluid2DInteractionComponent::DrawDebug(float Lifetime) const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!IsValid(World) || !bEnableInteraction || Radius <= 0.f)
	{
		return;
	}

	const bool bPreview = !World->IsGameWorld();
	const bool bActiveSource = bPreview || IsInteractionUseful();
	const FColor Color = bActiveSource ? FColor::Orange : FColor(128, 128, 128);
	const FVector Center = GetComponentLocation();
	auto Circle = [&](const FVector& Origin, float R)
	{
		if (R > 0.f)
		{
			DrawDebugCircle(World, Origin, R, 48, Color, false, Lifetime, SDPG_Foreground, 2.f,
				FVector::ForwardVector, FVector::RightVector, false);
		}
	};

	if (ShapeType == ESourceShapeType::Ring && Width > 0.f)
	{
		Circle(Center, Radius - Width);
		Circle(Center, Radius + Width);
	}
	else if (ShapeType == ESourceShapeType::CapsuleSegment)
	{
		// 固定线段胶囊：两端各画一个半径圆，再连两条侧边；半长为 0 时就是一个圆。
		const FVector2D Axis = CapsuleHalfLength > 0.f ? GetCapsuleAxis() : FVector2D::ZeroVector;
		if (Axis.IsNearlyZero())
		{
			Circle(Center, Radius);
		}
		else
		{
			const FVector Extent(Axis * CapsuleHalfLength, 0);
			const FVector Start = Center - Extent;
			const FVector End = Center + Extent;
			const FVector Side = FVector::CrossProduct(FVector::UpVector, FVector(Axis, 0)) * Radius;
			Circle(Start, Radius);
			Circle(End, Radius);
			DrawDebugLine(World, Start + Side, End + Side, Color, false, Lifetime, SDPG_Foreground, 2.f);
			DrawDebugLine(World, Start - Side, End - Side, Color, false, Lifetime, SDPG_Foreground, 2.f);
			// 圆心连线，便于看清胶囊朝向。
			DrawDebugLine(World, Start, End, Color, false, Lifetime, SDPG_Foreground, 1.f);
		}
	}
	else
	{
		Circle(Center, Radius);
		if (ShapeType == ESourceShapeType::Capsule && !bPreview && bActiveSource)
		{
			const FVector Previous(CurrentInteractionData.PrevPosition, Center.Z);
			const FVector Axis = (Center - Previous).GetSafeNormal2D();
			if (!Axis.IsNearlyZero())
			{
				const FVector Side = FVector::CrossProduct(FVector::UpVector, Axis) * Radius;
				Circle(Previous, Radius);
				DrawDebugLine(World, Previous + Side, Center + Side, Color, false, Lifetime, SDPG_Foreground, 2.f);
				DrawDebugLine(World, Previous - Side, Center - Side, Color, false, Lifetime, SDPG_Foreground, 2.f);
			}
		}
	}
	if (!bActiveSource)
	{
		return;
	}

	auto Arrow = [&](const FVector& Start, const FVector& Delta, FColor ArrowColor)
	{
		if (!Delta.IsNearlyZero())
		{
			DrawDebugDirectionalArrow(World, Start, Start + Delta, FMath::Min(16.f, Radius * 0.2f),
				ArrowColor, false, Lifetime, SDPG_Foreground, 2.f);
		}
	};
	if (EmissionType == ESourceEmissionType::Directional)
	{
		// 预览时没有运动数据，只显示显式指定的方向。
		const FVector2D Direction = bPreview
			? (bCustomDirection ? CustomDirection.GetSafeNormal() : FVector2D::ZeroVector)
			: CurrentInteractionData.ForceDirection;
		Arrow(Center, FVector(Direction, 0) * Radius * FMath::Sign(DirectionalStrength), FColor::Cyan);
		return;
	}

	const bool bVortex = EmissionType == ESourceEmissionType::Vortex;
	const float Sign = FMath::Sign(bVortex ? VortexStrength : OmniStrength);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FVector Radial = FVector::ForwardVector.RotateAngleAxis(Index * 45.f, FVector::UpVector);
		const FVector Direction = bVortex ? FVector::CrossProduct(FVector::UpVector, Radial) : Radial;
		const FVector Delta = Direction * (Radius * 0.35f * Sign);
		const float Distance = ShapeType == ESourceShapeType::Ring ? Radius : Radius * 0.6f;
		Arrow(Center + Radial * Distance - Delta * 0.5, Delta, bVortex ? FColor::Green : FColor::Cyan);
	}
#endif
}

void UFluid2DInteractionComponent::RegisterWithSubsystem()
{
	if (UFluid2DSubsystem* Fluid2DSys = GetFluid2DSubsystem())
	{
		Fluid2DSys->RegisterInteractionComponent(this);
	}
}

void UFluid2DInteractionComponent::UnregisterFromSubsystem()
{
	if (UFluid2DSubsystem* Fluid2DSys = GetFluid2DSubsystem())
	{
		Fluid2DSys->UnregisterInteractionComponent(this);
	}
}

FVector2D UFluid2DInteractionComponent::GetCapsuleAxis() const
{
	if (bCustomDirection)
	{
		const FVector2D Custom = CustomDirection.GetSafeNormal();
		if (!Custom.IsNearlyZero())
		{
			return Custom;
		}
	}

	const FTransform& Transform = GetComponentTransform();
	// 优先用 Forward 的平面投影：站立角色即身体朝向，跌倒后仍大致沿身体长轴。
	FVector2D Axis(Transform.GetUnitAxis(EAxis::X));
	if (Axis.SizeSquared() < FMath::Square(0.1f))
	{
		// Forward 接近竖直（例如躺倒的 Actor）时改用 Up 的平面投影。
		Axis = FVector2D(Transform.GetUnitAxis(EAxis::Z));
	}
	if (Axis.SizeSquared() < KINDA_SMALL_NUMBER)
	{
		Axis = FVector2D(Transform.GetUnitAxis(EAxis::Y));
	}
	return Axis.GetSafeNormal();
}

UE_DISABLE_OPTIMIZATION_SHIP
void UFluid2DInteractionComponent::UpdateInteraction(float DeltaTime)
{
	FVector CurrentPosition = GetComponentLocation();
	FVector CurrentVelocity = (CurrentPosition - LastPosition) / DeltaTime;
	bool bIsSubmerged = IsSubmergedAt(CurrentPosition);

	// Continuous wave generation
	if (bIsSubmerged)
	{
		// Compare against the local flow velocity: an object drifting with the current should
		// not spawn wakes, only motion relative to the water surface should.
		FVector2D Velocity2D(CurrentVelocity.X, CurrentVelocity.Y);
		FVector2D FlowVelocity2D = FVector2D::ZeroVector;
		if (UFluid2DSubsystem* Fluid2DSys = GetFluid2DSubsystem())
		{
			FlowVelocity2D = Fluid2DSys->GetFlowVelocityAt(CurrentPosition, GetFlowSolverType(Fluid2DSys));
		}
		const FVector2D RelativeVelocity2D = Velocity2D - FlowVelocity2D;
		const float NewComponentVelocity = RelativeVelocity2D.Size();

		if (!bUseComponentVelocity || bUseComponentVelocity && NewComponentVelocity > MinSpeedForInteraction)
		{
			bIsInteractionUseful = true;

			CurrentInteractionData.Position = FVector2D(CurrentPosition.X, CurrentPosition.Y);
			CurrentInteractionData.PrevPosition = FVector2D(LastPosition.X, LastPosition.Y);
			// 固定线段胶囊始终居中于当前位置；其它形状线段退化为质点，避免着色器读到旧线段。
			const FVector2D SegmentExtent = ShapeType == ESourceShapeType::CapsuleSegment
				? GetCapsuleAxis() * FMath::Max(CapsuleHalfLength, 0.f)
				: FVector2D::ZeroVector;
			CurrentInteractionData.SegmentStart = CurrentInteractionData.Position - SegmentExtent;
			CurrentInteractionData.SegmentEnd = CurrentInteractionData.Position + SegmentExtent;
			CurrentInteractionData.ForceDirection = bCustomDirection ? CustomDirection.GetSafeNormal() : RelativeVelocity2D.GetSafeNormal();
			CurrentInteractionData.RadiusParameter = FVector2D(Radius, Width);
			float DirectionalStrengthFactor = bUseComponentVelocity ? NewComponentVelocity : 1.0f;
			CurrentInteractionData.StrengthParameter = FVector(DirectionalStrength * DirectionalStrengthFactor, OmniStrength, VortexStrength);
			CurrentInteractionData.HeightIntensity = HeightIntensity;
			CurrentInteractionData.PowerFalloff = PowerFalloff;
			CurrentInteractionData.ShapeType = ShapeType;
			CurrentInteractionData.EmissionType = EmissionType;
			CurrentInteractionData.TargetSolverTypes = TargetSolverTypes;
		}
		else
		{
			bIsInteractionUseful = false;
		}
	}
	else
	{
		bIsInteractionUseful = false;
	}
}

bool UFluid2DInteractionComponent::IsSubmergedIn(EFluidSolverType SolverType) const
{
	const UFluid2DSubsystem* Fluid2DSys = GetFluid2DSubsystem();
	if (!Fluid2DSys || !Fluid2DSys->IsSolverTypeEnabled(SolverType))
	{
		return false;
	}

	return GetComponentLocation().Z < Fluid2DSys->GetFluidLevel(SolverType);
}

bool UFluid2DInteractionComponent::IsSubmerged() const
{
	return IsSubmergedAt(GetComponentLocation());
}

bool UFluid2DInteractionComponent::IsSubmergedAt(const FVector& CurrentPosition) const
{
	const UFluid2DSubsystem* Fluid2DSys = GetFluid2DSubsystem();
	if (!Fluid2DSys)
	{
		return CurrentPosition.Z < 0;
	}

	if (TargetSolverTypes.Num() == 0)
	{
		for (int32 SolverIndex = 0; SolverIndex < Fluid2DSolverType::Count; ++SolverIndex)
		{
			const EFluidSolverType SolverType = Fluid2DSolverType::FromIndex(SolverIndex);
			if (Fluid2DSys->IsSolverTypeEnabled(SolverType) && CurrentPosition.Z < Fluid2DSys->GetFluidLevel(SolverType))
			{
				return true;
			}
		}
		return false;
	}

	for (const EFluidSolverType SolverType : TargetSolverTypes)
	{
		if (Fluid2DSys->IsSolverTypeEnabled(SolverType) && CurrentPosition.Z < Fluid2DSys->GetFluidLevel(SolverType))
		{
			return true;
		}
	}
	return false;
}
UE_ENABLE_OPTIMIZATION_SHIP

EFluidSolverType UFluid2DInteractionComponent::GetFlowSolverType(const UFluid2DSubsystem* Fluid2DSys) const
{
	if (Fluid2DSys)
	{
		for (int32 SolverIndex = 0; SolverIndex < Fluid2DSolverType::Count; ++SolverIndex)
		{
			const EFluidSolverType Candidate = Fluid2DSolverType::FromIndex(SolverIndex);
			if (TargetSolverTypes.Contains(Candidate) && Fluid2DSys->IsSolverTypeEnabled(Candidate))
			{
				return Candidate;
			}
		}

		return Fluid2DSys->FluidConfig.GetPrimarySolverType();
	}

	return EFluidSolverType::ShallowWater;
}

UFluid2DSubsystem* UFluid2DInteractionComponent::GetFluid2DSubsystem() const
{
	if (UWorld* World = GetWorld())
	{
		return World->GetSubsystem<UFluid2DSubsystem>();
	}
	return nullptr;
}
