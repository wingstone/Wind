# UE 5.8 Eye 材质接线指南（r.IrisNormal=1）

适用于 Wind 项目中将材质主节点的 **Shading Model** 设为 **Eye** 的实时渲染材质。项目配置见 [DefaultEngine.ini](../Config/DefaultEngine.ini)。

```ini
r.IrisNormal=1
r.Substrate=True
r.Substrate.ProjectGBufferFormat=0
```

开启 `r.IrisNormal` 后，可以分别控制三个方向。**Normal** 决定角膜高光，**ClearCoatBottomNormal** 决定虹膜纹理如何受光，**Tangent Output** 提供计算聚光方向所需的虹膜平面法线。

## 1. 快速接线

以下示例假设模型已有凸起的角膜，材质开启 **Tangent Space Normal**，眼球局部 +X 指向瞳孔正前方。数值均为调试起点，实际效果取决于模型和灯光。

| 输入来源 | 接到 | 作用 |
| --- | --- | --- |
| 眼球颜色贴图 RGB | Base Color | 提供眼白、虹膜和瞳孔的颜色 |
| 标量 0.1 | Roughness | 控制外表面高光的宽度 |
| 切线空间向量 (0, 0, 1) 或保持未连接 | Normal | 保留模型的平滑角膜法线 |
| 虹膜遮罩 R 通道 | Iris Mask | 白色为虹膜，黑色为眼白，灰色为过渡区 |
| 标量 0.25 | Iris Distance | 调节虹膜聚光方向 |
| 虹膜法线贴图，经法线采样器解码 | ClearCoatBottomNormal | 控制虹膜纤维的明暗细节 |
| (1, 0, 0) → TransformVector（Local → World）→ Normalize | Tangent Output | 提供世界空间的虹膜平面法线 |
| AO 贴图或常量 1 | Ambient Occlusion | 控制间接光遮蔽 |

在材质图空白处搜索并添加 **ClearCoatBottomNormal** 和 **Tangent Output** 两个独立输出节点。后者与主节点的 Tangent 引脚用途不同。

### 其他输入与属性

| 名称 | 含义与建议 |
| --- | --- |
| Curvature | 复用 Metallic 引脚。传统移动端 Eye 路径可用它控制预积分次表面散射的曲率，桌面延迟渲染通常留空。 |
| Specular | 传统桌面延迟路径在开启虹膜法线后将解码值设为 0.25。Substrate 传统 Eye 转换调用的重载使用默认 F0 0.028。两者分别是材质参数和法向入射反射率，不能直接比较。 |
| Subsurface Profile | 在材质属性中选择次表面散射配置，影响眼白等区域的散射表现。 |
| Emissive Color | 自发光，通常为 0。 |
| World Position Offset | 顶点位置偏移，按需使用。 |
| Pixel Depth Offset | 像素深度偏移，通常留空。 |

## 2. 三种法线怎么选

### Normal · 角膜外表面

高光和环境反射随角膜曲面变化。将强烈的虹膜放射纹接到这里，会让外层高光也呈现纤维纹理。需要湿润、平滑的高光时，保留模型法线或只叠加微弱的外表面细节。

### ClearCoatBottomNormal · 虹膜细节

Eye 复用这个节点传入虹膜法线。开启 **Tangent Space Normal** 时输入切线空间法线，关闭时输入世界空间法线。若虹膜区域位于凸球面上，平坦的切线空间法线仍会随球面弯曲。需要平面虹膜时，应先把纹理细节转换到与虹膜平面一致的基底，再按节点要求输出。

### Tangent Output · 虹膜平面

传入从眼球中心指向瞳孔正前方的世界空间单位向量。同一只眼睛的整个虹膜通常共用这个方向。模型朝向为局部 +Y 或 +Z 时，对应使用 (0, 1, 0) 或 (0, 0, 1)。

如果眼球由骨骼单独驱动，组件的 Local → World 变换可能无法反映眼球骨骼的转动。转动视线检查方向是否跟随，必要时由动画或蓝图传入每只眼睛的世界空间朝向。

## 3. Iris Mask 与 Iris Distance 如何影响聚光

**Iris Mask** 在 0～1 之间混合眼白和虹膜的受光结果。它还控制聚光方向的插值权重。传统 Eye 路径将其反值写入次表面散射使用的 Opacity 通道。虹膜边缘可以保留少量灰度过渡。

