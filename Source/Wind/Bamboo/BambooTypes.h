// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BambooTypes.generated.h"

class UProceduralMeshComponent;

/**
 * 一根竹子的外形参数。高度与半径都使用 Actor 本地空间，单位厘米，Z 轴向上。
 *
 * 比例参考常见的 5 m 竹材：高 500、直径 10、壁厚 6 mm、8 个节。
 */
USTRUCT(BlueprintType)
struct FBambooStalkParams
{
	GENERATED_BODY()

	/** 整根竹子的高度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "50"))
	float Height = 500.0f;

	/** 根部半径（直径的一半）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "1"))
	float BaseRadius = 5.0f;

	/** 壁厚。竹子是中空的，内壁半径 = 外壁半径 - 壁厚。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float WallThickness = 0.6f;

	/** 整根竹子上的节数（不是节间的数量）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "32"))
	int32 NodeCount = 8;

	/** 横截面边数，越大越圆。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "3", ClampMax = "64"))
	int32 SideCount = 48;

	/** 每个节间的纵向采样数，决定竹杆本身的光滑度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "1", ClampMax = "32"))
	int32 StepsPerBay = 10;

	/** 从根到梢的收缩比例：梢部半径 = 根部半径 × (1 - TaperRatio)。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "0.9"))
	float TaperRatio = 0.1f;

	/** 节环的隆起高度（半径放大比例）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float CollarStrength = 0.075f;

	/** 节环主隆起的宽度，越大节看起来越"缓"。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0.1"))
	float CollarWidth = 1.8f;

	/**
	 * 节内隔膜与内壁交接处的倒角半径：隔膜的上下表面在这里各用一段圆弧平滑地长进竹壁，
	 * 而不是在内壁上直接折成直角。设为 0 就退回硬边接口。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float DiaphragmFilletRadius = 0.7f;

	/** 竹青（外壁）颜色，写进顶点色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	FLinearColor OuterColor = FLinearColor(0.105f, 0.235f, 0.075f);

	/** 内壁颜色，写进顶点色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	FLinearColor InnerColor = FLinearColor(0.48f, 0.36f, 0.19f);

	/** 切口截面（上下环带与节内隔膜）颜色，写进顶点色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	FLinearColor CutColor = FLinearColor(0.66f, 0.53f, 0.31f);
};

/** 斜切口所在的平面（Actor 本地空间）。Normal 指向被切掉的那一半。 */
struct FBambooCutPlane
{
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;

	/** 法线必须大致朝上，切口才能把竹子分成上下两段。 */
	bool IsValid() const
	{
		return Normal.Z > KINDA_SMALL_NUMBER && Normal.SizeSquared() > KINDA_SMALL_NUMBER;
	}

	/** 平面上某个水平位置的高度。 */
	float HeightAt(float X, float Y) const
	{
		return static_cast<float>(Point.Z)
			- (static_cast<float>(Normal.X) * (X - static_cast<float>(Point.X))
				+ static_cast<float>(Normal.Y) * (Y - static_cast<float>(Point.Y))) / static_cast<float>(Normal.Z);
	}

	/** 平面在竹子轴心（本地 X = Y = 0）处的高度。 */
	float AxisHeight() const { return HeightAt(0.0f, 0.0f); }
};

/** 一刀砍下去带给断竹的冲击参数（世界空间）。 */
struct FBambooCutImpact
{
	/** 命中点：冲量作用在这里，断竹自然会翻滚。 */
	FVector Point = FVector::ZeroVector;

	/** 倒下方向，通常取刀身运动方向的水平分量。 */
	FVector Direction = FVector::ForwardVector;

	/** 砍击速度（厘米/秒），决定断竹被甩出去多快。 */
	float Speed = 0.0f;
};

/** 一段网格。竹子的每个材质槽对应一段：0 = 竹青外壁，1 = 内壁，2 = 切口截面。 */
struct FBambooMeshSection
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FVector> TangentX;
	FLinearColor Color = FLinearColor::White;
};

