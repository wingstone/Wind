// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "BambooTypes.h"
#include "BambooBranches.h"
#include "Engine/StaticMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** 焊接顶点后统计出来的边界情况：闭合网格应当既没有洞，也没有取向冲突。 */
	struct FBambooEdgeStats
	{
		/** 只被一个三角形用到的边：网格上有洞。 */
		int32 OpenEdges = 0;
		/** 被三个及以上三角形共用的边。 */
		int32 NonManifoldEdges = 0;
		/** 两个三角形沿同方向共用这条边：绕向不一致。 */
		int32 MisorientedEdges = 0;
	};

	struct FBambooEdgeCounts
	{
		int32 Forward = 0;
		int32 Backward = 0;
	};

	constexpr float WeldTolerance = 0.01f;

	/** 按位置焊接顶点后统计边：闭合且绕向一致的网格，每条边正好一正一反各用一次。 */
	FBambooEdgeStats AnalyzeEdges(const TArray<FBambooMeshSection>& Sections)
	{
		TArray<FVector> Points;
		TMap<FIntVector, TArray<int32>> Buckets;

		auto Weld = [&](const FVector& Position) -> int32
		{
			const FIntVector Cell(
				FMath::RoundToInt(Position.X / WeldTolerance),
				FMath::RoundToInt(Position.Y / WeldTolerance),
				FMath::RoundToInt(Position.Z / WeldTolerance));
			for (int32 OffsetZ = -1; OffsetZ <= 1; ++OffsetZ)
			{
				for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
				{
					for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
					{
						const TArray<int32>* Bucket = Buckets.Find(Cell + FIntVector(OffsetX, OffsetY, OffsetZ));
						if (!Bucket)
						{
							continue;
						}
						for (const int32 Candidate : *Bucket)
						{
							if (FVector::DistSquared(Points[Candidate], Position) <= FMath::Square(WeldTolerance))
							{
								return Candidate;
							}
						}
					}
				}
			}

			const int32 Index = Points.Add(Position);
			Buckets.FindOrAdd(Cell).Add(Index);
			return Index;
		};

		TMap<uint64, FBambooEdgeCounts> Edges;
		for (const FBambooMeshSection& Section : Sections)
		{
			for (int32 Index = 0; Index + 2 < Section.Triangles.Num(); Index += 3)
			{
				const int32 Corners[3] =
				{
					Weld(Section.Vertices[Section.Triangles[Index]]),
					Weld(Section.Vertices[Section.Triangles[Index + 1]]),
					Weld(Section.Vertices[Section.Triangles[Index + 2]]),
				};

				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const int32 From = Corners[Corner];
					const int32 To = Corners[(Corner + 1) % 3];
					if (From == To)
					{
						continue;
					}

					const int32 Min = FMath::Min(From, To);
					const int32 Max = FMath::Max(From, To);
					FBambooEdgeCounts& Counts = Edges.FindOrAdd((static_cast<uint64>(Min) << 32) | static_cast<uint32>(Max));
					if (From == Min)
					{
						++Counts.Forward;
					}
					else
					{
						++Counts.Backward;
					}
				}
			}
		}

		FBambooEdgeStats Stats;
		for (const TPair<uint64, FBambooEdgeCounts>& Entry : Edges)
		{
			const int32 Total = Entry.Value.Forward + Entry.Value.Backward;
			if (Total == 1)
			{
				++Stats.OpenEdges;
			}
			else if (Total != 2)
			{
				++Stats.NonManifoldEdges;
			}
			else if (Entry.Value.Forward != 1 || Entry.Value.Backward != 1)
			{
				++Stats.MisorientedEdges;
			}
		}
		return Stats;
	}

	/** 落在切口平面上的那些三角形的面积，按"管壁环带"与"竹筒内腔（竹节断面）"分开统计。 */
	struct FBambooCapArea
	{
		float Wall = 0.0f;
		float Bore = 0.0f;

		float Total() const { return Wall + Bore; }
	};

	FBambooCapArea MeasureCapArea(const TArray<FBambooMeshSection>& Sections, const FBambooCutPlane& Plane, float InnerRadius)
	{
		const FVector Normal = Plane.Normal.GetSafeNormal();

		FBambooCapArea Area;
		const FBambooMeshSection& CapSection = Sections[FBambooGeometry::SectionCut];
		for (int32 Index = 0; Index + 2 < CapSection.Triangles.Num(); Index += 3)
		{
			const FVector& A = CapSection.Vertices[CapSection.Triangles[Index]];
			const FVector& B = CapSection.Vertices[CapSection.Triangles[Index + 1]];
			const FVector& C = CapSection.Vertices[CapSection.Triangles[Index + 2]];

			if (FMath::Abs(FVector::DotProduct(Normal, A - Plane.Point)) > WeldTolerance
				|| FMath::Abs(FVector::DotProduct(Normal, B - Plane.Point)) > WeldTolerance
				|| FMath::Abs(FVector::DotProduct(Normal, C - Plane.Point)) > WeldTolerance)
			{
				continue;
			}

			const float TriangleArea = static_cast<float>(FVector::CrossProduct(B - A, C - A).Size()) * 0.5f;
			const FVector Centroid = (A + B + C) / 3.0;
			const float Radius = static_cast<float>(FVector2D(Centroid.X, Centroid.Y).Size());
			if (Radius > InnerRadius)
			{
				Area.Wall += TriangleArea;
			}
			else
			{
				Area.Bore += TriangleArea;
			}
		}
		return Area;
	}

	FBambooStalkParams MakeTaperedStalkParams()
	{
		FBambooStalkParams Params;
		Params.Height = 100.0f;
		Params.NodeCount = 2;
		Params.SideCount = 16;
		Params.StepsPerBay = 4;
		return Params;
	}

	float NodeHeight(const FBambooStalkParams& Params)
	{
		return Params.Height / FMath::Max(static_cast<float>(Params.NodeCount), 1.0f);
	}

	float InnerRadiusAtNode(const FBambooStalkParams& Params)
	{
		return FMath::Max(0.6f, Params.BaseRadius - Params.WallThickness);
	}

	void BuildFullSections(const FBambooStalkParams& Params, TArray<FBambooMeshSection>& OutSections)
	{
		FBambooGeometry::BuildSection(Params, 0.0f, Params.Height, OutSections);
	}

	/** 两半的顶点都必须留在自己那一侧，说明切口真的落在平面上，没有把另一侧的点带进来。 */
	void TestHalvesOnTheirSide(FAutomationTestBase& Test, const char* Label, const TArray<FBambooMeshSection>& Sections,
		const FBambooCutPlane& Plane, float KeepSign)
	{
		const FVector Normal = Plane.Normal.GetSafeNormal();
		int32 WrongSideVertices = 0;
		for (const FBambooMeshSection& Section : Sections)
		{
			for (const FVector& Vertex : Section.Vertices)
			{
				if (FVector::DotProduct(Normal, Vertex - Plane.Point) * KeepSign < -WeldTolerance)
				{
					++WrongSideVertices;
				}
			}
		}
		Test.TestEqual(FString::Printf(TEXT("%s stays on its side of the cut plane"), UTF8_TO_TCHAR(Label)), WrongSideVertices, 0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooUncutMeshIsClosedTest,
	"Wind.Bamboo.Geometry.UncutMeshIsClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooUncutMeshIsClosedTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);
	TestTrue(TEXT("The uncut stalk has geometry"), FBambooGeometry::HasGeometry(Sections));

	const FBambooEdgeStats Stats = AnalyzeEdges(Sections);
	TestEqual(TEXT("The uncut stalk has no open edges"), Stats.OpenEdges, 0);
	TestEqual(TEXT("The uncut stalk has no non-manifold edges"), Stats.NonManifoldEdges, 0);
	TestEqual(TEXT("The uncut stalk is consistently wound"), Stats.MisorientedEdges, 0);

	TestTrue(TEXT("The uncut stalk encloses a positive volume"), FBambooGeometry::ComputeVolume(Sections) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooPlaneCutHalvesAreClosedTest,
	"Wind.Bamboo.Geometry.PlaneCutHalvesAreClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooPlaneCutHalvesAreClosedTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);

	FBambooCutPlane Horizontal;
	Horizontal.Point = FVector(0.0f, 0.0f, 30.0f);
	Horizontal.Normal = FVector::UpVector;

	// 斜切面穿过节环与隔膜，但不刻意从节环顶点正中切过去（那种重合属于几何自身的自接触）
	FBambooCutPlane Oblique;
	Oblique.Point = FVector(0.0f, 0.0f, NodeHeight(Params) + 0.7f);
	Oblique.Normal = FVector(1.0f, 0.0f, 1.0f).GetSafeNormal();

	const FBambooCutPlane Planes[] = { Horizontal, Oblique };
	for (const FBambooCutPlane& Plane : Planes)
	{
		for (const bool bKeepNormalSide : { false, true })
		{
			TArray<FBambooMeshSection> Half;
			FBambooGeometry::ClipByPlane(Sections, Plane, bKeepNormalSide, 0.0f, Half);
			TestTrue(TEXT("Both halves have geometry"), FBambooGeometry::HasGeometry(Half));

			const FBambooEdgeStats Stats = AnalyzeEdges(Half);
			TestEqual(TEXT("A cut half has no open edges"), Stats.OpenEdges, 0);
			TestEqual(TEXT("A cut half has no non-manifold edges"), Stats.NonManifoldEdges, 0);
			TestEqual(TEXT("A cut half is consistently wound"), Stats.MisorientedEdges, 0);

			TestHalvesOnTheirSide(*this, bKeepNormalSide ? "The upper half" : "The lower half", Half, Plane,
				bKeepNormalSide ? 1.0f : -1.0f);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooCutThroughNodeRingIsClosedTest,
	"Wind.Bamboo.Geometry.CutThroughNodeRingIsClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooCutThroughNodeRingIsClosedTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);

	// 正切在节高度上：隔膜的边界环与内壁在这一圈上重合，两段的自接触会在封口处留下几条被三个
	// 三角形共用的针眼边，但切口必须仍然是闭合的（不能漏出洞来）
	FBambooCutPlane Plane;
	Plane.Point = FVector(0.0f, 0.0f, NodeHeight(Params));
	Plane.Normal = FVector(1.0f, 0.0f, 1.0f).GetSafeNormal();

	TArray<FBambooMeshSection> Stump;
	TArray<FBambooMeshSection> Piece;
	FBambooGeometry::ClipByPlane(Sections, Plane, false, 0.0f, Stump);
	FBambooGeometry::ClipByPlane(Sections, Plane, true, 0.0f, Piece);

	TestEqual(TEXT("The stump has no open edges"), AnalyzeEdges(Stump).OpenEdges, 0);
	TestEqual(TEXT("The piece has no open edges"), AnalyzeEdges(Piece).OpenEdges, 0);

	const float FullVolume = FBambooGeometry::ComputeVolume(Sections);
	const float Difference = FMath::Abs(FBambooGeometry::ComputeVolume(Stump) + FBambooGeometry::ComputeVolume(Piece) - FullVolume);
	TestTrue(TEXT("A node-aligned cut still splits the volume exactly"), Difference < FullVolume * 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooPlaneCutVolumesAddUpTest,
	"Wind.Bamboo.Geometry.PlaneCutVolumesAddUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooPlaneCutVolumesAddUpTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);
	const float FullVolume = FBambooGeometry::ComputeVolume(Sections);
	TestTrue(TEXT("The uncut stalk encloses a positive volume"), FullVolume > 0.0f);

	for (const float Slant : { 0.0f, 0.35f, 0.8f })
	{
		FBambooCutPlane Plane;
		Plane.Point = FVector(0.0f, 0.0f, 42.0f);
		Plane.Normal = FVector(0.0f, Slant, 1.0f).GetSafeNormal();

		TArray<FBambooMeshSection> Stump;
		TArray<FBambooMeshSection> Piece;
		FBambooGeometry::ClipByPlane(Sections, Plane, false, 0.0f, Stump);
		FBambooGeometry::ClipByPlane(Sections, Plane, true, 0.0f, Piece);

		const float StumpVolume = FBambooGeometry::ComputeVolume(Stump);
		const float PieceVolume = FBambooGeometry::ComputeVolume(Piece);
		TestTrue(TEXT("A plane cut keeps the whole volume"), StumpVolume > 0.0f && PieceVolume > 0.0f);

		// 切口是同一个平面，两半拼回去必须正好是原来那根竹子
		const float Difference = FMath::Abs(StumpVolume + PieceVolume - FullVolume);
		TestTrue(TEXT("The two halves add up to the uncut volume"), Difference < FullVolume * 0.001f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooDiaphragmIsCutAlongPlaneTest,
	"Wind.Bamboo.Geometry.DiaphragmIsCutAlongPlane",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooDiaphragmIsCutAlongPlaneTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();
	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);

	// 让斜面正好穿过内部竹节：隔膜必须和管壁一样被这条平面切到
	FBambooCutPlane Plane;
	Plane.Point = FVector(0.0f, 0.0f, NodeHeight(Params) + 0.7f);
	Plane.Normal = FVector(1.0f, 0.0f, 1.0f).GetSafeNormal();

	const float InnerRadius = InnerRadiusAtNode(Params);

	TArray<FBambooMeshSection> Stump;
	TArray<FBambooMeshSection> Piece;
	FBambooGeometry::ClipByPlane(Sections, Plane, false, 0.0f, Stump);
	FBambooGeometry::ClipByPlane(Sections, Plane, true, 0.0f, Piece);

	// 切口沿用隔膜的圆盘投影，厚度方向不额外展开。
	for (const auto* Half : { &Stump, &Piece })
	{
		const auto& Wall = (*Half)[FBambooGeometry::SectionInnerWall];
		TestEqual(TEXT("Wall blend survives clipping"), Wall.NodeBlend.Num(), Wall.Vertices.Num());
		const auto& Cap = (*Half)[FBambooGeometry::SectionCut];
		int32 Checked = 0;
		for (int32 I = 0; I < Cap.Vertices.Num(); ++I)
		{
			const FVector& P = Cap.Vertices[I];
			if (FMath::Abs(FVector::DotProduct(P - Plane.Point, Plane.Normal)) > 0.001
				|| P.Size2D() >= InnerRadius * 0.9
				|| FMath::Abs(FVector::DotProduct(Cap.Normals[I], Plane.Normal)) < 0.9999)
			{
				continue;
			}
			// 斜切可能同时经过收窄的管壁，仅比较与隔膜表面重合的封口点。
			for (int32 J = 0; J < Cap.Vertices.Num(); ++J)
			{
				if (J != I && Cap.Vertices[J].Equals(P, 1.e-5)
					&& FMath::Abs(FVector::DotProduct(Cap.Normals[J], Plane.Normal)) < 0.9999)
				{
					TestTrue(TEXT("Cut inherits diaphragm disc UV"), Cap.UVs[I].Equals(Cap.UVs[J], 0.001));
					++Checked;
					break;
				}
			}
		}
		TestTrue(TEXT("Found diaphragm cut vertices"), Checked > 0);
	}
	const FBambooCapArea StumpCap = MeasureCapArea(Stump, Plane, InnerRadius);
	const FBambooCapArea PieceCap = MeasureCapArea(Piece, Plane, InnerRadius);

	TestTrue(TEXT("The wall section lies on the cut plane"), StumpCap.Wall > 1.0f && PieceCap.Wall > 1.0f);
	TestTrue(TEXT("The diaphragm is sectioned by the cut plane"), StumpCap.Bore > 0.5f && PieceCap.Bore > 0.5f);

	// 两半的断面是同一块平面区域，面积必须一致
	TestTrue(TEXT("Both halves share the same cross section"),
		FMath::Abs(StumpCap.Total() - PieceCap.Total()) < StumpCap.Total() * 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooDiaphragmThicknessTest,
	"Wind.Bamboo.Geometry.DiaphragmThickensAtWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooDiaphragmThicknessTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);

	const float Node = NodeHeight(Params);
	const float InnerRadius = InnerRadiusAtNode(Params);
	float CenterMinHeight = TNumericLimits<float>::Max();
	float CenterMaxHeight = TNumericLimits<float>::Lowest();
	float EdgeMinHeight = TNumericLimits<float>::Max();
	float EdgeMaxHeight = TNumericLimits<float>::Lowest();

	for (const FVector& Vertex : Sections[FBambooGeometry::SectionCut].Vertices)
	{
		const float LocalHeight = static_cast<float>(Vertex.Z);
		if (FMath::Abs(LocalHeight - Node) > 1.0f)
		{
			continue;
		}

		const float Radius = static_cast<float>(FVector2D(Vertex.X, Vertex.Y).Size());
		if (Radius < 0.01f)
		{
			CenterMinHeight = FMath::Min(CenterMinHeight, LocalHeight);
			CenterMaxHeight = FMath::Max(CenterMaxHeight, LocalHeight);
		}
		else if (Radius > InnerRadius * 0.99f)
		{
			EdgeMinHeight = FMath::Min(EdgeMinHeight, LocalHeight);
			EdgeMaxHeight = FMath::Max(EdgeMaxHeight, LocalHeight);
		}
	}

	const float CenterThickness = CenterMaxHeight - CenterMinHeight;
	const float EdgeThickness = EdgeMaxHeight - EdgeMinHeight;
	TestTrue(TEXT("The diaphragm has a measurable core thickness"), CenterThickness > 0.05f);
	TestTrue(TEXT("The diaphragm thickens toward the inner wall"), EdgeThickness > CenterThickness + 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooDiaphragmFilletTest,
	"Wind.Bamboo.Geometry.DiaphragmFilletIsSmooth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooDiaphragmFilletTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Params = MakeTaperedStalkParams();
	Params.DiaphragmFilletRadius = 0.7f;

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);

	const float Node = NodeHeight(Params);
	const float InnerRadius = InnerRadiusAtNode(Params);
	const float Fillet = Params.DiaphragmFilletRadius;

	// 只看节上半侧、+X 方向的剖面：那里正好有一串顶点从盘心一直排到内壁
	const FBambooMeshSection& Cut = Sections[FBambooGeometry::SectionCut];
	int32 FilletSamples = 0;
	float MaxRadius = -1.0f;
	float RimNormalZ = 1.0f;
	float MiddleNormalZ = -1.0f;
	for (int32 Index = 0; Index < Cut.Vertices.Num(); ++Index)
	{
		const FVector& Vertex = Cut.Vertices[Index];
		if (Vertex.Z <= Node || Vertex.Z >= Params.Height || Vertex.X <= 0.0 || FMath::Abs(Vertex.Y) > 0.01)
		{
			continue;
		}

		const float Radius = static_cast<float>(Vertex.X);
		if (Radius > InnerRadius - Fillet * 1.05f)
		{
			++FilletSamples;
		}
		if (Radius > MaxRadius)
		{
			MaxRadius = Radius;
			RimNormalZ = static_cast<float>(Cut.Normals[Index].Z);
		}
		if (Radius > InnerRadius * 0.3f && Radius < InnerRadius * 0.5f)
		{
			MiddleNormalZ = FMath::Max(MiddleNormalZ, static_cast<float>(Cut.Normals[Index].Z));
		}
	}

	TestTrue(TEXT("The diaphragm reaches the inner wall"), MaxRadius > InnerRadius * 0.98f);
	TestTrue(TEXT("The membrane is nearly horizontal in the middle"), MiddleNormalZ > 0.9f);
	TestTrue(TEXT("The membrane turns vertical at the inner wall"), RimNormalZ < 0.5f);
	TestTrue(TEXT("The transition is split into several segments"), FilletSamples >= 4);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooWallSeamTest,
	"Wind.Bamboo.Geometry.WallSeamAndDiaphragm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooWallSeamTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();
	TArray<FBambooMeshSection> Sections;
	FBambooGeometry::BuildSection(Params, 0.f, Params.Height, Sections, true);
	for (int32 Slot : { FBambooGeometry::SectionOuterWall, FBambooGeometry::SectionInnerWall })
	{
		const auto& Wall = Sections[Slot];
		double MaxSpan = 0;
		for (int32 I = 0; I < Wall.Triangles.Num(); I += 3)
		{
			for (int32 J = 0; J < 3; ++J)
			{
				MaxSpan = FMath::Max(MaxSpan, FMath::Abs(Wall.UVs[Wall.Triangles[I + J]].X
					- Wall.UVs[Wall.Triangles[I + (J + 1) % 3]].X));
			}
		}
		TestTrue(TEXT("No triangle crosses the UV seam"), FMath::IsNearlyEqual(MaxSpan, 1.0 / Params.SideCount, 1.e-6));
	}

	const auto& Disc = Sections[FBambooGeometry::SectionDiaphragm];
	const auto& Bore = Sections[FBambooGeometry::SectionInnerWall];
	const double BoreRadius = Bore.Vertices[0].Size2D();
	TestTrue(TEXT("Default bore keeps nominal radius"), FMath::IsNearlyEqual(BoreRadius, double(InnerRadiusAtNode(Params)), 1.e-5));
	for (const FVector& P : Bore.Vertices)
	{
		TestTrue(TEXT("Bore radius remains constant"), FMath::Abs(P.Size2D() - BoreRadius) < 1.e-5);
	}
	if (!TestEqual(TEXT("One blend sample per wall vertex"), Bore.NodeBlend.Num(), Bore.Vertices.Num()))
	{
		return false;
	}
	bool bHasTransition = false;
	for (const FVector& Sample : Bore.NodeBlend)
	{
		const FVector2D Offset(Sample.X - 0.5, Sample.Y - 0.5);
		if (Sample.Z > 0.01 && Sample.Z < 0.99)
		{
			bHasTransition = true;
			TestTrue(TEXT("Wall UV1 varies through the blend"), Offset.Size() > 0.36 && Offset.Size() < 0.44);
		}
	}
	TestTrue(TEXT("Wall contains a gradual transition"), bHasTransition);
	TestEqual(TEXT("No diaphragm at stalk base"), Bore.NodeBlend[0].Z, 0.0);
	double Rim = 0;
	double MaxSkew = 0;
	double MinAlignment = 1;
	const auto& Inner = Sections[FBambooGeometry::SectionInnerWall];
	for (int32 I = 0; I < Disc.UVs.Num(); ++I)
	{
		const FVector2D& UV = Disc.UVs[I];
		MaxSkew = FMath::Max(MaxSkew, FMath::Abs(FVector::DotProduct(Disc.Normals[I], Disc.TangentX[I])));
		if ((UV - FVector2D(0.5, 0.5)).Size() > 0.43999)
		{
			const FVector P = Disc.Vertices[I];
			TestTrue(TEXT("Disc touches bore without penetration"), FMath::Abs(P.Size2D() - BoreRadius) < 1.e-5);
			const int32 Side = FMath::RoundToInt(FMath::Atan2(P.Y, P.X) * Params.SideCount / (2 * UE_PI));
			const int32 Stride = Params.SideCount + 1;
			int32 High = (Side + Params.SideCount) % Params.SideCount + Stride;
			while (High < Inner.Vertices.Num() && Inner.Vertices[High].Z < P.Z)
			{
				High += Stride;
			}
			if (!Inner.Vertices.IsValidIndex(High))
			{
				AddError(TEXT("Missing wall ring"));
				return false;
			}
			const int32 Low = High - Stride;
			const double T = (P.Z - Inner.Vertices[Low].Z) / (Inner.Vertices[High].Z - Inner.Vertices[Low].Z);
			const FVector Blend = FMath::Lerp(Inner.NodeBlend[Low], Inner.NodeBlend[High], T);
			TestTrue(TEXT("Wall UV1 matches disc UV0 at contact"), FVector2D(Blend.X, Blend.Y).Equals(UV, 1.e-6));
			TestTrue(TEXT("Contact samples only the diaphragm"), FMath::IsNearlyEqual(Blend.Z, 1.0, 1.e-6));
			const FVector Expected = FMath::Lerp(Inner.Normals[Low], Inner.Normals[High], T).GetSafeNormal();
			MinAlignment = FMath::Min(MinAlignment, FVector::DotProduct(Expected, Disc.Normals[I]));
		}
		Rim = FMath::Max(Rim, (UV - FVector2D(0.5, 0.5)).Size());
	}
	TestTrue(TEXT("Tangents follow the fillet"), MaxSkew < 1.e-5);
	TestTrue(TEXT("Both rims match the inner wall normals"), MinAlignment > 0.9999);
	FBambooStalkParams Wider = Params;
	Wider.DiaphragmBlendHeight = 3.f;
	TArray<FBambooMeshSection> WideSections;
	BuildFullSections(Wider, WideSections);
	const auto& WideWall = WideSections[FBambooGeometry::SectionInnerWall];
	// 默认倒角接触线外 3 cm 处应已完全恢复内壁纹理。
	const double End = NodeHeight(Wider) + Wider.DiaphragmFilletRadius + 0.375 * Wider.WallThickness + Wider.DiaphragmBlendHeight;
	const int32 EndIndex = WideWall.Vertices.IndexOfByPredicate([End](const FVector& P) { return FMath::Abs(P.Z - End) < 0.001; });
	TestTrue(TEXT("Blend ends at configured height"), WideWall.NodeBlend.IsValidIndex(EndIndex) && WideWall.NodeBlend[EndIndex].Z < 1.e-5);
	TestTrue(TEXT("Diaphragm meets the cut annulus"), FMath::IsNearlyEqual(Rim, 0.44, 1.e-5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooCutFaceUvTest,
	"Wind.Bamboo.Geometry.CutFaceUvMatchesTexture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooCutFaceUvTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);

	// 管壁：U 绕一圈 0..1、V 是节数（高度 / 节间高度），贴图的平铺比例与节环位置靠这两条
	const FBambooMeshSection& Outer = Sections[FBambooGeometry::SectionOuterWall];
	float MinU = TNumericLimits<float>::Max();
	float MaxU = TNumericLimits<float>::Lowest();
	float MinV = TNumericLimits<float>::Max();
	float MaxV = TNumericLimits<float>::Lowest();
	for (const FVector2D& UV : Outer.UVs)
	{
		MinU = FMath::Min(MinU, static_cast<float>(UV.X));
		MaxU = FMath::Max(MaxU, static_cast<float>(UV.X));
		MinV = FMath::Min(MinV, static_cast<float>(UV.Y));
		MaxV = FMath::Max(MaxV, static_cast<float>(UV.Y));
	}
	TestTrue(TEXT("The wall wraps exactly once around U"), MinU >= 0.0f && MaxU == 1.0f);

	// V 是「高度 / 节间高度」：节落在整数 V 上，带节环细节的外壁贴图才能对齐隆起
	const float BayHeight = Params.Height / FMath::Max(static_cast<float>(Params.NodeCount), 1.0f);
	TestTrue(TEXT("The wall V counts bays, so nodes land on integer V"),
		FMath::IsNearlyEqual(MinV, 0.0f, 0.001f)
		&& FMath::IsNearlyEqual(MaxV, Params.Height / BayHeight, 0.01f));

	// 断面：所有横切口（两端环带、隔膜、裁剪封口）都用 0.5 + 0.5 * 半径 / 外壁半径 的圆盘投影，
	// 管壁断面环因此压在圆盘的 0.44..0.5 上，正好对上 T_BambooCut_* 画的那一圈
	constexpr float InnerUVRadius = 0.44f;

	auto MaxCapRadius = [](const TArray<FVector2D>& UVs) -> float
	{
		float MaxRadius = 0.0f;
		for (const FVector2D& UV : UVs)
		{
			MaxRadius = FMath::Max(MaxRadius, static_cast<float>(FVector2D(UV.X - 0.5, UV.Y - 0.5).Size()));
		}
		return MaxRadius;
	};

	const float FullCapRadius = MaxCapRadius(Sections[FBambooGeometry::SectionCut].UVs);
	TestTrue(TEXT("The uncut annulus reaches the disc rim at 0.5"),
		FMath::Abs(FullCapRadius - 0.5f) < 0.01f);

	// 隔膜与管壁内圈都要落在同一个半径上：说明两者都按外壁半径归一化，隔膜没跑到外圈
	int32 VerticesAtInnerRim = 0;
	for (const FVector2D& UV : Sections[FBambooGeometry::SectionCut].UVs)
	{
		const float Radius = static_cast<float>(FVector2D(UV.X - 0.5, UV.Y - 0.5).Size());
		if (FMath::Abs(Radius - InnerUVRadius) < 0.01f)
		{
			++VerticesAtInnerRim;
		}
	}
	TestTrue(TEXT("Both annuli sample the inner cut rim"),
		VerticesAtInnerRim >= 2 * Params.SideCount);

	FBambooCutPlane Plane;
	Plane.Point = FVector(0.0f, 0.0f, 30.0f);
	Plane.Normal = FVector::UpVector;

	for (const bool bKeepNormalSide : { false, true })
	{
		TArray<FBambooMeshSection> Half;
		FBambooGeometry::ClipByPlane(Sections, Plane, bKeepNormalSide, 0.0f, Half);

		// 封口落在圆盘的管壁环带上：外圈到 0.5、内圈到 0.44（不是跑到贴图角落或圆心）
		const FBambooMeshSection& CutSection = Half[FBambooGeometry::SectionCut];
		float MinRadius = TNumericLimits<float>::Max();
		float MaxRadius = TNumericLimits<float>::Lowest();
		bool bInsideUnitSquare = true;
		for (int32 I = 0; I < CutSection.Vertices.Num(); ++I)
		{
			// Exclude the existing end faces and the diaphragm at the next node.
			if (!FMath::IsNearlyEqual(CutSection.Vertices[I].Z, Plane.Point.Z, 0.001))
			{
				continue;
			}
			const FVector2D& UV = CutSection.UVs[I];
			const float Radius = static_cast<float>(FVector2D(UV.X - 0.5, UV.Y - 0.5).Size());
			MinRadius = FMath::Min(MinRadius, Radius);
			MaxRadius = FMath::Max(MaxRadius, Radius);
			bInsideUnitSquare &= UV.X >= 0.0f && UV.X <= 1.0f && UV.Y >= 0.0f && UV.Y <= 1.0f;
		}

		TestTrue(TEXT("The cut cap stays inside the unit square"), bInsideUnitSquare);
		TestTrue(TEXT("The cut cap rim sits on the disc rim"), FMath::Abs(MaxRadius - 0.5f) < 0.01f);
		TestTrue(TEXT("The cut cap inner rim matches the wall thickness"),
			FMath::Abs(MinRadius - InnerUVRadius) < 0.02f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooHollowCutTest,
	"Wind.Bamboo.Geometry.ObliqueCutsKeepLumenOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBambooHollowCutTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Params = MakeTaperedStalkParams();
	Params.TaperRatio = 0.23f;
	Params.WallThickness = 0.8f;
	TArray<FBambooMeshSection> Sections;
	BuildFullSections(Params, Sections);
	for (int32 Step = 0; Step < 24; ++Step)
	{
		const double Angle = Step * UE_PI / 12.0;
		FBambooCutPlane Plane;
		Plane.Point = FVector(0, 0, Step % 2 ? 42.0 : 75.0);
		Plane.Normal = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 1.0).GetSafeNormal();
		for (bool bUpper : { false, true })
		{
			TArray<FBambooMeshSection> Half;
			const double Origin = bUpper ? Plane.Point.Z : 0.0;
			FBambooGeometry::ClipByPlane(Sections, Plane, bUpper, Origin, Half);
			if (!TestTrue(TEXT("Valid cut"), Half.IsValidIndex(FBambooGeometry::SectionCut)))
			{
				return false;
			}
			const FBambooMeshSection& Cap = Half[FBambooGeometry::SectionCut];
			int32 NumCapTriangles = 0;
			bool bHitsAxis = false;
			bool bAligned = true;
			for (int32 I = 0; I < Cap.Triangles.Num(); I += 3)
			{
				FVector2D XY[3];
				bool bOnPlane = true;
				for (int32 J = 0; J < 3; ++J)
				{
					const FVector P = Cap.Vertices[Cap.Triangles[I + J]] + FVector(0, 0, Origin);
					bOnPlane &= FMath::Abs(FVector::DotProduct(P - Plane.Point, Plane.Normal)) < 0.001;
					XY[J] = FVector2D(P.X, P.Y);
				}
				if (!bOnPlane)
				{
					continue;
				}
				++NumCapTriangles;
				bool bPositive = false;
				bool bNegative = false;
				for (int32 J = 0; J < 3; ++J)
				{
					const double Side = FVector2D::CrossProduct(XY[J], XY[(J + 1) % 3]);
					bPositive |= Side > 1.e-7;
					bNegative |= Side < -1.e-7;
					const FVector2D UV = Cap.UVs[Cap.Triangles[I + J]] - FVector2D(0.5, 0.5);
					const double R = UV.Size();
					bAligned &= (FMath::Abs(R - 0.44) < 1.e-5 || FMath::Abs(R - 0.5) < 1.e-5)
						&& UV.GetSafeNormal().Equals(XY[J].GetSafeNormal(), 1.e-5);
				}
				bHitsAxis |= !bPositive || !bNegative;
			}
			TestTrue(TEXT("Both cut rims are populated"), NumCapTriangles >= 2 * Params.SideCount);
			TestFalse(TEXT("No new triangle spans the lumen"), bHitsAxis);
			TestTrue(TEXT("Rim UVs follow both wall contours"), bAligned);
			TestEqual(TEXT("Cut stays closed"), AnalyzeEdges(Half).OpenEdges, 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooSequentialCutsTest,
	"Wind.Bamboo.Geometry.SequentialCutsStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooSequentialCutsTest::RunTest(const FString& Parameters)
{
	const FBambooStalkParams Params = MakeTaperedStalkParams();

	TArray<FBambooMeshSection> Standing;
	BuildFullSections(Params, Standing);
	const float FullVolume = FBambooGeometry::ComputeVolume(Standing);

	// 一节一节往下剁：每一刀都只作用在上一次剩下的那一段上（ABambooStalk 的重复砍就是这么做）
	float SumPieces = 0.0f;
	float CutHeight = 80.0f;
	for (int32 Step = 0; Step < 3; ++Step)
	{
		FBambooCutPlane Plane;
		Plane.Point = FVector(0.0f, 0.0f, CutHeight);
		Plane.Normal = (Step % 2 == 0) ? FVector(0.6f, 0.0f, 1.0f).GetSafeNormal() : FVector::UpVector;

		TArray<FBambooMeshSection> Stump;
		TArray<FBambooMeshSection> Piece;
		FBambooGeometry::ClipByPlane(Standing, Plane, false, 0.0f, Stump);
		FBambooGeometry::ClipByPlane(Standing, Plane, true, 0.0f, Piece);

		TestTrue(TEXT("Every cut removes a piece"), FBambooGeometry::HasGeometry(Piece));
		TestEqual(TEXT("The remaining stump stays a closed mesh"), AnalyzeEdges(Stump).OpenEdges, 0);

		SumPieces += FBambooGeometry::ComputeVolume(Piece);
		Standing = MoveTemp(Stump);
		CutHeight -= 25.0f;
	}

	TestTrue(TEXT("The sliced-off pieces plus the final stump add up to the whole stalk"),
		FMath::Abs(SumPieces + FBambooGeometry::ComputeVolume(Standing) - FullVolume) < FullVolume * 0.002f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooBranchTest, "Wind.Bamboo.Branches.GenerationAndCuts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooBranchTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Stalk;
	Stalk.NodeCount = 5;
	FBambooBranchParams Params;
	Params.BranchSet = NewObject<UBambooBranchSet>();
	auto& Variant = Params.BranchSet->Variants.AddDefaulted_GetRef();
	Variant.Mesh = NewObject<UStaticMesh>();
	Variant.RootOffset = FVector(1, 2, 3);
	Params.StartHeightRatio = 0.f;
	Params.BranchProbability = 1.f;
	Params.MinBranchesPerNode = Params.MaxBranchesPerNode = 2;
	const auto First = BambooBranches::Generate(Stalk, Params);
	const auto Second = BambooBranches::Generate(Stalk, Params);
	if (!TestEqual(TEXT("Two branches per internal node"), First.Num(), 8)
		|| !TestEqual(TEXT("Repeatable count"), Second.Num(), First.Num()))
	{
		return false;
	}
	for (int32 I = 0; I < First.Num(); ++I)
	{
		const auto& Item = First[I];
		TestTrue(TEXT("Stable transform"), Item.LocalTransform.Equals(Second[I].LocalTransform));
		const FVector Root = Item.LocalTransform.TransformPosition(Variant.RootOffset);
		TestTrue(TEXT("Inset measured from attachment"), FMath::IsNearlyEqual(
			FVector::Distance(Root, Item.Anchor), double(Params.RootInset), 1.e-5));
	}
	// 无需生成渲染组件即可检查整冠模式的平面限制。
	auto* Crown = NewObject<UBambooBranchComponent>();
	Params.bCutBelowBranchesOnly = true;
	Crown->Rebuild(Stalk, Params, {});
	FBambooCutPlane Limit;
	Limit.Point.Z = First[0].Anchor.Z;
	TestFalse(TEXT("Cut at lowest root rejected"), Crown->AllowsCut(Limit));
	Limit.Point.Z -= 1.0;
	TestTrue(TEXT("Horizontal cut below crown allowed"), Crown->AllowsCut(Limit));
	Limit.Normal = FVector(1, 0, 1).GetSafeNormal();
	TestFalse(TEXT("Sloping cut reaches crown"), Crown->AllowsCut(Limit));
	Limit.Point.Z -= 20.0;
	TestTrue(TEXT("Low sloping cut allowed"), Crown->AllowsCut(Limit));
	Crown->Rebuild(Stalk, Params, {Limit});
	Limit.Point.Z += 50.0;
	TestTrue(TEXT("Bare stump has no crown restriction"), Crown->AllowsCut(Limit));
	Params.bEnableBranches = false;
	TestTrue(TEXT("Disabled stalk is bare"), BambooBranches::Generate(Stalk, Params).IsEmpty());

	// 同节的两个枝条分列斜切面两侧，模型原点和实际连接点分开判断。
	TArray<FBambooBranchInstance> Standing;
	for (const FVector& Root : { FVector(3, 0, 100), FVector(-3, 0, 100), FVector(0, 2, 50) })
	{
		Standing.Add({0, Root, FTransform(Root + FVector(0, 0, 10))});
	}
	const FTransform StalkWorld(FRotator(20, 45, 0), FVector(500, -90, 30), FVector(1.3));
	const FTransform PieceWorld = FTransform(FVector(0, 0, 100)) * StalkWorld;
	const FTransform Expected = Standing[0].LocalTransform * StalkWorld;
	FBambooCutPlane Plane;
	Plane.Normal = FVector(1, 0, 1).GetSafeNormal();
	Plane.Point = FVector(0, 0, 100);
	TArray<FBambooBranchInstance> Piece;
	BambooBranches::Split(Standing, Plane, StalkWorld.GetRelativeTransform(PieceWorld), Piece);
	if (!TestEqual(TEXT("Oblique cut splits a node"), Piece.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("Branch stays in place"), (Piece[0].LocalTransform * PieceWorld).Equals(Expected));
	Plane.Point.Z = 70;
	Plane.Normal = FVector::UpVector;
	BambooBranches::Split(Standing, Plane, FTransform::Identity, Piece);
	TestEqual(TEXT("Second cut transfers only remaining upper branch"), Piece.Num(), 1);
	TestEqual(TEXT("Lowest branch remains"), Standing.Num(), 1);
	return true;
}

#endif
