# 新增游戏模块或插件模块

遵循 [全局指令](../../../AGENTS.md)。

根据模块类型选择第 1 或 2 步，再执行第 3 至 5 步。

1. **游戏模块** —— 创建 `Source/<Name>/<Name>.Build.cs` 以及 `<Name>.h` / `<Name>.cpp`。在项目描述文件的 `Modules` 数组注册游戏模块。主游戏模块用 `IMPLEMENT_PRIMARY_GAME_MODULE`，其余模块用 `IMPLEMENT_MODULE`。在 `Source/Wind.Target.cs` **和** `Source/WindEditor.Target.cs` **两处**都加上 `ExtraModuleNames.Add("<Name>")`。
2. **插件模块** —— 在 `.uplugin` 的 `Modules` 数组中加入 `Name` / `Type` / `LoadingPhase`，并在插件自身的 `Build.cs` 中显式声明 `PCHUsage`。
3. 按 [构建规范](../Rules/ue-build.md) 声明依赖。新模块使用 `UseExplicitOrSharedPCHs` 并设置自己的 `PrivatePCHHeaderFile`。
4. 跨模块类型使用 `<NAME>_API`。
5. 按构建规范重新生成工程，检查输出后按全局指令增量构建并汇报。
