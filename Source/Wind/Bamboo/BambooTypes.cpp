// Copyright Epic Games, Inc. All Rights Reserved.

#include "BambooTypes.h"

#include "Algo/BinarySearch.h"
#include "ProceduralMeshComponent.h"
#include "CompGeom/Delaunay2.h"

namespace
{
	constexpr float CentimetresPerMetre = 100.0f;

	// 以下常数取自 Blender 参考脚本，长度单位已换算到厘米
	constexpr float SecondaryCollarStrength = 0.018f;
	constexpr float SecondaryCollarWidth = 3.8f;
	constexpr float OrganicPrimary = 0.012f;
	constexpr float OrganicSecondary = 0.006f;
	constexpr float WobblePrimary = 0.003f;
	constexpr float WobbleSecondary = 0.002f;
	constexpr float MinInnerRadius = 0.6f;
	constexpr float CoreDiaphragmThickness = 0.12f;
	constexpr float MinEdgeDiaphragmThickness = 0.25f;
	constexpr float MaxEdgeDiaphragmThickness = 0.6f;

	/** 封口环上相邻两点的焊接容差（厘米）：同一条网格边上的交点会合并成同一个点。 */
	constexpr float CapWeldTolerance = 0.01f;

	/** 节环附近的加密采样偏移（相对节点高度）。 */
	constexpr float CollarSampleOffsets[] = { -5.5f, -3.5f, -1.8f, -0.8f, 0.0f, 0.8f, 1.8f, 3.5f, 5.5f };

	/** 用两侧差分求半径的纵向斜率，让法线贴合节环的隆起。 */
	constexpr float SlopeSampleStep = 0.05f;

	/** 采样去重的最小间距。 */
	constexpr float MinRingSpacing = 0.01f;

	float ToMetres(float Centimetres)
	{
		return Centimetres / CentimetresPerMetre;
	}

	/** 让机器做出的圆柱不那么完美：只由角度与绝对高度决定，砍断后依然接得上。 */
	float AngularWobble(float Angle, float Height)
	{
		const float HeightMetres = ToMetres(Height);
		return 1.0f
			+ WobblePrimary * FMath::Sin(3.0f * Angle + HeightMetres * 1.4f)
			+ WobbleSecondary * FMath::Sin(7.0f * Angle - HeightMetres * 0.8f);
	}

	float RadiusSlope(const FBambooStalkParams& Params, float Height)
	{
		const float Lower = FBambooGeometry::RadiusAtHeight(Params, Height - SlopeSampleStep);
		const float Upper = FBambooGeometry::RadiusAtHeight(Params, Height + SlopeSampleStep);
		return (Upper - Lower) / (2.0f * SlopeSampleStep);
	}

	float DiaphragmThicknessAtRadius(float RadialAlpha, float WallThickness)
	{
		const float ClampedAlpha = FMath::Clamp(RadialAlpha, 0.0f, 1.0f);
		const float SmoothAlpha = ClampedAlpha * ClampedAlpha * (3.0f - 2.0f * ClampedAlpha);
		const float EdgeThickness = FMath::Clamp(WallThickness * 0.75f,
			MinEdgeDiaphragmThickness, MaxEdgeDiaphragmThickness);
		return FMath::Lerp(CoreDiaphragmThickness, EdgeThickness, SmoothAlpha);
	}

	/**
	 * 纵向采样高度，与参考脚本一致：整根竹子等距采样，再在节环附近加密。
	 * 采样只取决于绝对高度，所以相邻两段在切口处的边界能对上。
	 */
	void BuildProfileHeights(const FBambooStalkParams& Params, float BottomHeight, float TopHeight, TArray<float>& OutHeights)
	{
		OutHeights.Reset();
		OutHeights.Add(BottomHeight);
		OutHeights.Add(TopHeight);

		const int32 Bays = FMath::Max(Params.NodeCount, 1);
		const int32 StepsPerBay = FMath::Max(Params.StepsPerBay, 1);
		const int32 StepCount = Bays * StepsPerBay;

		for (int32 Step = 1; Step < StepCount; ++Step)
		{
			const float Height = Params.Height * static_cast<float>(Step) / static_cast<float>(StepCount);
			if (Height > BottomHeight && Height < TopHeight)
			{
				OutHeights.Add(Height);
			}
		}

		const float BayHeight = Params.Height / static_cast<float>(Bays);
		for (int32 NodeIndex = 1; NodeIndex < Bays; ++NodeIndex)
		{
			const float NodeHeight = BayHeight * static_cast<float>(NodeIndex);
			for (const float Offset : CollarSampleOffsets)
			{
				const float Height = NodeHeight + Offset;
				if (Height > BottomHeight && Height < TopHeight)
				{
					OutHeights.Add(Height);
				}
			}
		}

		OutHeights.Sort();

		// 去掉几乎重合的采样，避免出现退化三角形
		for (int32 Index = OutHeights.Num() - 1; Index > 0; --Index)
		{
			if (OutHeights[Index] - OutHeights[Index - 1] < MinRingSpacing)
			{
				OutHeights.RemoveAt(Index);
			}
		}
	}

	/** 闭合网格的有符号体积（散度定理），封闭与绕向一致时符号才稳定。 */
	double SignedVolume(const TArray<FVector>& Vertices, const TArray<int32>& Triangles)
	{
		double Signed = 0.0;
		for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
		{
			const FVector& A = Vertices[Triangles[Index]];
			const FVector& B = Vertices[Triangles[Index + 1]];
			const FVector& C = Vertices[Triangles[Index + 2]];
			Signed += static_cast<double>(FVector::DotProduct(A, FVector::CrossProduct(B, C)));
		}
		return Signed;
	}

	int32 PushVertex(FBambooMeshSection& Section, const FVector& Position, const FVector& Normal, const FVector& Tangent, const FVector2D& UV)
	{
		Section.Vertices.Add(Position);
		Section.Normals.Add(Normal);
		Section.TangentX.Add(Tangent);
		Section.UVs.Add(UV);
		return Section.Vertices.Num() - 1;
	}

	/** 按 UE 的正面约定（cross(V1-V0, V2-V0) = -Normal）展开一个四边形。 */
	void PushQuad(FBambooMeshSection& Section, int32 V0, int32 V1, int32 V2, int32 V3)
	{
		auto PushTriangleIfNonDegenerate = [&Section](int32 A, int32 B, int32 C)
		{
			const FVector Cross = FVector::CrossProduct(
				Section.Vertices[B] - Section.Vertices[A],
				Section.Vertices[C] - Section.Vertices[A]);
			if (Cross.SizeSquared() > SMALL_NUMBER)
			{
				Section.Triangles.Add(A);
				Section.Triangles.Add(B);
				Section.Triangles.Add(C);
			}
		};

		PushTriangleIfNonDegenerate(V0, V1, V3);
		PushTriangleIfNonDegenerate(V1, V2, V3);
	}

	/**
	 * 展开一个三角形，绕向按 UE 的正面约定对齐到 FaceNormal。
	 * 退化三角形也照发：裁剪出来的面靠“每条边都用满两次”保持闭合，丢掉退化片会留下针眼大的洞。
	 */
	void PushTriangleOriented(FBambooMeshSection& Section, int32 A, int32 B, int32 C, const FVector& FaceNormal)
	{
		const FVector Cross = FVector::CrossProduct(
			Section.Vertices[B] - Section.Vertices[A],
			Section.Vertices[C] - Section.Vertices[A]);
		if (FVector::DotProduct(Cross, FaceNormal) > 0.0f)
		{
			Swap(B, C);
		}

		Section.Triangles.Add(A);
		Section.Triangles.Add(B);
		Section.Triangles.Add(C);
	}

