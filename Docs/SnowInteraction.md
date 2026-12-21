# 积雪交互方案 · Mesh 深度捕捉与离线地表

**在 Fluid2DSystem 内增加 SnowDeformation 层。** 用向上的正交 Capture 获取动态 Mesh 的下表面，用 OfflineHeightMap 的 GlobalOfflineHeightMap 还原静态裸地高度。雪厚 H 为全局常数，单位 cm，沿世界 +Z 计算。每个世界 XY 只处理一层地表，支持斜坡。首版仅改变视觉，不改碰撞，历史保留在玩家附近。

## 在关卡中启用

1. 确认关卡有已烘焙的 OfflineHeightMapActor，包含 GlobalOfflineHeightMap 和 SubTexture 瓦片索引。雪层使用第一个满足条件的 Actor，不依赖 ESM 开关。
2. 放置 Fluid2DFluidConfigActor，选择 SnowDeformation 并保持 Enabled。默认厚度 20 cm，穿地容差 5 cm，窗口 16 m、1024²。项目设置的模拟总开关需要开启。雪层每个游戏帧处理一次，水层步长和速度参数不影响雪层。
3. 给角色或车辆添加 Fluid2DSnowInteractionComponent。MeshTag 留空会收集本 Actor 的可见 Mesh，填入组件标签可只选鞋、轮胎或身体。需在 PIE 或游戏中运行。
4. 在雪面材质的 Custom 节点添加 Include File Paths 条目 `/Plugin/Fluid2DSystem/Private/SnowMaterial.ush`。输入 WorldXY 接 Absolute World Position（排除材质偏移）的 RG，输出 Float2。代码如下。

```hlsl
return Fluid2DSampleSnow(WorldXY);
```

裸地网格将 R 乘 (0,0,1) 接入 WPO。已建好雪厚的网格使用 -G 作为相对 Z 偏移。G 为有符号压深，正值表示下陷，负值表示隆起。无原图时仍有基础厚度，无法产生新压痕。

## 材质获取雪脊、形变范围与平滑法线

沿用上面的 Include File Paths 和 WorldXY。Custom 节点主输出为 Float1，仅保留 DeformationMask 和 SnowNormalWS 两个 Additional Outputs。旧函数仍可单独用于顶点位移。

| 输出 | 类型 | 含义 |
|---|---|---|
| 主输出 FinalDepth | Float1 | 包含雪脊的最终压深，单位 cm。下陷为正，隆起为负。已有雪厚的表面用 -FinalDepth 做 Z 位移 |
| DeformationMask | Float1 | 包含压痕和雪脊，绝对形变从 0 到 0.25 cm 平滑过渡到 1 |
| SnowNormalWS | Float3 | 世界 XY 高度场的单位法线，未形变处为 (0,0,1) |

```hlsl
return Fluid2DSampleSnowSurface(WorldXY, DeformationMask, SnowNormalWS);
```

平地使用世界空间法线。斜坡需把形变坡度叠加到未形变地表法线 BaseNormalWS 上。若材质启用 Tangent Space Normal，再用 TransformVector 将结果从 World 转到 Tangent。避免对已经包含雪痕的几何法线重复叠加。

```hlsl
float2 slope = BaseNormalWS.xy / max(BaseNormalWS.z, 0.001)
             + SnowNormalWS.xy / max(SnowNormalWS.z, 0.001);
return normalize(float3(slope, 1));
```

只需要高度时可直接使用 `return Fluid2DSampleSnow(WorldXY).g;`。两种接口返回相同的有符号压深。

原始压深 D 独立保存。先对 D 做水平和垂直各 9 次采样的可分离高斯模糊，得到 B。将 B 除以雪厚 H 并限制在 [0,1]，再计算向上位移曲线 `S = sin(lerp(π, -π/2, saturate(B/H)))`。B 为 0 时直接取 0。按材质向下为正的约定，`FinalDepth = -H * S * (S > 0 ? RidgeStrength : 1)`。B 为 H/3 时雪脊最高，2H/3 时回到雪面，超过 2H/3 才出现下陷。窄小或很浅的接触可能只产生隆起。RidgeWidth 为采样半径，默认 6 cm，标准差为半径的一半。RidgeStrength 默认 0.18。任一设为 0 即跳过模糊。雪脊不写回接触历史，站立不会持续堆高。由 FinalDepth 计算形变遮罩和中心差分法线，仅对法线再做 3×3 加权平滑。1024² 时双缓冲压深之外还需 2 MiB 最终深度、8 MiB 表面纹理及开启隆起时的 2 MiB 临时水平模糊纹理。

