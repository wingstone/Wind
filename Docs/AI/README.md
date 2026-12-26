# Wind 的 AI 工作流

Codex、VS Code Copilot 和 Claude Code 共用规则、任务步骤及 PowerShell 脚本。修改已有要求时，先按下表找到负责该行为的文件。适配文件只负责让工具发现任务、接收参数和找到正文。

## 修改哪一处

| 需求 | 功能内容的维护位置 |
|---|---|
| 所有任务都要遵守的约束、何时构建、汇报格式、Git 操作 | [AGENTS.md](../../AGENTS.md) |
| 引擎选择、引擎补丁、标签、序列化和官方行为回退验收 | [ue-engine.md](Rules/ue-engine.md) |
| 反射宏、对象生命周期、头文件顺序、代码风格 | [ue-cpp.md](Rules/ue-cpp.md) |
| 模块依赖、PCH、重新生成工程的操作及诊断 | [ue-build.md](Rules/ue-build.md) |
| 新增游戏或插件模块的步骤 | [ue-add-module.md](Workflows/ue-add-module.md) |
| 测试放置、断言、运行环境及验收 | [ue-add-automation-tests.md](Workflows/ue-add-automation-tests.md) |
| 编译报错定位与修复循环 | [ue-fix-build-error.md](Workflows/ue-fix-build-error.md) |
| 目标平台、构建参数 | [build-editor.ps1](../../Tools/build-editor.ps1) |
| 无头测试过滤条件和启动参数 | [run-tests.ps1](../../Tools/run-tests.ps1) |
| 两个脚本如何定位工程和引擎 | [ue-paths.ps1](../../Tools/ue-paths.ps1) |

例如，要求每次修复编译错误后再跑测试，只改修复流程。若所有 C++ 改动都要跑测试，改全局指令。要调整实际执行的测试命令，改测试脚本。

## 当前目录结构

仅列工作流相关路径。三个任务名分别为 ue-add-module、ue-add-automation-tests 和 ue-fix-build-error。

```text
Wind/
├── AGENTS.md                             [功能] 全局要求、任务分派
├── Docs/AI/
│   ├── README.md                         [说明] 本文
│   ├── Rules/
│   │   ├── ue-cpp.md                     [功能] C++ 规范
│   │   └── ue-build.md                   [功能] 构建规范
│   └── Workflows/
│       ├── ue-add-module.md              [功能] 新增模块
│       ├── ue-add-automation-tests.md    [功能] 补充测试
│       └── ue-fix-build-error.md         [功能] 修复构建
├── Tools/
│   ├── ue-paths.ps1                      [功能] 共享路径读取
│   ├── build-editor.ps1                  [功能] 增量构建
│   ├── run-tests.ps1                     [功能] 无头测试
│   └── setup-vscode.ps1                  [功能] 探测引擎、调用 UBT 生成工程
├── local.config.example                  [环境] 本机配置模板
├── local.config                          [环境] 本机路径，不提交
├── .agents/skills/<任务名>/SKILL.md       [适配] Codex 技能入口，共 3 个
├── .codex/config.toml                    [适配] Codex 的 Unreal MCP 客户端
├── .github/
│   ├── copilot-instructions.md           [适配] 指向全局指令
│   ├── instructions/ue-*.instructions.md [适配] 两组 applyTo 文件匹配
│   ├── agents/ue-cpp.agent.md            [适配] Copilot 代理及工具权限
│   └── prompts/<任务名>.prompt.md         [适配] Copilot 命令，共 3 个
├── .vscode/mcp.json                      [适配] VS Code 的 Unreal MCP 客户端
├── CLAUDE.md                             [适配] 导入 @AGENTS.md，列出专属入口
└── .claude/
    ├── agents/ue-cpp.md                  [适配] Claude 代理及工具权限
    └── commands/<任务名>.md               [适配] Claude 命令及参数，共 3 个
```

## 使用和验证

在 Wind 根目录启动新会话。Codex 和 Copilot 读取根指令，Claude 通过 CLAUDE.md 导入。按任务读取专项规范和流程，不需要生成或同步副本。

| 任务 | Codex | Copilot 和 Claude Code |
|---|---|---|
| 新增模块 | `$ue-add-module` | `/ue-add-module` |
| 添加测试 | `$ue-add-automation-tests` | `/ue-add-automation-tests` |
| 修复编译错误 | `$ue-fix-build-error` | `/ue-fix-build-error` |

命令后附模块名与用途、测试对象或错误日志。也可直接描述任务。要检查某端是否加载了公共内容，可在新会话中选择添加测试的入口，输入“仅列出为 Bamboo 添加测试时要读取的文件和验证步骤，不修改文件”。核对输出是否包含全局指令、C++ 规范、测试流程以及生成工程、构建和运行测试的顺序。

从仓库根目录分别运行以下命令，上一条成功后再执行下一条。首条用于初始化或重新生成工程。

```powershell
powershell -NoProfile -File Tools/setup-vscode.ps1
powershell -NoProfile -File Tools/build-editor.ps1
powershell -NoProfile -File Tools/run-tests.ps1
```

后两条命令使用当前仓库的 Wind.uproject 和 local.config 的 UE_ROOT，在引擎根目录运行并传回退出码。检查 `$LASTEXITCODE`，对照构建结果及测试日志确认实际执行的用例。单独运行测试不会先编译。

## 什么时候改适配文件

- 修改已有任务步骤时，只改 Workflows 中对应正文。新增任务时，添加正文和 AGENTS.md 路由，再为需要命令调用的客户端添加同名入口。移动文件后同步更新链接。
- 修改命令名称、发现条件、参数提示、文件匹配范围或代理工具权限时，调整对应客户端的适配文件。公共文档提供指令，执行结果仍需通过脚本和日志验证。
- Unreal MCP 的连接配置由各客户端分别读取。更改服务地址时核对引擎设置和两个 MCP 客户端文件。仓库未提供 Claude 专用 MCP 配置。启动 Editor 后在各客户端检查工具发现，构建和测试脚本不依赖 MCP。