	/** 展开一个四边形；顶点顺序可以随意，会按 FaceNormal 自动对齐绕向。 */
	void PushQuadOriented(FBambooMeshSection& Section, int32 V0, int32 V1, int32 V2, int32 V3, const FVector& FaceNormal)
	{
		PushTriangleOriented(Section, V0, V1, V2, FaceNormal);
		PushTriangleOriented(Section, V0, V2, V3, FaceNormal);
	}

	constexpr double InnerRimUV = 0.44;
	/** 平面投影后的有符号面积：正数表示逆时针。 */
	float SignedArea2D(const TArray<FVector2D>& Points, const TArray<int32>& Loop)
	{
		float Area = 0.0f;
		for (int32 Index = 0; Index < Loop.Num(); ++Index)
		{
			const FVector2D& Current = Points[Loop[Index]];
			const FVector2D& Next = Points[Loop[(Index + 1) % Loop.Num()]];
			Area += Current.X * Next.Y - Next.X * Current.Y;
		}
		return Area * 0.5f;
	}

	bool IsInsidePolygon2D(const FVector2D& Point, const TArray<FVector2D>& Points, const TArray<int32>& Loop)
	{
		bool bInside = false;
		for (int32 Index = 0, Previous = Loop.Num() - 1; Index < Loop.Num(); Previous = Index++)
		{
			const FVector2D& Current = Points[Loop[Index]];
			const FVector2D& Last = Points[Loop[Previous]];
			if ((Current.Y > Point.Y) != (Last.Y > Point.Y)
				&& Point.X < (Last.X - Current.X) * (Point.Y - Current.Y) / (Last.Y - Current.Y) + Current.X)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}

	/** 裁剪时在平面上留下的一条有向线段，首尾相接就串成封口环。 */
	struct FBambooCapSegment
	{
		int32 From = INDEX_NONE;
		int32 To = INDEX_NONE;
	};

	/** 有向线段必须闭合。忽略断开的内环会把空腔错误地填满。 */
	bool BuildCapLoops(const TArray<FBambooCapSegment>& Segments, TArray<TArray<int32>>& OutLoops)
	{
		TMap<int32, TArray<int32>> SegmentsByStart;
		for (int32 Index = 0; Index < Segments.Num(); ++Index)
		{
			SegmentsByStart.FindOrAdd(Segments[Index].From).Add(Index);
		}

		TArray<bool> bUsed;
		bUsed.Init(false, Segments.Num());

		for (int32 Start = 0; Start < Segments.Num(); ++Start)
		{
			if (bUsed[Start])
			{
				continue;
			}

			const int32 FirstPoint = Segments[Start].From;
			TArray<int32> Loop;
			int32 SegmentIndex = Start;
			while (true)
			{
				bUsed[SegmentIndex] = true;
				Loop.Add(Segments[SegmentIndex].From);

				const int32 NextPoint = Segments[SegmentIndex].To;
				if (NextPoint == FirstPoint)
				{
					break;
				}

				int32 NextSegment = INDEX_NONE;
				if (const TArray<int32>* Candidates = SegmentsByStart.Find(NextPoint))
				{
					for (const int32 Candidate : *Candidates)
					{
						if (!bUsed[Candidate])
						{
							NextSegment = Candidate;
							break;
						}
					}
				}
				if (NextSegment == INDEX_NONE)
				{
					return false;
				}
				SegmentIndex = NextSegment;
			}

			if (Loop.Num() >= 3)
			{
				OutLoops.Add(MoveTemp(Loop));
			}
		}
		return true;
	}

	/** 隔膜半径方向上的一圈：半径、半厚，以及上下表面在此处的斜率（d半厚/d半径，法线要用）。 */
	struct FBambooDiaphragmRing
	{
		float Radius = 0.0f;
		float HalfHeight = 0.0f;
		float Slope = 0.0f;
	};

	/**
	 * 隔膜的径向轮廓：中间平坦（厚度从轴心向外一点点变厚），靠内壁的一段用圆弧倒角抬起来，
	 * 最后一圈切线竖直，正好融进内壁，接口处因此是圆滑的过渡而不是一道直角。
	 */
	void BuildDiaphragmRings(float EdgeRadius, float WallThickness, float FilletRadius, TArray<FBambooDiaphragmRing>& OutRings)
	{
		constexpr int32 FlatSteps = 4;
		constexpr int32 FilletSteps = 8;

		const float Fillet = FMath::Clamp(FilletRadius, 0.0f, EdgeRadius * 0.45f);
		const float FlatEnd = EdgeRadius - Fillet;

		TArray<float> Radii;
		Radii.Reserve(FlatSteps + FilletSteps);
		for (int32 Step = 1; Step <= FlatSteps; ++Step)
		{
			Radii.Add(FlatEnd * static_cast<float>(Step) / static_cast<float>(FlatSteps));
		}
		for (int32 Step = 1; Fillet > KINDA_SMALL_NUMBER && Step <= FilletSteps; ++Step)
		{
			Radii.Add(FlatEnd + Fillet * static_cast<float>(Step) / FilletSteps);
		}

		// 圆弧起点的抬升量：0 到 Fillet，末尾切线竖直
		auto RiseAt = [FlatEnd, Fillet](float Radius) -> float
		{
			if (Fillet <= KINDA_SMALL_NUMBER || Radius <= FlatEnd)
			{
				return 0.0f;
			}
			const float Delta = FMath::Min(Radius - FlatEnd, Fillet);
			return Fillet - FMath::Sqrt(FMath::Max(Fillet * Fillet - Delta * Delta, 0.0f));
		};

		auto HalfHeightAt = [EdgeRadius, WallThickness, &RiseAt](float Radius) -> float
		{
			return DiaphragmThicknessAtRadius(Radius / EdgeRadius, WallThickness) * 0.5f + RiseAt(Radius);
		};

		OutRings.Reset();
		OutRings.Reserve(Radii.Num() + 1);

		FBambooDiaphragmRing Center;
		Center.Radius = 0.0f;
		Center.HalfHeight = HalfHeightAt(0.0f);
		OutRings.Add(Center);

		for (const float Radius : Radii)
		{
			FBambooDiaphragmRing Ring;
			Ring.Radius = Radius;
			Ring.HalfHeight = HalfHeightAt(Radius);
			OutRings.Add(Ring);
		}

		// 斜率用相邻半径差分；倒角段很陡，法线才跟得上圆弧
		const float SlopeStep = FMath::Max(EdgeRadius, 1.0f) * 0.02f;
		for (FBambooDiaphragmRing& Ring : OutRings)
		{
			const float Lower = FMath::Max(Ring.Radius - SlopeStep, 0.0f);
			const float Upper = FMath::Min(Ring.Radius + SlopeStep, EdgeRadius);
			const float DeltaRadius = Upper - Lower;
			Ring.Slope = DeltaRadius > KINDA_SMALL_NUMBER
				? (HalfHeightAt(Upper) - HalfHeightAt(Lower)) / DeltaRadius
				: 0.0f;
		}
	}

	/**
	 * 节内隔膜：夹在节高度上的一块薄盘，中心薄、贴内壁处厚，并在内壁一侧用圆弧倒角收口。
	 * 这里只负责把完整的薄盘生成出来，斜切面交给 ClipByPlane 去切。
	 *
	 * 隔膜与内壁共用同一半径，交界处的圆盘 UV 半径相同。
	 * 管壁断面环仍使用同一张贴图的 0.44..0.5。
	 */
	void AddDiaphragm(FBambooMeshSection& Section, int32 Sides, float EdgeRadius,
		float WallThickness, float NodeHeight, float FilletRadius,
		const FBambooMeshSection& InnerWall, const TArray<float>& Heights)
	{
		TArray<FBambooDiaphragmRing> Rings;
		BuildDiaphragmRings(EdgeRadius, WallThickness, FilletRadius, Rings);
		if (Rings.Num() < 2 || Sides < 3)
		{
			return;
		}

		// 上表面朝上、下表面朝下；轴心是单独一个顶点，外圈逐环加密
		TArray<TArray<int32>> UpperRings;
		TArray<TArray<int32>> LowerRings;
		UpperRings.SetNum(Rings.Num());
		LowerRings.SetNum(Rings.Num());

		// 从内壁实际网格插值上下两侧的法线，避免节环隆起处出现明暗断层。
		auto WallNormal = [&](float Height, int32 Side)
		{
			const int32 High = FMath::Clamp(Algo::LowerBound(Heights, Height), 1, Heights.Num() - 1);
			const float Alpha = FMath::Clamp((Height - Heights[High - 1]) / (Heights[High] - Heights[High - 1]), 0.f, 1.f);
			const int32 Stride = Sides + 1;
			return FMath::Lerp(InnerWall.Normals[(High - 1) * Stride + Side],
				InnerWall.Normals[High * Stride + Side], Alpha).GetSafeNormal();
		};

		const float Fillet = FMath::Clamp(FilletRadius, 0.f, EdgeRadius * 0.45f);
		for (int32 RingIndex = 0; RingIndex < Rings.Num(); ++RingIndex)
		{
			const FBambooDiaphragmRing& Ring = Rings[RingIndex];
			const int32 RingSides = RingIndex == 0 ? 1 : Sides;
			const float Blend = Fillet > KINDA_SMALL_NUMBER
				? FMath::SmoothStep(EdgeRadius - Fillet, EdgeRadius - Fillet * 0.12f, Ring.Radius) : 0.f;

			for (int32 SideIndex = 0; SideIndex < RingSides; ++SideIndex)
			{
				const float Angle = 2.0f * UE_PI * static_cast<float>(SideIndex) / static_cast<float>(Sides);
				const float CosAngle = FMath::Cos(Angle);
				const float SinAngle = FMath::Sin(Angle);
				const FVector Radial(CosAngle, SinAngle, 0.0f);
				const FVector2D UV = FVector2D(0.5, 0.5) + FVector2D(CosAngle, SinAngle)
					* (InnerRimUV * Ring.Radius / EdgeRadius);
				const FVector Center(Ring.Radius * CosAngle, Ring.Radius * SinAngle, NodeHeight);

				// 切线随法线一起弯曲，避免倒角处固定的 X 轴与法线平行。
				auto AddSurfaceVertex = [&](double Sign)
				{
					const FVector Axis = Sign * FVector::UpVector;
					const FVector Position = Center + Axis * Ring.HalfHeight;
					const FVector Normal = FMath::Lerp((Axis - Ring.Slope * Radial).GetSafeNormal(),
						WallNormal(Position.Z, SideIndex), Blend).GetSafeNormal();
					const FVector Tangent = FQuat::FindBetweenNormals(Axis, Normal).RotateVector(Sign * FVector::XAxisVector);
					return PushVertex(Section, Position, Normal, Tangent, UV);
				};
				UpperRings[RingIndex].Add(AddSurfaceVertex(1.0));
				LowerRings[RingIndex].Add(AddSurfaceVertex(-1.0));
			}
		}

		for (int32 RingIndex = 0; RingIndex + 1 < Rings.Num(); ++RingIndex)
		{
			const TArray<int32>& UpperInner = UpperRings[RingIndex];
			const TArray<int32>& UpperOuter = UpperRings[RingIndex + 1];
			const TArray<int32>& LowerInner = LowerRings[RingIndex];
			const TArray<int32>& LowerOuter = LowerRings[RingIndex + 1];

			for (int32 SideIndex = 0; SideIndex < Sides; ++SideIndex)
			{
				const int32 NextSide = (SideIndex + 1) % Sides;
				if (UpperInner.Num() == 1)
				{
					// 轴心到第一圈：扇形
					PushTriangleOriented(Section, UpperInner[0], UpperOuter[SideIndex], UpperOuter[NextSide], FVector::UpVector);
					PushTriangleOriented(Section, LowerInner[0], LowerOuter[SideIndex], LowerOuter[NextSide], -FVector::UpVector);
					continue;
				}

				const FVector UpperNormal = (Section.Normals[UpperInner[SideIndex]] + Section.Normals[UpperOuter[SideIndex]]
					+ Section.Normals[UpperOuter[NextSide]] + Section.Normals[UpperInner[NextSide]]).GetSafeNormal();
				const FVector LowerNormal = (Section.Normals[LowerInner[SideIndex]] + Section.Normals[LowerOuter[SideIndex]]
					+ Section.Normals[LowerOuter[NextSide]] + Section.Normals[LowerInner[NextSide]]).GetSafeNormal();

				PushQuadOriented(Section, UpperInner[SideIndex], UpperOuter[SideIndex], UpperOuter[NextSide], UpperInner[NextSide], UpperNormal);
				PushQuadOriented(Section, LowerInner[SideIndex], LowerOuter[SideIndex], LowerOuter[NextSide], LowerInner[NextSide], LowerNormal);
			}
		}

		// 最外圈的立边：埋在竹壁里，把上下表面封成一块闭合的薄盘
		const TArray<int32>& UpperEdge = UpperRings.Last();
		const TArray<int32>& LowerEdge = LowerRings.Last();
		for (int32 SideIndex = 0; SideIndex < Sides; ++SideIndex)
		{
			const int32 NextSide = (SideIndex + 1) % Sides;
			const float MiddleAngle = 2.0f * UE_PI * (static_cast<float>(SideIndex) + 0.5f) / static_cast<float>(Sides);
			const FVector SideNormal(FMath::Cos(MiddleAngle), FMath::Sin(MiddleAngle), 0.0f);
			PushQuadOriented(Section, UpperEdge[SideIndex], UpperEdge[NextSide], LowerEdge[NextSide], LowerEdge[SideIndex], SideNormal);
		}
	}

}

FVector2D FBambooGeometry::CutFaceUV(float X, float Y, float OuterRadius)
{
	const float Scale = OuterRadius > KINDA_SMALL_NUMBER ? 0.5f / OuterRadius : 0.0f;
	return FVector2D(0.5f + X * Scale, 0.5f + Y * Scale);
}

float FBambooGeometry::NodeCollar(const FBambooStalkParams& Params, float Height)
{
	const int32 Bays = FMath::Max(Params.NodeCount, 0);
	if (Bays <= 1 || Params.Height <= KINDA_SMALL_NUMBER || Params.CollarStrength <= 0.0f)
	{
		return 0.0f;
	}

	const float BayHeight = Params.Height / static_cast<float>(Bays);
	const float HeightMetres = ToMetres(Height);
	const float PrimaryWidth = FMath::Max(Params.CollarWidth, 0.1f) / CentimetresPerMetre;

	float Collar = 0.0f;
	// 只有内部节点才有节环：根部与顶梢是竹子的两端
	for (int32 NodeIndex = 1; NodeIndex < Bays; ++NodeIndex)
	{
		const float Distance = HeightMetres - ToMetres(BayHeight * static_cast<float>(NodeIndex));
		Collar += Params.CollarStrength * FMath::Exp(-FMath::Square(Distance / PrimaryWidth));
		Collar += SecondaryCollarStrength * FMath::Exp(-FMath::Square(Distance / (SecondaryCollarWidth / CentimetresPerMetre)));
	}

	return Collar;
}

float FBambooGeometry::SurfaceRadius(const FBambooStalkParams& Params, float Height, float Angle)
{
	return RadiusAtHeight(Params, Height) * AngularWobble(Angle, Height);
}

float FBambooGeometry::RadiusAtHeight(const FBambooStalkParams& Params, float Height)
{
	if (Params.Height <= KINDA_SMALL_NUMBER)
	{
		return Params.BaseRadius;
	}

	const float Alpha = FMath::Clamp(Height / Params.Height, 0.0f, 1.0f);
	const float HeightMetres = ToMetres(Height);

	const float Taper = 1.0f - Params.TaperRatio * Alpha;
	const float Organic = 1.0f
		+ OrganicPrimary * FMath::Sin(HeightMetres * 2.7f)
		+ OrganicSecondary * FMath::Sin(HeightMetres * 7.1f);

	return Params.BaseRadius * Taper * Organic * (1.0f + NodeCollar(Params, Height));
}

void FBambooGeometry::GetPlaneHeightRange(const TArray<FBambooMeshSection>& Sections, const FBambooCutPlane& Plane,
	float& OutMinHeight, float& OutMaxHeight)
{
	float MinHeight = TNumericLimits<float>::Max();
	float MaxHeight = TNumericLimits<float>::Lowest();
	for (const FBambooMeshSection& Section : Sections)
	{
		for (const FVector& Vertex : Section.Vertices)
		{
			// 平面的高度只由水平位置决定，所以在顶点上取值就是它在整个竹筒上的极值
			const float Height = Plane.HeightAt(static_cast<float>(Vertex.X), static_cast<float>(Vertex.Y));
			MinHeight = FMath::Min(MinHeight, Height);
			MaxHeight = FMath::Max(MaxHeight, Height);
		}
	}

	if (MinHeight > MaxHeight)
	{
		MinHeight = Plane.AxisHeight();
		MaxHeight = MinHeight;
	}

	OutMinHeight = MinHeight;
	OutMaxHeight = MaxHeight;
}

void FBambooGeometry::BuildSection(const FBambooStalkParams& Params, float BottomHeight, float TopHeight,
	TArray<FBambooMeshSection>& OutSections, bool bSeparateDiaphragm)
{
	OutSections.Reset();
	OutSections.SetNum(bSeparateDiaphragm ? SectionDiaphragm + 1 : SectionCount);
	if (bSeparateDiaphragm)
	{
		OutSections[SectionDiaphragm].Color = FLinearColor::White;
	}
	OutSections[SectionOuterWall].Color = Params.OuterColor;
	OutSections[SectionInnerWall].Color = Params.InnerColor;
	OutSections[SectionCut].Color = Params.CutColor;

	if (TopHeight - BottomHeight <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const int32 Sides = FMath::Max(Params.SideCount, 3);
	const float WallThickness = FMath::Max(Params.WallThickness, 0.0f);
	float InnerRadius = FMath::Max(MinInnerRadius, Params.BaseRadius - WallThickness);

	// 管壁的 V 以节间为单位：V = 高度 / 节间高度，于是 V 取整正好落在每个节上，
	// 带节环细节的外壁贴图才能和几何的节环隆起对齐（贴图一个 V = 一个节间）
	const int32 Bays = FMath::Max(Params.NodeCount, 1);
	const float BayHeight = Params.Height / static_cast<float>(Bays);
	const float InvBayHeight = BayHeight > KINDA_SMALL_NUMBER ? 1.0f / BayHeight : 0.0f;

	TArray<float> RingHeights;
	BuildProfileHeights(Params, BottomHeight, TopHeight, RingHeights);
	if (RingHeights.Num() < 2)
	{
		return;
	}

	const int32 RingCount = RingHeights.Num();

	FBambooMeshSection& OuterSection = OutSections[SectionOuterWall];
	FBambooMeshSection& InnerSection = OutSections[SectionInnerWall];
	FBambooMeshSection& CutSection = OutSections[SectionCut];

	// 缝两侧位置和法线完全一致，分别采样 U=0 和 U=1，防止最后一个面反向跨越整张图。
	const int32 WallStride = Sides + 1;

	// 外壁：竹青。带一点点角度抖动，避免机械感
	for (int32 RingIndex = 0; RingIndex < RingCount; ++RingIndex)
	{
		const float Height = RingHeights[RingIndex];
		const float RingRadius = RadiusAtHeight(Params, Height);
		const float Slope = RadiusSlope(Params, Height);
		for (int32 SideIndex = 0; SideIndex <= Sides; ++SideIndex)
		{
			const float Angle = 2.0f * UE_PI * static_cast<float>(SideIndex % Sides) / static_cast<float>(Sides);
			const float CosAngle = FMath::Cos(Angle);
			const float SinAngle = FMath::Sin(Angle);
			const float Radius = RingRadius * AngularWobble(Angle, Height);
			// 全部外壁采样完成后再生成等径内壁，保证最窄处仍有焊接余量。
			InnerRadius = FMath::Min(InnerRadius, Radius - FMath::Min(4.f * CapWeldTolerance, Radius * 0.5f));


			PushVertex(OuterSection,
				FVector(CosAngle * Radius, SinAngle * Radius, Height),
				FVector(CosAngle, SinAngle, -Slope).GetSafeNormal(),
				FVector(-SinAngle, CosAngle, 0.0f),
				FVector2D(static_cast<float>(SideIndex) / static_cast<float>(Sides), Height * InvBayHeight));
		}
	}

	for (int32 RingIndex = 0; RingIndex + 1 < RingCount; ++RingIndex)
	{
		for (int32 SideIndex = 0; SideIndex < Sides; ++SideIndex)
		{
			const int32 NextSide = SideIndex + 1;
			PushQuad(OuterSection,
				RingIndex * WallStride + SideIndex,
				(RingIndex + 1) * WallStride + SideIndex,
				(RingIndex + 1) * WallStride + NextSide,
				RingIndex * WallStride + NextSide);
		}
	}

	// 接触处与隔膜外缘对齐，过渡带内沿高度逐渐向圆盘内部采样。
	const float Contact = FMath::Clamp(Params.DiaphragmFilletRadius, 0.f, InnerRadius * 0.45f)
		+ 0.5f * DiaphragmThicknessAtRadius(1.f, WallThickness);
	const float Fade = FMath::Max(Params.DiaphragmBlendHeight, 0.1f);
	// 内壁为直筒，可独立采样。稍微越过接触线，避免切割时和隔膜边缘焊成同一条边。
	const float Margin = 2.f * CapWeldTolerance;
	// 内壁没有外壁的节环隆起，不复用倒角内侧的密集轮廓采样。
	TArray<float> InnerHeights = RingHeights;
	InnerHeights.RemoveAll([&](float Z)
	{
		const int32 Node = FMath::RoundToInt(Z * InvBayHeight);
		const float Distance = FMath::Abs(Z - Node * BayHeight);
		return Z > BottomHeight && Z < TopHeight && Node > 0 && Node < Bays
			&& Distance > MinRingSpacing && Distance < Contact + Margin;
	});
	for (int32 Node = 1; Node < Bays; ++Node)
	{
		const float Center = Node * BayHeight;
		if (Center <= BottomHeight || Center >= TopHeight)
		{
			continue;
		}
		for (float Sign : { -1.f, 1.f })
		{
			for (int32 Step = 0; Step <= 4; ++Step)
			{
				const float Offset = Contact + FMath::Lerp(Margin, Fade, Step * 0.25f);
				const float Z = Center + Sign * Offset;
				if (Offset < BayHeight * 0.5f && Z > BottomHeight && Z < TopHeight)
				{
					InnerHeights.Add(Z);
				}
			}
		}
	}
	InnerHeights.Sort();
	for (int32 I = InnerHeights.Num() - 1; I > 0; --I)
	{
		if (InnerHeights[I] - InnerHeights[I - 1] < MinRingSpacing)
		{
			InnerHeights.RemoveAt(I == InnerHeights.Num() - 1 ? I - 1 : I);
		}
	}

	for (const float Height : InnerHeights)
	{
		const int32 Node = FMath::RoundToInt(Height * InvBayHeight);
		const float NodeHeight = Node * BayHeight;
		float Alpha = 1.f;
		if (Node > 0 && Node < Bays && NodeHeight > BottomHeight && NodeHeight < TopHeight)
		{
			const float Distance = FMath::Abs(Height - NodeHeight);
			Alpha = FMath::Clamp((Distance - Contact - Margin) / (Fade - Margin), 0.f, 1.f);
		}
		const double SampleRadius = InnerRimUV - 0.08 * Alpha;
		const float Weight = 1.f - FMath::SmoothStep(0.f, 1.f, Alpha);

		for (int32 SideIndex = 0; SideIndex <= Sides; ++SideIndex)
		{
			const float Angle = 2.0f * UE_PI * static_cast<float>(SideIndex % Sides) / static_cast<float>(Sides);
			const float CosAngle = FMath::Cos(Angle);
			const float SinAngle = FMath::Sin(Angle);

			PushVertex(InnerSection,
				FVector(CosAngle * InnerRadius, SinAngle * InnerRadius, Height),
				FVector(-CosAngle, -SinAngle, 0.f),
				FVector(-SinAngle, CosAngle, 0.0f),
				FVector2D(static_cast<float>(SideIndex) / static_cast<float>(Sides), Height * InvBayHeight));

			InnerSection.NodeBlend.Emplace(0.5 + SampleRadius * CosAngle, 0.5 + SampleRadius * SinAngle, Weight);
		}
	}

	for (int32 RingIndex = 0; RingIndex + 1 < InnerHeights.Num(); ++RingIndex)
	{
		for (int32 SideIndex = 0; SideIndex < Sides; ++SideIndex)
		{
			const int32 NextSide = SideIndex + 1;
			PushQuad(InnerSection,
				RingIndex * WallStride + SideIndex,
				RingIndex * WallStride + NextSide,
				(RingIndex + 1) * WallStride + NextSide,
				(RingIndex + 1) * WallStride + SideIndex);
		}
	}

	// 上下环形切口：露出壁厚，而不是把竹筒封成实心
	auto AddAnnulus = [&](int32 RingIndex, bool bTop)
	{
		const FVector Normal(0.0f, 0.0f, bTop ? 1.0f : -1.0f);
		const float Height = RingHeights[RingIndex];
		const int32 BaseIndex = CutSection.Vertices.Num();
		const FVector CutTangent = bTop ? FVector::XAxisVector : -FVector::XAxisVector;

		for (int32 SideIndex = 0; SideIndex < Sides; ++SideIndex)
		{
			const float Angle = 2.0f * UE_PI * static_cast<float>(SideIndex) / static_cast<float>(Sides);
			const float CosAngle = FMath::Cos(Angle);
			const float SinAngle = FMath::Sin(Angle);

			const float OuterRadius = SurfaceRadius(Params, Height, Angle);

			// 与管壁断面同一套圆盘投影：外圈正好压在贴图的 0.5 半径上
			PushVertex(CutSection, FVector(CosAngle * OuterRadius, SinAngle * OuterRadius, Height), Normal, CutTangent,
				FBambooGeometry::CutFaceUV(CosAngle * OuterRadius, SinAngle * OuterRadius, OuterRadius));
			PushVertex(CutSection, FVector(CosAngle * InnerRadius, SinAngle * InnerRadius, Height), Normal, CutTangent,
				FVector2D(0.5, 0.5) + FVector2D(CosAngle, SinAngle) * InnerRimUV);
		}

		for (int32 SideIndex = 0; SideIndex < Sides; ++SideIndex)
		{
			const int32 NextSide = (SideIndex + 1) % Sides;
			const int32 OuterCurrent = BaseIndex + SideIndex * 2;
			const int32 InnerCurrent = OuterCurrent + 1;
			const int32 OuterNext = BaseIndex + NextSide * 2;
			const int32 InnerNext = OuterNext + 1;

			if (bTop)
			{
				PushQuad(CutSection, OuterCurrent, InnerCurrent, InnerNext, OuterNext);
			}
			else
			{
				PushQuad(CutSection, OuterCurrent, OuterNext, InnerNext, InnerCurrent);
			}
		}
	};

	AddAnnulus(0, false);
	AddAnnulus(RingCount - 1, true);

	// 节内隔膜：贴在节高度的内壁环上的一块薄片（Bays / BayHeight 上面已经算好）
	for (int32 NodeIndex = 1; NodeIndex < Bays; ++NodeIndex)
	{
		const float NodeHeight = BayHeight * static_cast<float>(NodeIndex);
		if (NodeHeight <= BottomHeight || NodeHeight >= TopHeight)
		{
			continue;
		}

		// TODO：将隔膜上下缘接入内壁网格，删除接触带内壁和隔膜立边，形成统一闭合拓扑。
		AddDiaphragm(bSeparateDiaphragm ? OutSections[SectionDiaphragm] : CutSection,
			Sides, InnerRadius, WallThickness, NodeHeight,
			Params.DiaphragmFilletRadius, InnerSection, InnerHeights);
	}
}

void FBambooGeometry::ClipByPlane(const TArray<FBambooMeshSection>& InSections, const FBambooCutPlane& Plane,
	bool bKeepNormalSide, float MeshOriginHeight, TArray<FBambooMeshSection>& OutSections)
{
	OutSections.Reset();
	if (!Plane.IsValid())
	{
		OutSections = InSections;
	}
	else
	{
		OutSections.SetNum(FMath::Max(InSections.Num(), SectionCount));
		for (int32 SectionIndex = 0; SectionIndex < InSections.Num(); ++SectionIndex)
		{
			OutSections[SectionIndex].Color = InSections[SectionIndex].Color;
		}

		const FVector Normal = Plane.Normal.GetSafeNormal();
		const FVector Point = Plane.Point;
		const float KeepSign = bKeepNormalSide ? 1.0f : -1.0f;

		// 切出来的点：同一条网格边在相邻两个三角形里各算一次，按位置焊接成同一个点
		TArray<FVector> CapPoints;
		TMap<FIntVector, TArray<int32>> CapBuckets;
		TArray<FBambooCapSegment> CapSegments;
		TArray<FVector2D> CapUVs;

		auto FindOrAddCapPoint = [&](const FVector& Position) -> int32
		{
			const FIntVector Cell(
				FMath::RoundToInt(Position.X / CapWeldTolerance),
				FMath::RoundToInt(Position.Y / CapWeldTolerance),
				FMath::RoundToInt(Position.Z / CapWeldTolerance));

			// 相邻 27 个格子都看一遍，避免两点落在同一容差的两侧却各占一个格子
			for (int32 OffsetZ = -1; OffsetZ <= 1; ++OffsetZ)
			{
				for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
				{
					for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
					{
						const TArray<int32>* Bucket = CapBuckets.Find(Cell + FIntVector(OffsetX, OffsetY, OffsetZ));
						if (!Bucket)
						{
							continue;
						}
						for (const int32 Candidate : *Bucket)
						{
							if (FVector::DistSquared(CapPoints[Candidate], Position) <= FMath::Square(CapWeldTolerance))
							{
								return Candidate;
							}
						}
					}
				}
			}

			const int32 NewIndex = CapPoints.Add(Position);
			CapUVs.Add(FVector2D::ZeroVector);
			CapBuckets.FindOrAdd(Cell).Add(NewIndex);
			return NewIndex;
		};

		for (int32 SectionIndex = 0; SectionIndex < InSections.Num(); ++SectionIndex)
		{
			const FBambooMeshSection& Source = InSections[SectionIndex];
			FBambooMeshSection& Target = OutSections[SectionIndex];

			// 先原样继承顶点表：保留下来的三角形可以直接沿用原来的下标
			Target.Vertices = Source.Vertices;
			Target.Normals = Source.Normals;
			Target.UVs = Source.UVs;
			Target.NodeBlend = Source.NodeBlend;
			Target.Triangles.Reserve(Source.Triangles.Num());
			Target.TangentX = Source.TangentX;

			for (int32 TriangleIndex = 0; TriangleIndex + 2 < Source.Triangles.Num(); TriangleIndex += 3)
			{
				const int32 Corners[3] =
				{
					Source.Triangles[TriangleIndex],
					Source.Triangles[TriangleIndex + 1],
					Source.Triangles[TriangleIndex + 2],
				};

				float Distances[3];
				bool bInside[3];
				int32 InsideCount = 0;
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					Distances[Corner] = KeepSign * FVector::DotProduct(Normal, Source.Vertices[Corners[Corner]] - Point);
					bInside[Corner] = Distances[Corner] >= 0.0f;
					InsideCount += bInside[Corner] ? 1 : 0;
				}

				if (InsideCount == 3)
				{
					Target.Triangles.Add(Corners[0]);
					Target.Triangles.Add(Corners[1]);
					Target.Triangles.Add(Corners[2]);
					continue;
				}
				if (InsideCount == 0)
				{
					continue;
				}

				// 每条跨过平面的边都在封口环上留下一个点
				int32 CapIndices[2] = { INDEX_NONE, INDEX_NONE };
				int32 CapIndexCount = 0;
				float CrossingAlphas[2] = { 0.0f, 0.0f };
				int32 CrossingFrom[2] = { INDEX_NONE, INDEX_NONE };
				int32 CrossingTo[2] = { INDEX_NONE, INDEX_NONE };
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const int32 NextCorner = (Corner + 1) % 3;
					if (bInside[Corner] == bInside[NextCorner])
					{
						continue;
					}

					const float Alpha = FMath::Clamp(Distances[Corner] / (Distances[Corner] - Distances[NextCorner]), 0.0f, 1.0f);
					if (CapIndexCount < 2)
					{
						const FVector Position = FMath::Lerp(Source.Vertices[Corners[Corner]],
							Source.Vertices[Corners[NextCorner]], Alpha);
						const int32 CapIndex = FindOrAddCapPoint(Position);
						CapIndices[CapIndexCount] = CapIndex;
						// Pin both walls to the texture rings, independent of taper and cut slope.
						if (SectionIndex == SectionOuterWall || SectionIndex == SectionInnerWall)
						{
							const double Radius = SectionIndex == SectionOuterWall ? 0.5 : InnerRimUV;
							// 多条边可能焊到同一点，按最终顶点位置对齐切面纹理。
							const FVector& Welded = CapPoints[CapIndex];
							CapUVs[CapIndex] = FVector2D(0.5, 0.5) + FVector2D(Welded.X, Welded.Y).GetSafeNormal() * Radius;
						}
						else if (CapUVs[CapIndex].IsZero())
						{
							// Previous caps and diaphragms already carry disc UVs.
							CapUVs[CapIndex] = FMath::Lerp(Source.UVs[Corners[Corner]], Source.UVs[Corners[NextCorner]], Alpha);
						}
						CrossingAlphas[CapIndexCount] = Alpha;
						CrossingFrom[CapIndexCount] = Corners[Corner];
						CrossingTo[CapIndexCount] = Corners[NextCorner];
					}
					++CapIndexCount;
				}

				// 一内两外 / 两内一外：把三角形沿平面切成多边形，再扇形展开（绕向自然保持不变）
				TArray<int32, TInlineAllocator<4>> Polygon;
				TArray<int32, TInlineAllocator<4>> PolygonCapPoints;
				int32 CrossingCursor = 0;
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const int32 NextCorner = (Corner + 1) % 3;
					if (bInside[Corner])
					{
						Polygon.Add(Corners[Corner]);
						PolygonCapPoints.Add(INDEX_NONE);
					}
					if (bInside[Corner] == bInside[NextCorner])
					{
						continue;
					}

					// 交点属性沿原边插值；位置直接用封口点上那份，两半才能拼得严丝合缝
					const FVector Normal2 = FMath::Lerp(Source.Normals[CrossingFrom[CrossingCursor]],
						Source.Normals[CrossingTo[CrossingCursor]], CrossingAlphas[CrossingCursor]).GetSafeNormal();
					const FVector Tangent = FMath::Lerp(Source.TangentX[CrossingFrom[CrossingCursor]],
						Source.TangentX[CrossingTo[CrossingCursor]], CrossingAlphas[CrossingCursor]).GetSafeNormal();
					const FVector2D UV = FMath::Lerp(Source.UVs[CrossingFrom[CrossingCursor]],
						Source.UVs[CrossingTo[CrossingCursor]], CrossingAlphas[CrossingCursor]);
					Polygon.Add(PushVertex(Target, CapPoints[CapIndices[CrossingCursor]], Normal2, Tangent, UV));
					if (!Source.NodeBlend.IsEmpty())
					{
						Target.NodeBlend.Add(FMath::Lerp(Source.NodeBlend[CrossingFrom[CrossingCursor]],
							Source.NodeBlend[CrossingTo[CrossingCursor]], CrossingAlphas[CrossingCursor]));
					}
					PolygonCapPoints.Add(CapIndices[CrossingCursor]);
					++CrossingCursor;
				}

				// 两个交点按多边形的绕向连成封口环上的一段：相邻三角形给的线段正好首尾相接
				int32 CrossingSlots[2] = { INDEX_NONE, INDEX_NONE };
				int32 CrossingCount = 0;
				for (int32 Slot = 0; Slot < PolygonCapPoints.Num() && CrossingCount < 2; ++Slot)
				{
					if (PolygonCapPoints[Slot] != INDEX_NONE)
					{
						CrossingSlots[CrossingCount++] = Slot;
					}
				}
				if (CrossingCount == 2)
				{
					const int32 SlotA = CrossingSlots[0];
					const int32 SlotB = CrossingSlots[1];
					const bool bForward = SlotB == (SlotA + 1) % PolygonCapPoints.Num();
					const int32 FromPoint = PolygonCapPoints[bForward ? SlotA : SlotB];
					const int32 ToPoint = PolygonCapPoints[bForward ? SlotB : SlotA];
					if (FromPoint != ToPoint)
					{
						CapSegments.Add(FBambooCapSegment{ FromPoint, ToPoint });
					}
				}

				for (int32 VertexIndex = 1; VertexIndex + 1 < Polygon.Num(); ++VertexIndex)
				{
					// 退化片也保留：切口两侧靠边配平保持闭合
					Target.Triangles.Add(Polygon[0]);
					Target.Triangles.Add(Polygon[VertexIndex]);
					Target.Triangles.Add(Polygon[VertexIndex + 1]);
				}
			}
		}