/**
 * 竹筒的几何生成，纯数据、不依赖组件，方便单独测试。
 *
 * 造型参考 Blender 的 "Cuttable Bamboo Generator"：中空管壁（外壁 + 内壁 + 上下环状切口）、
 * 节环处的高斯隆起、边缘增厚的节内隔膜、轻微的自然收缩与不规则。
 *
 * 切口可以是斜的，而且是**真正的平面**：先把整根竹子建成闭合网格，再用平面把它切成两半，
 * 切口处按平面重新封口。裁剪只认三角网格、不依赖圆柱参数化，所以内外壁、节环与节内隔膜
 * 都会沿同一个平面被切开，两段拼回去严丝合缝。
 */
struct FBambooGeometry
{
	/** 三个材质槽在 FBambooMeshSection 数组中的下标。 */
	static constexpr int32 SectionOuterWall = 0;
	static constexpr int32 SectionInnerWall = 1;
	static constexpr int32 SectionCut = 2;
	static constexpr int32 SectionCount = 3;

	/** 节环在指定高度上带来的半径放大比例。 */
	static float NodeCollar(const FBambooStalkParams& Params, float Height);

	/** 指定高度处的**外壁**半径，含收缩、自然不规则与节环隆起。 */
	static float RadiusAtHeight(const FBambooStalkParams& Params, float Height);

	/**
	 * 所有横切口（竹筒两端的环带、裁剪出来的封口、节内隔膜）共用的 UV：
	 * 以竹轴为中心、外壁半径为 0.5 的平面投影，也就是 ``0.5 + 0.5 * (X, Y) / OuterRadius``。
	 *
	 * 这样管壁断面环永远落在贴图圆盘的 0.44..0.5（默认半径 5 cm、壁厚 0.6 cm），
	 * 隔膜占住中间的 0..0.44，斜切时也不会跑偏——程序化贴图
	 * ``Tools/generate_bamboo_textures.py`` 里的 ``T_BambooCut_*`` 就是按这条约定画的。
	 */
	static FVector2D CutFaceUV(float X, float Y, float OuterRadius);

	/**
	 * 生成 [BottomHeight, TopHeight] 区间内的一段中空竹筒（两端都是水平截面，不做任何裁剪）。
	 * 顶点位于 Actor 本地空间，Z 就是绝对高度；区间退化时每一段都是空的。
	 *
	 * UV：管壁是「U 绕一圈 0..1、V = 绝对高度（米）」，横切口走 CutFaceUV。
	 */
	static void BuildSection(const FBambooStalkParams& Params, float BottomHeight, float TopHeight,
		TArray<FBambooMeshSection>& OutSections);

	/**
	 * 用平面把整段网格切成两半，并沿平面补上封口（写进 SectionCut 段）。
	 *
	 * 算法只用到三角形与平面的关系（逐三角形切成多边形 + 把切口线段串成闭环再三角化），
	 * 与圆柱参数化无关：切口一定落在平面上，中空管壁、节环与节内隔膜都会被同一条平面切开，
	 * 且两半在切口处共享同一圈边界点，拼回去严丝合缝。
	 *
	 * bKeepNormalSide 为 true 时保留法线正侧（倒下的那一段），false 保留负侧（树桩）。
	 * MeshOriginHeight 会从所有输出顶点的 Z 上减掉，让断竹以切口为网格原点。
	 * CapDiscRadius 是新封口做 UV 用的外壁半径（走 CutFaceUV），取切口处的外壁半径即可。
	 */
	static void ClipByPlane(const TArray<FBambooMeshSection>& InSections, const FBambooCutPlane& Plane,
		bool bKeepNormalSide, float MeshOriginHeight, float CapDiscRadius,
		TArray<FBambooMeshSection>& OutSections);

	/** 平面在网格上覆盖的最低 / 最高位置，用来确认切口落在竹子内部。 */
	static void GetPlaneHeightRange(const TArray<FBambooMeshSection>& Sections, const FBambooCutPlane& Plane,
		float& OutMinHeight, float& OutMaxHeight);

	/** 这一段网格里是否还有三角形。 */
	static bool HasGeometry(const TArray<FBambooMeshSection>& Sections);

	/** 闭合网格的体积（立方厘米）。裁剪后的两半都是闭合的，量出来就是真实竹材体积。 */
	static float ComputeVolume(const TArray<FBambooMeshSection>& Sections);
	static float ComputeVolume(const TArray<FVector>& Vertices, const TArray<int32>& Triangles);

	/** 把生成好的分段写进组件，每段一个材质槽。 */
	static void ApplyToComponent(UProceduralMeshComponent* Component, const TArray<FBambooMeshSection>& Sections);
};
