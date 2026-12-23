<!-- // Copyright TADemo. All Rights Reserved. -->

# Fluid2D 材质密度注入

## 快速设置

1. 在项目设置的 Game → Fluid2D System 中启用模拟和 Navier Stokes 层。编辑器实时预览使用项目设置，运行时也可以用 Fluid2D Fluid Config Actor 覆盖关卡中的 NS 配置。
2. 放置 Fluid2D Density Volume，或在已有 Actor 上添加 Fluid2D Density Volume Component。让盒子与 NS 的 Fluid2D Level 水平面相交，并位于模拟网格内。
3. 指定 Volume 域的 Density Material，Blend Mode 设为 Additive。先用常量 1 接入 Extinction 测试。注入读取消光红通道，支持材质实例。传统 Unlit 材质的消光为零。
4. 希望密度推动速度时，将 NS 的 Density Acceleration 设为 (0, 150)，表示单位密度沿世界 +Y 方向产生 150 cm/s² 加速度。默认 (0, 0) 只输运密度。该力作用于整个 NS 密度场，之后仍会进行压力投影。速度与密度的衰减分开设置，参数见下表。
5. 使用 NS 层的 Fluid2DNavierStokesHeightMapTexture.r 读取密度，Fluid2DNavierStokesVelocityMapTexture.rg 读取速度。多层同时开启时务必使用 NS 层对应的 UV 和输出。组件本身只写模拟数据。

## 材质与混合

每个 NS 固定步先平流，再注入材质密度。Interaction 随后在同一张密度纹理上叠加 Height Intensity，Density Force 使用交互后的密度。交互产生的速度从下一次平流开始搬运密度。

网格中心的世界 XY 和 Fluid2D Level 构成材质的世界坐标。TexCoord[0].rg 是盒内归一化 XY，TexCoord[1].r 是归一化 Z。旋转、缩放和 Edge Fade 在盒局部空间计算。采样纹理时建议显式指定 MipLevel。避免使用依赖网格图元、屏幕导数或本帧模拟输出的节点。

| Injection Mode | 行为 |
| --- | --- |
| Add | 按每秒 Density Rate 乘以消光值累加 |
| Target | 按 Density Rate 指数趋近消光值，零值区域也能降低密度 |
| Remove | 按 Density Rate 乘以消光值指数移除 |
| Impulse | 调用组件 TriggerImpulse 后注入一次，不乘时间步。同一次有效提交前的触发会合并 |

材质源按注册顺序混合，每次混合后限制在 0 到 Max Density。持续源按 NS 固定步执行，停用源后已有密度继续参与模拟。脉冲在材质尚未编译或盒子离开网格时会等待有效提交。

## 角色与雾的交互

在角色脚下放置 Fluid2D Interaction Component，让组件中心低于 NS 的 Fluid2D Level。选择 Directional、开启 Use Component Velocity，建议从 Radius 35 cm、Directional Strength 1、Height Intensity 0 开始。若只需要与雾交互，将 Target Solver Types 限定为 Navier Stokes。

| NS 参数 | 默认值 | 作用 |
| --- | --- | --- |
| Interaction Drag | 12 | 每秒向目标速度靠拢的速率。提高后流体更紧跟角色 |
| Lateral Push | 0.5 | 移动定向源向两侧分开的速度比例 |
| Density Displacement | 12 | 移动定向源中心的每秒排雾速率。设为 0 关闭直接排雾 |
| Velocity Half Life | 0.75 | 额外速度半衰期，单位秒。设为 0 关闭 |
| Damping | 1 | 每次平流保留的速度比例，与速度半衰期相乘 |
| Density Damping | 1 | 每次平流保留的密度比例。若希望沿用旧的密度衰减，将原来的 Damping 值填在这里 |

角色运动按固定步划分，重叠时间决定速度耦合与排雾量。排雾会局部降低密度，侧推和后续平流形成尾迹。Height Intensity 仍可额外增减密度，正值会抵消部分排雾效果。角色停止后，Target 模式的 Density Rate 决定补雾速度。

## 调试

非 Shipping 构建中执行 `r.NavierStokes.DensityProbe 1`，下一次模拟后日志将输出 NSProbe 的密度和速度峰值及总和。使用另一个正整数再次采样。速度值取自压力投影后的模拟场，不包括额外叠加的全局流。同步 GPU 读回会造成短暂停顿。