**Iris Distance** 是 0～1 的无量纲权重。下面是同时提供三种法线时，实时直接光计算的简化形式。所有方向均已转换到世界空间，L 为指向光源的单位向量。

```hlsl
float Weight = saturate(IrisMask) * saturate(IrisDistance);
float3 CausticNormal = normalize(lerp(PlaneNormal, -CorneaNormal, Weight));

float IrisNoL = saturate(dot(IrisNormal, L));
float Power = lerp(12, 1, IrisNoL);
float Caustic = 0.8 + 0.2 * (Power + 1)
              * pow(saturate(dot(CausticNormal, L)), Power);
float Iris = IrisNoL * Caustic;
```

虹膜细节法线决定基础受光，聚光法线决定亮区分布。因此角膜高光和虹膜亮区可以出现在不同位置。

| Weight | 聚光方向 |
| --- | --- |
| 0 | 沿虹膜平面法线 |
| 0.25 | 朝反向角膜法线偏转，适合作为初始观察值 |
| 0.5 | 若平面法线与角膜法线同向，插值结果为零向量，归一化可能不稳定 |
| 1 | 沿反向角膜法线 |

Iris Distance 不会自动移动 UV、改变瞳孔位置或产生真实几何深度。需要视差时，须在材质图中另行计算采样坐标。

## 4. 开关与渲染路径差异

传统 Eye 路径关闭 `r.IrisNormal` 时，Tangent Output 提供虹膜法线，ClearCoatBottomNormal 不参与虹膜法线计算。开启后，Tangent Output 改为提供虹膜平面方向，细节法线由 ClearCoatBottomNormal 提供。迁移旧材质时应检查两处连线。

### 开启后未接节点的回退行为

| 缺失的节点 | 传统 Eye 路径 | Substrate 传统材质转换路径 |
| --- | --- | --- |
| ClearCoatBottomNormal | 虹膜法线取平面法线 | 虹膜法线取主 Normal |
| Tangent Output | 聚光法线取外表面法线，跳过距离插值 | 平面法线取虹膜法线 |

建议显式连接两个节点。上表描述各自源码分支，具体材质采用的分支取决于平台和编译配置。

### 传统 Eye 路径的 GBuffer 字段

下表描述写入阶段的逻辑字段，供查看 Shader 或排查缓冲区数据时使用。

| 字段 | 内容 |
| --- | --- |
| WorldNormal | 角膜外表面法线 |
| BaseColor / Roughness | 眼球颜色与外表面粗糙度 |
| Metallic / Specular | 聚光法线相对外表面法线的八面体编码差值 X、Y |
| CustomData.x | 次表面散射配置 ID |
| CustomData.yz | 虹膜法线相对外表面法线的八面体编码差值 |
| CustomData.w | 1 − Iris Mask |

## 5. 调试顺序

1. 固定相机，用侧前方单灯照亮眼球。将 Iris Mask 临时接到自发光并检查黑白区域，随后恢复接线。
2. 固定主 Normal，切换虹膜细节法线。观察虹膜纤维明暗是否变化，同时确认角膜高光保持平滑。
3. 将 Iris Distance 从 0 调到 0.25，移动光源观察虹膜亮区。若没有变化，检查遮罩、Tangent Output 和灯光方向。
4. 转动眼球，确认聚光方向随视线变化。若亮区固定在头部方向，检查眼球骨骼与向量变换。

## 6. UE 5.8 源码索引

以下路径相对于 `UE_ROOT/Engine/Shaders/Private/`，可在 VS Code 的引擎工作区按函数名或变量名搜索。

| 文件 | 查找位置 |
| --- | --- |
| `ShadingModelsMaterial.ush` | 第 149～206 行，传统 Eye 法线构造、编码和移动端曲率 |
| `ShadingModels.ush` | `EyeBxDF`，虹膜受光与聚光 |
| `DeferredShadingCommon.ush` | 第 838 行附近，Specular 解码 |
| `MaterialTemplate.ush` | `GetEyeNormals`，Substrate 转换时的法线回退 |
| `Substrate/SubstrateLegacyConversion.ush` | 第 225 行附近，传统材质输入到 Eye BSDF 的映射 |
| `Substrate/Substrate.ush` | `SUBSTRATE_EYE_DEFAULT_F0` 和 `GetSubstrateEyeBSDF` |
| `Substrate/SubstrateEvaluation.ush` | 第 1215 行附近，聚光法线与漫反射混合 |
