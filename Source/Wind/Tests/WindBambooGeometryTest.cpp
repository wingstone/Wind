// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "BambooTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooCutAtNodeTest,
	"Wind.Bamboo.Geometry.CutAtNode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooCutAtNodeTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Params;
	Params.Height = 100.0f;
	Params.NodeCount = 2;
	Params.SideCount = 16;
	Params.StepsPerBay = 4;

	FBambooCutPlane CutPlane;
	CutPlane.Point = FVector(0.0f, 0.0f, 50.0f);
	CutPlane.Normal = FVector::UpVector;

	for (const FBambooGeometry::ECutSide CutSide : { FBambooGeometry::ECutSide::Top, FBambooGeometry::ECutSide::Bottom })
	{
		TArray<FBambooMeshSection> Sections;
		FBambooGeometry::BuildSection(Params, 0.0f, Params.Height, Sections, 0.0f, CutSide, &CutPlane);

		const int32 ExpectedTriangleIndices = 24 * Params.SideCount - 6;
		TestEqual(
			CutSide == FBambooGeometry::ECutSide::Top
				? TEXT("A node-aligned stump cut includes the entire diaphragm")
				: TEXT("A node-aligned piece cut includes the entire diaphragm"),
			Sections[FBambooGeometry::SectionCut].Triangles.Num(),
			ExpectedTriangleIndices);

		const float NodeHeight = Params.Height / static_cast<float>(Params.NodeCount);
		const float SupportHeight = NodeHeight
			+ (CutSide == FBambooGeometry::ECutSide::Top ? -0.25f : 0.25f);
		const float SupportRadius = FBambooGeometry::RadiusAtHeight(Params, SupportHeight);
		int32 SupportRingVertices = 0;
		for (const FVector& Vertex : Sections[FBambooGeometry::SectionOuterWall].Vertices)
		{
			const float Radius = static_cast<float>(FVector2D(Vertex.X, Vertex.Y).Size());
			if (FMath::IsNearlyEqual(static_cast<float>(Vertex.Z), SupportHeight, 0.001f)
				&& Radius > SupportRadius * 0.98f)
			{
				++SupportRingVertices;
			}
		}
		TestEqual(TEXT("The cut keeps a nearby collar profile ring"), SupportRingVertices, Params.SideCount);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooObliqueCutThroughNodeTest,
	"Wind.Bamboo.Geometry.ObliqueCutThroughNode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooObliqueCutThroughNodeTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Params;
	Params.Height = 100.0f;
	Params.NodeCount = 2;
	Params.SideCount = 16;
	Params.StepsPerBay = 4;

	FBambooCutPlane CutPlane;
	CutPlane.Point = FVector(0.0f, 0.0f, 50.0f);
	CutPlane.Normal = FVector(1.0f, 0.0f, 1.0f).GetSafeNormal();

	for (const FBambooGeometry::ECutSide CutSide : { FBambooGeometry::ECutSide::Top, FBambooGeometry::ECutSide::Bottom })
	{
		TArray<FBambooMeshSection> Sections;
		FBambooGeometry::BuildSection(Params, 0.0f, Params.Height, Sections, 0.0f, CutSide, &CutPlane);

		const int32 CutTriangleIndices = Sections[FBambooGeometry::SectionCut].Triangles.Num();
		TestTrue(TEXT("A crossing cut keeps a clipped portion of the node diaphragm"),
			CutTriangleIndices > 12 * Params.SideCount && CutTriangleIndices < 24 * Params.SideCount - 6);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooCutRetainsNodeCollarTest,
	"Wind.Bamboo.Geometry.CutRetainsNodeCollar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooCutRetainsNodeCollarTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Params;
	Params.Height = 100.0f;
	Params.NodeCount = 2;
	Params.SideCount = 16;
	Params.StepsPerBay = 4;

	FBambooCutPlane CutPlane;
	CutPlane.Point = FVector(0.0f, 0.0f, 50.0f);
	CutPlane.Normal = FVector(1.0f, 0.0f, 1.0f).GetSafeNormal();

	TArray<FBambooMeshSection> Sections;
	FBambooGeometry::BuildSection(Params, 0.0f, Params.Height, Sections, 0.0f,
		FBambooGeometry::ECutSide::Top, &CutPlane);

	const float NodeHeight = Params.Height / static_cast<float>(Params.NodeCount);
	const float NodeRadius = FBambooGeometry::RadiusAtHeight(Params, NodeHeight);
	int32 CollarVerticesAtNode = 0;
	for (const FVector& Vertex : Sections[FBambooGeometry::SectionOuterWall].Vertices)
	{
		const float Radius = static_cast<float>(FVector2D(Vertex.X, Vertex.Y).Size());
		if (FMath::IsNearlyEqual(static_cast<float>(Vertex.Z), NodeHeight, 0.001f)
			&& Radius > NodeRadius * 0.98f)
		{
			++CollarVerticesAtNode;
		}
	}

	TestTrue(TEXT("The cut preserves the collar profile in the retained half"),
		CollarVerticesAtNode >= Params.SideCount / 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBambooDiaphragmThicknessTest,
	"Wind.Bamboo.Geometry.DiaphragmThickensAtWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBambooDiaphragmThicknessTest::RunTest(const FString& Parameters)
{
	FBambooStalkParams Params;
	Params.Height = 100.0f;
	Params.NodeCount = 2;
	Params.SideCount = 16;
	Params.StepsPerBay = 4;

	TArray<FBambooMeshSection> Sections;
	FBambooGeometry::BuildSection(Params, 0.0f, Params.Height, Sections);

	const float NodeHeight = Params.Height / static_cast<float>(Params.NodeCount);
	const float InnerRadius = FMath::Max(0.6f,
		FBambooGeometry::RadiusAtHeight(Params, NodeHeight) - Params.WallThickness);
	float CenterMinHeight = TNumericLimits<float>::Max();
	float CenterMaxHeight = TNumericLimits<float>::Lowest();
	float EdgeMinHeight = TNumericLimits<float>::Max();
	float EdgeMaxHeight = TNumericLimits<float>::Lowest();

	for (const FVector& Vertex : Sections[FBambooGeometry::SectionCut].Vertices)
	{
		const float LocalHeight = static_cast<float>(Vertex.Z);
		if (FMath::Abs(LocalHeight - NodeHeight) > 1.0f)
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

#endif
