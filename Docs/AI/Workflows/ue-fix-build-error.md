# 修复 UE C++ 构建错误

遵循 [全局指令](../../../AGENTS.md)。

1. 用户提供日志时先分析日志，否则运行全局指令中的增量构建命令捕获错误。
2. 对 UHT、`error C####` 和 `error LNK####` 定位源码根因，按下列规则最小化修复。
3. 按全局指令处理工程重新生成和增量构建，重复至 `Result: Succeeded` 或遇到外部阻塞，汇报结果。

规则：

- 错误指向 `Intermediate/` 或 `*.generated.h` 时，真正的病因在反射声明：检查 `GENERATED_BODY()` 位置、`#include "X.generated.h"` 是否在最后一个 include、类型名是否与头文件同名。**绝不编辑生成产物**。
- 符号未解析且位于另一个模块时，在 `*.Build.cs` 补依赖，**不要**深入 include 其他模块的私有头。
- 绝不手工编辑 `*.generated.h`、`Intermediate/`、`Binaries/`，也不要动 `Wind.uproject` 的 `EngineAssociation`。
- 只修报错，不要顺手处理不相关的 warning，不要越界重构。