		// 封口：把切口上的有向线段串成闭环，投影到平面做二维三角化
		if (!CapSegments.IsEmpty() && OutSections.Num() > SectionCut)
		{
			TArray<TArray<int32>> Loops;
			if (!BuildCapLoops(CapSegments, Loops))
			{
				OutSections.Reset();
				return;
			}

			if (Loops.Num() > 0)
			{
				FVector AxisU = FVector::CrossProduct(Normal, FVector::RightVector).GetSafeNormal();
				if (AxisU.IsNearlyZero())
				{
					AxisU = FVector::ForwardVector;
				}
				const FVector AxisV = FVector::CrossProduct(Normal, AxisU);
				const FVector CapNormal = bKeepNormalSide ? -Normal : Normal;

				TArray<FVector2D> Points2D;
				Points2D.Reserve(CapPoints.Num());
				for (const FVector& CapPoint : CapPoints)
				{
					Points2D.Add(FVector2D(FVector::DotProduct(CapPoint - Point, AxisU),
						FVector::DotProduct(CapPoint - Point, AxisV)));
				}

				// 环的绕向本身就说明了它是实体的外边界还是洞：切口只是一张平面，
				// 外边界朝 +CapNormal 逆时针，洞朝同一方向顺时针，跟环套不套得住无关。
				TArray<float> LoopAreas;
				TArray<bool> bLoopIsHole;
				TArray<int32> LoopParents;
				LoopAreas.Reserve(Loops.Num());
				bLoopIsHole.Reserve(Loops.Num());
				LoopParents.Init(INDEX_NONE, Loops.Num());
				for (const TArray<int32>& Loop : Loops)
				{
					const float Area = SignedArea2D(Points2D, Loop);
					LoopAreas.Add(FMath::Abs(Area));
					// CapNormal = bKeepNormalSide ? -Normal : Normal，二维标架又是 U × V = Normal，
					// 所以保留正侧时外边界在标架里是顺时针
					bLoopIsHole.Add(bKeepNormalSide ? Area > 0.0f : Area < 0.0f);
				}

				// 洞挂在"套住它、面积又最小"的那个实体边界上
				for (int32 LoopIndex = 0; LoopIndex < Loops.Num(); ++LoopIndex)
				{
					if (!bLoopIsHole[LoopIndex])
					{
						continue;
					}

					const FVector2D& Probe = Points2D[Loops[LoopIndex][0]];
					for (int32 Other = 0; Other < Loops.Num(); ++Other)
					{
						if (Other == LoopIndex || bLoopIsHole[Other] || LoopAreas[Other] <= LoopAreas[LoopIndex])
						{
							continue;
						}
						if (!IsInsidePolygon2D(Probe, Points2D, Loops[Other]))
						{
							continue;
						}
						if (LoopParents[LoopIndex] == INDEX_NONE || LoopAreas[Other] < LoopAreas[LoopParents[LoopIndex]])
						{
							LoopParents[LoopIndex] = Other;
						}
					}
				}

				for (int32 I = 0; I < Loops.Num(); ++I)
				{
					if (bLoopIsHole[I] && LoopParents[I] == INDEX_NONE)
					{
						OutSections.Reset();
						return;
					}
				}

				FBambooMeshSection& CapSection = OutSections[SectionCut];
				const int32 CapBase = CapSection.Vertices.Num();

				// 封口的切线与 UV 都按「以竹轴为中心的圆盘投影」来：u 沿 +X、v 沿 +Y，
				// 切线要让 cross(N, T) 指向 +Y，法线图的绿通道才对得上
				FVector CapTangent = (FVector::XAxisVector - CapNormal * CapNormal.X).GetSafeNormal();
				if (CapTangent.IsNearlyZero())
				{
					CapTangent = (FVector::YAxisVector - CapNormal * CapNormal.Y).GetSafeNormal();
				}
				if (FVector::DotProduct(FVector::CrossProduct(CapNormal, CapTangent), FVector::YAxisVector) < 0.0f)
				{
					CapTangent = -CapTangent;
				}

				for (int32 CapIndex = 0; CapIndex < CapPoints.Num(); ++CapIndex)
				{
					const FVector& Position = CapPoints[CapIndex];
					PushVertex(CapSection, Position, CapNormal, CapTangent,
						CapUVs[CapIndex]);
				}

				for (int32 LoopIndex = 0; LoopIndex < Loops.Num(); ++LoopIndex)
				{
					if (bLoopIsHole[LoopIndex])
					{
						continue;
					}

					// Constrain every rim. A triangle fan would fill the lumen.
					using namespace UE::Geometry;
					TArray<FVector2D> LocalPoints;
					TArray<int32> GlobalIndices;
					TArray<FIndex2i> Edges;
					auto AddRing = [&](const TArray<int32>& Ring)
					{
						const int32 Start = LocalPoints.Num();
						for (int32 I = 0; I < Ring.Num(); ++I)
						{
							LocalPoints.Add(Points2D[Ring[I]]);
							GlobalIndices.Add(Ring[I]);
							Edges.Emplace(Start + I, Start + (I + 1) % Ring.Num());
						}
					};
					AddRing(Loops[LoopIndex]);
					for (int32 HoleIndex = 0; HoleIndex < Loops.Num(); ++HoleIndex)
					{
						if (LoopParents[HoleIndex] == LoopIndex)
						{
							AddRing(Loops[HoleIndex]);
						}
					}

					FDelaunay2 CDT;
					TArray<FIndex3i> Triangles;
					if (!CDT.Triangulate(LocalPoints, Edges)
						|| !CDT.GetFilledTriangles(Triangles, Edges, FDelaunay2::EFillMode::OddWinding))
					{
						UE_LOG(LogTemp, Warning, TEXT("Bamboo cap has invalid boundary constraints"));
						OutSections.Reset();
						return;
					}
					for (const FIndex3i& Tri : Triangles)
					{
						PushTriangleOriented(CapSection, CapBase + GlobalIndices[Tri.A],
							CapBase + GlobalIndices[Tri.B], CapBase + GlobalIndices[Tri.C], CapNormal);
					}
				}
			}
		}
	}

	// 裁掉没用到的顶点：断竹的凸包碰撞与质量都按顶点表算，留着平面另一侧的点会把碰撞包撑大
	for (FBambooMeshSection& Section : OutSections)
	{
		if (Section.Vertices.Num() == 0 || Section.Triangles.Num() == 0)
		{
			continue;
		}

		TArray<int32> Remap;
		Remap.Init(INDEX_NONE, Section.Vertices.Num());

		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FVector> NodeBlend;
		TArray<FVector> Tangents;
		Vertices.Reserve(Section.Vertices.Num());
		Normals.Reserve(Section.Normals.Num());
		UVs.Reserve(Section.UVs.Num());
		Tangents.Reserve(Section.TangentX.Num());

		for (int32& VertexIndex : Section.Triangles)
		{
			if (Remap[VertexIndex] == INDEX_NONE)
			{
				Remap[VertexIndex] = Vertices.Num();
				Vertices.Add(Section.Vertices[VertexIndex]);
				Normals.Add(Section.Normals[VertexIndex]);
				UVs.Add(Section.UVs[VertexIndex]);
				if (!Section.NodeBlend.IsEmpty())
				{
					NodeBlend.Add(Section.NodeBlend[VertexIndex]);
				}
				Tangents.Add(Section.TangentX[VertexIndex]);
			}
			VertexIndex = Remap[VertexIndex];
		}

		Section.Vertices = MoveTemp(Vertices);
		Section.Normals = MoveTemp(Normals);
		Section.UVs = MoveTemp(UVs);
		Section.NodeBlend = MoveTemp(NodeBlend);
		Section.TangentX = MoveTemp(Tangents);
	}

	// 统一平移到网格原点：倒下的那一段以切口为原点，物理与冲量都按这个原点算
	if (!FMath::IsNearlyZero(MeshOriginHeight))
	{
		for (FBambooMeshSection& Section : OutSections)
		{
			for (FVector& Vertex : Section.Vertices)
			{
				Vertex.Z -= MeshOriginHeight;
			}
		}
	}
}

