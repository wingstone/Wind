# Wind — Unreal Engine 5.8 项目

## 环境

- 引擎：`E:\ProgramFiles\Epic Games\UE_5.8`，在工作区中挂载为 `UE5` 文件夹
- 工程：`Wind.uproject`，`EngineAssociation: "5.8"`
- 工具链：VS2022（`E:\ProgramFiles\VS2022`）+ MSVC 14.44，C++20
- 游戏模块：`Source/Wind/`，模块名 `Wind`，导出宏 `WIND_API`

## 构建与验证

构建命令的 `cwd` 必须是引擎根目录，参数顺序为 `<Target> Win64 <Config> <uproject>`：

```
Engine\Build\BatchFiles\Build.bat WindEditor Win64 Development E:\Github\Wind\Wind.uproject -waitmutex
```

- 默认只做**增量**构建 `WindEditor Win64 Development`。不要跑 Rocket、全平台或全引擎重编，除非用户明确要求。
- 改完 C++ 必须重新构建一次并确认通过，不要只凭阅读代码就断言已修好。
- 无头自动化测试（测试名以 `Wind.` 为前缀，过滤串**必须带尾点**，否则 `Wind` 会误匹配引擎的 `Slate.Window.*` 测试）：

```
Engine\Binaries\Win64\UnrealEditor-Cmd.exe E:\Github\Wind\Wind.uproject -ExecCmds="Automation RunTests Wind.;Quit" -unattended -nopause -nullrhi -log -stdout
```

  注意：该命令在**测试失败**和**过滤串零匹配**两种情况下都返回非零退出码，所以"没找到测试"会被当成失败。

- 增删模块、修改 `*.Build.cs`/`*.uplugin`/`*.Target.cs` 后，必须重新生成工程数据：

```
powershell -NoProfile -File E:\Github\Wind\Tools\setup-vscode.ps1
```

  `Wind.code-workspace`（含构建任务与启动配置）、`.vscode/c_cpp_properties.json`、`compileCommands_*.json` 都由 UBT 生成，不要手改；IDE 格式由 `Build/BuildConfiguration.xml` 指定为 VisualStudioCode。`.ignore` 也会被 UBT 覆写，脚本会按首行标记还原手工维护的版本。

- UE 5.8 **不存在** `RunUBT.bat`，不要引用它。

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
- `Plugins/` — `WindSystem`、`Fluid2DSystem`、`WeatherSystem`、`CommonTools`、`ElectronicNodes`
- `Tools/` — 文本文件合并/还原辅助脚本、`bake-offline-heightmap.bat`（OfflineHeightMap 烘焙）

## Unreal MCP

- 引擎实验插件 `ModelContextProtocol`（Unreal MCP server）已在 `Wind.uproject` 启用，`Config/DefaultEditorPerProjectUserSettings.ini` 里 `bAutoStartServer=True`，Editor 启动即监听 `http://localhost:8000/mcp`（Streamable HTTP，路径 `/mcp`）。
- VS Code 侧客户端配置见 `.vscode/mcp.json`（`"type": "http"`）；改了 ini 需要重启 Editor 才生效，当前会话可临时在 Output Log 执行 `ModelContextProtocol.StartServer` 手动启动。
- `bEnableToolSearch=True`（默认）时 `tools/list` 只返回 `list_toolsets` / `describe_toolset` / `call_tool` 三个元工具。

## 硬性约束

- 绝不手工编辑 `*.generated.h`、`Intermediate/`、`Binaries/`、`DerivedDataCache/`、`Saved/`
- 绝不修改 `Wind.uproject` 的 `EngineAssociation`
- 新增依赖只能写进 `*.Build.cs`；不要在源码里用 `#include` 绕过模块边界
- `UE5` 文件夹下的引擎源码是只读参考，不要修改引擎文件
- `Wind.code-workspace`、`.vscode/compileCommands_*.json`、`c_cpp_properties.json` 由 UBT 生成，不要手改；`.vscode/settings.json` 与 `.ignore` 是手写的（`.ignore` 会被 UBT 覆写，`Tools\setup-vscode.ps1` 按首行标记还原）

### Git 操作硬性约束

- Git 的拉取与推送都由人工操作，禁止在自动流程里自动拉取或推送
- 需要提交时先征求用户同意

## 详细规范

以下规范与 GitHub Copilot 共用同一份文件，改一处两边同时生效，**不要**在 `.claude/` 下另建副本：

- UE C++ 写法：见 [.github/instructions/ue-cpp.instructions.md](.github/instructions/ue-cpp.instructions.md)
- 构建脚本改动：见 [.github/instructions/ue-build.instructions.md](.github/instructions/ue-build.instructions.md)

## 可用的子代理与斜杠命令

- 子代理：`ue-cpp`（见 `.claude/agents/ue-cpp.md`）—— 用于实现/重构 UE C++
- 斜杠命令：
  - `/ue-fix-build-error` —— 捕获构建错误并循环修复
  - `/ue-add-module` —— 新增 C++ 模块或插件模块
  - `/ue-add-automation-tests` —— 为模块补自动化测试
