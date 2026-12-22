<!-- // Copyright TADemo. All Rights Reserved. -->

# WindSystem 材质密度注入

1. 新建 Volume 域材质。先用常量 1 接到 Extinction，或使用 Substrate 体积散射节点的消光输入。仅读取红通道。使用有效的消光输出，传统 Unlit 路径返回零。
2. 将 Wind Field Density Volume 放在相机或玩家附近，指定 Density Material。用 Box Extent、旋转和缩放设置范围，Edge Fade 为从盒边缘向内淡化的比例。编辑器预览需开启实时渲染。
3. 用风场配置中的 Density Half Life、Density Diffusion 和 Max Density 设置消散、扩散和上限。单位时间是风场的模拟时间，每步由 Time Step 决定。
4. 在 GPU Niagara 中调用 Wind Field 数据接口的 SampleWindDensity，输入世界位置。风场外返回零。也可从现有风场材质采样结果的 Alpha 读取。注入体只写模拟数据，需要渲染端使用密度才会看见雾。
5. 输入 `r.WindField.DebugSlice 2` 将原有切片纹理切换为密度灰度图。1 恢复速度，0 停用切片。该命令不会自动添加屏幕覆盖层。

## 局部坐标

将 TexCoord 0 的 RG 和 TexCoord 1 的 R 用 AppendVector 合并成 0 到 1 的三维坐标。以 0.5 为球心计算距离，再将 `saturate(1 - 2 * distance(UVW, 0.5))` 接入消光，即可得到软球。可用世界位置或局部坐标采样三维噪声。计算着色器采样纹理时建议显式指定 MipLevel。注入体没有渲染网格，请避免依赖图元、屏幕导数、场景深度或风场自身的材质节点。

## 混合模式

| 模式 | Density Rate 含义 |
| --- | --- |
| Add | 每模拟秒增加消光值乘以速率 |
| Target | 按指数速率趋近材质消光值，零值区域也会降低密度 |
| Remove | 按消光值乘以速率指数衰减 |
| Impulse | 在组件调用 TriggerImpulse 后注入一次消光值乘以总量，下一次有效提交前的多次调用合并 |

重叠体按注册顺序混合。移除或禁用组件会停止新的注入，已有密度继续参与模拟。使用动态材质实例可实时修改材质参数。

## GPU 读回检查

在非 Shipping 构建里执行 `r.WindField.DensityProbe 1`，输出日志会在下一次有密度历史的模拟时记录体素数量、密度峰值和总和。再次检查时使用不同的正整数。该操作会同步等待 GPU，只适合调试。

