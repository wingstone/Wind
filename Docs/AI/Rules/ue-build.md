# 构建脚本规范（Wind）

## 依赖声明

- 依赖模块必须写进 `PublicDependencyModuleNames`（该模块的公共头文件里出现）或 `PrivateDependencyModuleNames`（仅 `.cpp` 里出现）。二者选一是性能问题，选错是编译问题。
- 跨插件模块依赖**同时**要在对应 `.uplugin` 的 `Plugins` 数组里声明插件依赖，否则打包含缺失。
  已知案例：`Plugins/CommonTools/CommonTools.uplugin` 未声明 `Niagara`，但 `CommonTools`/`CommonToolsEditor` 模块依赖 `Niagara` 模块，UBT 生成工程文件时会持续告警。
- 不要为了少写一行依赖而把 `#include` 直接指向另一个模块的内部头文件。

## 保持现有设置

`Source/Wind/Wind.Build.cs` 中的以下设置不要改动：

```csharp
PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
PrivatePCHHeaderFile = "WindPCH.h";
```

`Source/*.Target.cs` 中的 `DefaultBuildSettings` 和 `IncludeOrderVersion` 是项目编译策略，不能用于筛选引擎。切换引擎时保持原值，若目标 UBT 缺少对应枚举，单独报告编译兼容性问题。引擎选择及对照验证见 [引擎修改规范](ue-engine.md)。

改动 `DefaultBuildSettings`、`IncludeOrderVersion`、`PCHUsage` 或 `bUseUnity` 会触发全量重编（涉及插件和引擎依赖，代价极高），必须先向用户确认。

## 改完必须重新生成

遇到 [全局指令](../../../AGENTS.md) 中要求重新生成的改动，在仓库根目录执行：

```powershell
powershell -NoProfile -File Tools/setup-vscode.ps1
```

检查输出中的 `Warning:` 和 `Exception while creating build target`，重点排查插件依赖缺失和不支持的目标。
