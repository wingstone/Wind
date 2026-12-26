# Wind — Unreal Engine 项目

## 环境

- 引擎路径唯一来源为仓库根目录 `local.config` 的 `UE_ROOT`，支持官方安装版和自编译版，不按版本号筛选。工具共用 `Tools/ue-paths.ps1`。禁止硬编码安装路径、依赖工作区显示名或用 `EngineAssociation` 选引擎。
- 工程：`Wind.uproject`
- 游戏模块：`Source/Wind/`，模块名 `Wind`，导出宏 `WIND_API`

## 任务入口

路径均相对 Wind 仓库根目录。执行下列任务时先读对应文件，按其中步骤操作。目录与维护方法见 [工作流说明](Docs/AI/README.md)。

- 涉及引擎源码、Shader、引擎补丁或相关审查时先读 [引擎修改规范](Docs/AI/Rules/ue-engine.md)。所有改动必须与对应官方基线双向序列化兼容、可恢复官方行为，并按功能使用成对的 `[Wind]` 标签。

- 实现或重构 UE C++（含插件）时读 [C++ 规范](Docs/AI/Rules/ue-cpp.md)。
- 增删模块源文件、修改模块注册、依赖、`*.Build.cs`、`*.Target.cs` 或 `*.uplugin` 时读 [构建规范](Docs/AI/Rules/ue-build.md)，先重新生成工程数据再构建。
- [新增模块](Docs/AI/Workflows/ue-add-module.md) · [新增自动化测试](Docs/AI/Workflows/ue-add-automation-tests.md) · [修复构建错误](Docs/AI/Workflows/ue-fix-build-error.md)。无论从命令还是自然语言进入，都执行对应流程。

## 构建与验证

- 从仓库根目录执行。引擎位置以 `local.config` 的 `UE_ROOT` 为准，首次配置运行 `powershell -NoProfile -File Tools/setup-vscode.ps1`。
- 修改 C++ 或构建配置后执行 `powershell -NoProfile -File Tools/build-editor.ps1`，确认增量构建通过。未经明确要求不做 Rocket、全平台或全引擎重编。
- 验证自动化测试时执行 `powershell -NoProfile -File Tools/run-tests.ps1`。过滤前缀必须保留尾点，避免匹配 Slate.Window。零匹配和测试失败都按失败处理。
- 汇报改动文件、实际命令和最终 `Result:` 行。若无法完成验证，说明阻塞原因。

- `Wind.code-workspace`（含构建任务与启动配置）、`.vscode/c_cpp_properties.json`、`compileCommands_*.json` 都由 UBT 生成，不要手改；IDE 格式由 `Build/BuildConfiguration.xml` 指定为 VisualStudioCode。`.ignore` 也会被 UBT 覆写，脚本会按首行标记还原手工维护的版本。

- 使用配置引擎自带的 `Engine/Build/BatchFiles/Build.bat`，由引擎选择 SDK 和 UBT。

- 烘焙 OfflineHeightMap（跑 `UWorldPartitionOfflineHeightMapBuilder`，地图里必须有 `AOfflineHeightMapActor`）：

```
Tools\bake-offline-heightmap.bat /Game/ArtLab/Rain/Demo_Rain
```

  该 builder 需要真实渲染（会抓场景），所以不能加 `-nullrhi`；脚本内部已带 `-AllowCommandletRendering`。引擎路径取自 `local.config`，不需要烘焙的地图会直接空跑返回。自动流程调用时请设 `NO_PAUSE=1`，否则脚本末尾会等待按键。

## 代码结构

- `Source/Wind/Wind.Build.cs` — 唯一运行时模块；`WindPCH.h` 为私有 PCH（`UseExplicitOrSharedPCHs`）
- `Source/Wind/Tests/` — 自动化测试，UBT 递归编译模块目录下所有 `.cpp`，新增测试文件无需改 `*.Build.cs`
- `Source/Wind/Variant_{Combat,Flight,Platforming,SideScrolling}/` — Epic 官方模板的四个玩法变体，各自含 `AI/`、`Gameplay/`、`UI/`、`Interfaces/`、`Animation/`；这些目录已全部加入 `PublicIncludePaths`，因此变体之间可以直接互相 include
- `Source/Wind.Target.cs`（Game）、`Source/WindEditor.Target.cs`（Editor）
- `Plugins/` — 包括 `WindSystem`、`Fluid2DSystem`、`WeatherSystem`、`CommonTools`、`ElectronicNodes`
- `Tools/` — 文本文件合并/还原辅助脚本、`bake-offline-heightmap.bat`（OfflineHeightMap 烘焙）

## Unreal MCP

- 引擎实验插件 `ModelContextProtocol`（Unreal MCP server）已在 `Wind.uproject` 启用，`Config/DefaultEditorPerProjectUserSettings.ini` 里 `bAutoStartServer=True`，Editor 启动即监听 `http://localhost:8000/mcp`（Streamable HTTP，路径 `/mcp`）。
- VS Code 侧客户端配置见 `.vscode/mcp.json`（`"type": "http"`）；改了 ini 需要重启 Editor 才生效，当前会话可临时在 Output Log 执行 `ModelContextProtocol.StartServer` 手动启动。
- `bEnableToolSearch=True`（默认）时 `tools/list` 只返回 `list_toolsets` / `describe_toolset` / `call_tool` 三个元工具。

## 硬性约束

- 绝不手工编辑 `*.generated.h`、`Intermediate/`、`Binaries/`、`DerivedDataCache/`、`Saved/`
- 绝不修改 `Wind.uproject` 的 `EngineAssociation`
- 新增依赖只能写进 `*.Build.cs`；不要在源码里用 `#include` 绕过模块边界
- 引擎默认只读。仅用户明确要求修改引擎或应用补丁时，才可在已确认的自编译源码树内修改指定范围。官方安装目录及用于对照的干净基线始终只读。
- `Wind.code-workspace`、`.vscode/compileCommands_*.json`、`c_cpp_properties.json` 由 UBT 生成，不要手改；`.vscode/settings.json` 与 `.ignore` 是手写的（`.ignore` 会被 UBT 覆写，`Tools\setup-vscode.ps1` 按首行标记还原）

### Git 操作硬性约束

- Git 的拉取与推送都由人工操作，禁止在自动流程里自动拉取或推送
- 需要提交时先征求用户同意