bool FBambooGeometry::HasGeometry(const TArray<FBambooMeshSection>& Sections)
{
	for (const FBambooMeshSection& Section : Sections)
	{
		if (Section.Triangles.Num() > 0)
		{
			return true;
		}
	}
	return false;
}

float FBambooGeometry::ComputeVolume(const TArray<FVector>& Vertices, const TArray<int32>& Triangles)
{
	return static_cast<float>(FMath::Abs(SignedVolume(Vertices, Triangles)) / 6.0);
}

float FBambooGeometry::ComputeVolume(const TArray<FBambooMeshSection>& Sections)
{
	double Signed = 0.0;
	for (const FBambooMeshSection& Section : Sections)
	{
		Signed += SignedVolume(Section.Vertices, Section.Triangles);
	}
	return static_cast<float>(FMath::Abs(Signed) / 6.0);
}

void FBambooGeometry::ApplyToComponent(UProceduralMeshComponent* Component, const TArray<FBambooMeshSection>& Sections, bool bTriangleCollision)
{
	if (!Component)
	{
		return;
	}

	// 每次提交分区都会触发碰撞重建。先停用旧三角形，仅在最后一次提交时收集整根树桩。
	for (int32 I = 0; I < Component->GetNumSections(); ++I)
	{
		Component->GetProcMeshSection(I)->bEnableCollision = false;
	}
	int32 Last = INDEX_NONE;
	for (int32 I = 0; I < FMath::Max(Component->GetNumSections(), Sections.Num()); ++I)
	{
		if (Sections.IsValidIndex(I) && !Sections[I].Vertices.IsEmpty() && !Sections[I].Triangles.IsEmpty())
		{
			Last = I;
		}
		else
		{
			Component->ClearMeshSection(I);
		}
	}

	for (int32 SectionIndex = 0; SectionIndex <= Last; ++SectionIndex)
	{
		const FBambooMeshSection& Section = Sections[SectionIndex];
		if (Section.Vertices.IsEmpty() || Section.Triangles.IsEmpty())
		{
			continue;
		}
		const bool bCommitCollision = bTriangleCollision && SectionIndex == Last;
		if (bCommitCollision)
		{
			for (int32 I = 0; I < Last; ++I)
			{
				if (FProcMeshSection* Previous = Component->GetProcMeshSection(I))
				{
					Previous->bEnableCollision = !Previous->ProcIndexBuffer.IsEmpty();
				}
			}
		}

		TArray<FProcMeshTangent> Tangents;
		Tangents.Reserve(Section.TangentX.Num());
		for (const FVector& Tangent : Section.TangentX)
		{
			Tangents.Emplace(Tangent, false);
		}

		TArray<FLinearColor> Colors;
		Colors.Init(Section.Color, Section.Vertices.Num());

		TArray<FVector2D> NodeUVs, NodeWeights;
		for (const FVector& Sample : Section.NodeBlend)
		{
			NodeUVs.Emplace(Sample.X, Sample.Y);
			NodeWeights.Emplace(Sample.Z, 0.0);
		}
		Component->CreateMeshSection_LinearColor(
			SectionIndex, Section.Vertices, Section.Triangles, Section.Normals, Section.UVs, NodeUVs, NodeWeights, {}, Colors, Tangents, bCommitCollision);
	}
}