参考 [SIGGRAPH 2020 的 The Technical Art of The Last of Us Part II](https://www.advances.realtimerendering.com/s2020/index.html) 中的可变形积雪与高度图主题。以上采样核、通道和参数为本项目实现。

## 交互区域如何确定

对每个 XY，裸地高度为 G，初始雪面为 G+H。由下往上看到的最近 Mesh 高度为 B。有效 Mesh 落在雪面以下时，压深为 clamp(G+H-B, 0, H)。Capture 的投影轮廓给出候选区域，逐像素高度测试决定实际接触区域。脚抬起后保留旧压痕。

例如 H=20 cm，水平鞋底 B=115 cm。坡下 G=90 cm 时鞋底悬空，坡中 G=100 cm 时压入 5 cm，坡上 G=110 cm 时压入 15 cm。同一只脚只在坡上接触的部分留下印记。

## 每帧流程

1. **对齐窗口。** 以玩家为中心，窗口原点对齐整像素。先滚动历史，重叠区保留，新区域清零，瞬移超过窗口宽度时重置。每个像素按中心点还原 WorldXY。捕捉和求解共享同一份窗口变换、帧号与有效范围。
2. **捕捉动态 Mesh。** 在动画姿态更新后，用正交 SceneCapture2D 从参与物最低点下方沿 +Z 捕捉，近远面覆盖交互物包围盒。ShowOnly 列表只收集已注册的骨骼和静态网格组件，排除地形、雪面、植被与特效。包围盒只用于粗筛。使用 SCS_SceneDepth、R32F，关闭时间抖动，检查鞋底面剔除、蒙皮、遮罩材质与 LOD。无交互物时跳过捕捉并显式标记本帧无命中。
3. **还原下表面。** 用当次捕捉的实际视图投影将 WorldXY 映射到 CaptureUV，处理轴向翻转。点采样深度，先排除背景、越界和非有限值。若线性深度从视图原点起算，B=ViewOriginZ+DepthCm。正交近平面偏移须用已知高度平板校准。不能直接把设备深度当厘米。每帧匹配已完成的捕捉与矩阵，禁止用新窗口读取旧图。
4. **读取地表并更新历史。** 采样下节的原始全局图。每份有效捕捉至少消费一次，避免低频模拟漏掉短暂触地。没有新命中时保留历史。输出压深 D 给地表材质。
5. **显示雪面。** 用未位移 WorldXY 采样 D。裸地网格沿 Z 偏移 H-D，已建好雪厚的网格偏移 -D。用实际网格作为位移基准，避免把离线图的台阶复制到画面。由压深梯度修正法线，窗口边缘仅淡出 D。足够密的网格再启用几何位移，远处保留基础雪厚。

## GlobalOfflineHeightMap 接入

- [OfflineHeightMapActor.h](../Plugins/OfflineHeightMap/Source/OfflineHeightMapRuntime/Public/OfflineHeightMapActor.h) 中 GlobalOfflineHeightMap 是原图软引用。[Subsystem](../Plugins/OfflineHeightMap/Source/OfflineHeightMapRuntime/Private/OfflineHeightMapSubsystem.cpp) 已有全局 ESM 加载路径。雪层单独异步加载原图并持有加载句柄，独立于 ESM 开关。原图未就绪时跳过写入，禁止用黑图当作地面。
- [烘焙器](../Plugins/OfflineHeightMap/Source/OfflineHeightMapEditor/Private/WorldPartitionOfflineHeightMapBuilder.cpp) 按瓦片索引拼图。XY 原点为最小瓦片索引乘瓦片世界尺寸，范围为瓦片数乘瓦片世界尺寸。运行时从 SubTexture 的索引范围计算。GlobalUV=(WorldXY-OriginXY)/ExtentXY，验证轴向及半像素偏移。超界直接跳过。
- Z 使用 GetOfflineHeightMapSavedCaptureBounds() 的归一化范围。原图存自上而下的深度 d，G=lerp(MaxZ, MinZ, d)。空白区可能与最低地面同为 1，不能单靠白值区分。首版限定在已知有效地表，含空洞的地图需额外烘焙有效位。烘焙时排除树冠、可移动物和雪面。
- GlobalHeightMapMaxResolution 默认 2048。若覆盖 1 km，每像素约 49 cm。平滑连续坡面可双线性插值，台阶和陡坎可能产生错误接触。先比较离线高度与实测地面，再决定是否提高全局烘焙分辨率。提高动态捕捉精度无法修正地表误差。

## 求解与边界

~~~hlsl
// 单位 cm。无效深度已在采样阶段剔除。
float D = clamp(PreviousDepth, 0, H);
if (GroundValid && CaptureHit)
{
    float G = lerp(MaxZ, MinZ, GroundDepth01);
    float B = MeshBottomZ;
    if (B >= G - GroundToleranceCm && B < G + H)
        D = max(D, clamp(G + H - B, 0, H));
}
NextDepth[Pixel] = D;
~~~

单次向上捕捉只能看到最低表面。首版假定参与 Mesh 位于地表上方，允许小幅穿地。超过容差的像素会被丢弃，严重穿地会导致脚印中间空洞，地下物也可能挡住有效物体。若必须支持深穿地，优先用自定义捕捉 Pass 在深度测试写入前筛除无效地下片元，并对穿地实体补充上下界判断。也可增加向下捕捉验证同一物体的最高点，不能把不同物体的上下界直接拼成一个实体。

角色如果始终踩在裸地碰撞面，脚底会压穿全部雪厚。想保留部分厚度时，需增加最大压深限制或调整足部 IK。首版不自动恢复，不引入降雪和风场依赖。

## 验收清单与后续优化

1. OfflineHeightMap 提供原图、XY 映射、Z 范围和就绪状态。Fluid2DSystem 单向引用 OfflineHeightMapRuntime。先在四角、中心、斜坡及瓦片边界对比已知高度。
2. 实现独立捕捉组件和 ShowOnly 注册。用非对称鞋底检查左右翻转。调试视图依次显示 G、B、G+H-B、有效接触和历史 D。
3. 在 [Fluid2DFieldSceneExtension](../Plugins/Fluid2DSystem/Source/Fluid2DSystemRuntime/Private/Fluid2DFieldSceneExtension.cpp) 复用滚动、RDG 调度和材质输出。雪层独立读取 Capture，不经过水面加法交互队列，不分配速度场。仅主视图驱动一次更新，避免 Capture 触发递归。
4. 建议从 16 m × 16 m、1024² 开始，约 1.56 cm/像素。R32F 捕捉颜色目标与双缓冲 R16F 压深合计 8 MiB，另计深度附件、全局图及临时资源。分测捕捉绘制和求解耗时。高速车辙若断裂，先评估增加捕捉频率或沿运动路径补采样。
5. 验收平地、斜坡、单脚悬空、侧身倒地、站立不加深、抬脚留痕、传送重置和资源未加载。分别测量地表高度误差、Mesh 高度误差及最终压深，定位误差来源。

## 从公开分享提取的设计依据

| 游戏与资料 | 公开内容 | 对本项目的取舍 |
|---|---|---|
| [《蝙蝠侠：阿卡姆起源》GDC 2014](https://www.gdcvault.com/play/1020177/Deformable-Snow-Rendering-in-Batman) | 讨论如何获取任意形状的变形，覆盖站立、战斗和摔倒 | 统一接触数据，脚底、身体和车轮都可写入。直接从下方捕捉参与交互的 Mesh 轮廓 |
| [《古墓丽影：崛起》SIGGRAPH 2015](https://history.siggraph.org/wp-content/uploads/2022/10/2015-Talks-Michels_Labs-R_D-Rendering-Techniques-in-Rise-of-the-Tomb-Raider.pdf) 与 [GPU Pro 7 第 13 页](https://api.pageplace.de/preview/DT0400.9781498742542_A37765478/preview-9781498742542_A37765478.pdf#page=28) | 用计算着色器与硬件细分解耦变形和原始雪网格，并讨论回填时雪脊向内移动的问题 | 保存世界空间压痕，渲染端按距离选择法线和位移。回填时保持雪脊位置稳定 |
| [《刺客信条：影》Inside Anvil](https://www.ubisoft.com/en-gb/news/ignt.59546/les-coulisses-d-anvil-la-technologie-derri-re-assassin-s-creed-shadows) | Atmos 协调降水、风和其他环境变化 | 借鉴环境系统分工，天气提供降雪速率。该分享用于天气联动参考，未据此推断脚印算法 |