bool FBambooGeometry::ReadSections(UProceduralMeshComponent* Component, TArray<FBambooMeshSection>& Sections)
{
	if (!IsValid(Component) || Component->GetNumSections() < SectionCount)
	{
		return false;
	}
	Sections.SetNum(Component->GetNumSections());
	for (int32 I = 0; I < Sections.Num(); ++I)
	{
		const FProcMeshSection& Source = *Component->GetProcMeshSection(I);
		auto& Target = Sections[I];
		const int32 Count = Source.ProcVertexBuffer.Num();
		Target.Vertices.Reserve(Count);
		Target.Normals.Reserve(Count);
		Target.TangentX.Reserve(Count);
		Target.UVs.Reserve(Count);
		if (I == SectionInnerWall)
		{
			Target.NodeBlend.Reserve(Count);
		}
		for (const FProcMeshVertex& V : Source.ProcVertexBuffer)
		{
			Target.Vertices.Add(V.Position);
			Target.Normals.Add(V.Normal);
			Target.TangentX.Add(V.Tangent.TangentX);
			Target.UVs.Add(V.UV0);
			if (I == SectionInnerWall)
			{
				Target.NodeBlend.Emplace(V.UV1.X, V.UV1.Y, V.UV2.X);
			}
		}
		if (Count > 0)
		{
			Target.Color = Source.ProcVertexBuffer[0].Color.ReinterpretAsLinear();
		}
		Target.Triangles.Reserve(Source.ProcIndexBuffer.Num());
		for (uint32 Index : Source.ProcIndexBuffer)
		{
			Target.Triangles.Add(static_cast<int32>(Index));
		}
	}
	return HasGeometry(Sections);
}

void FBambooGeometry::SetSimpleCollision(UProceduralMeshComponent* Component)
{
	const FProcMeshSection* Outer = Component->GetProcMeshSection(SectionOuterWall);
	if (!Outer || Outer->ProcVertexBuffer.Num() < 4)
	{
		return;
	}

	// 同时保留最宽处、两端及斜切面的极点。候选点都来自真实外壁，数量与竹节数无关。
	constexpr int32 Sides = 16;
	TArray<TArray<FVector>> Hulls;
	auto& Hull = Hulls.AddDefaulted_GetRef();
	Hull.Reserve(Sides * 3 + 2);
	for (int32 I = 0; I < Sides; ++I)
	{
		const double Angle = UE_TWO_PI * I / Sides;
		const double X = FMath::Cos(Angle);
		const double Y = FMath::Sin(Angle);
		double Best[3] = { -DBL_MAX, -DBL_MAX, -DBL_MAX };
		FVector Support[3] = {};
		for (const FProcMeshVertex& V : Outer->ProcVertexBuffer)
		{
			const FVector& P = V.Position;
			const double R = P.X * X + P.Y * Y;
			const double Scores[] = { R, R - 0.25 * P.Z, R + 0.25 * P.Z };
			for (int32 J = 0; J < 3; ++J)
			{
				if (Scores[J] > Best[J])
				{
					Best[J] = Scores[J];
					Support[J] = P;
				}
			}
		}
		for (const FVector& P : Support)
		{
			Hull.AddUnique(P);
		}
	}
	FVector Low = Outer->ProcVertexBuffer[0].Position;
	FVector High = Low;
	for (const FProcMeshVertex& V : Outer->ProcVertexBuffer)
	{
		if (V.Position.Z < Low.Z)
		{
			Low = V.Position;
		}
		if (V.Position.Z > High.Z)
		{
			High = V.Position;
		}
	}
	Hull.AddUnique(Low);
	Hull.AddUnique(High);
	Component->bUseComplexAsSimpleCollision = false;
	Component->SetCollisionConvexMeshes(Hulls);
}
