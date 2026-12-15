# CR20261213001 设计复核（v1.2）：嵌套组件部件覆盖（ComponentPart v4）

> 评审方：UICornerstone 引擎
> 日期：2026-12-13
> 对象：`D:\GitSpace\CornerstoneDesigner\design\17_嵌套组件部件覆盖设计.md` v1.2
> 上一版：`design/CR20261213001_DesignerDesign_Review_v1.1.md`
> 状态：**通过（2026-12-13 引擎已实施并回归通过）**

## 1. 结论

v1.2 已将 v1.1 的 R1~R6 落成可判定规则，P0/P1 无新增阻断，可进入引擎实施。

## 2. R1~R6 复核

| 项 | v1.2 落点 | 复核 |
|---|---|---|
| R1 orphan 级别 | §6.2：结构 orphan/未声明 part=Error（strict 失败，旧值保留供迁移）；运行期 target missing=Warning 一次，不进入 validator strict；N6a/N6b/C7b | 已落实 |
| R2 主题晚应用 | §3.5/§7：固定承诺，嵌套 leaf 走 M3 applier 的 `recordExplicit*`；C15 为固定验收 | 已落实 |
| R3 防二次应用 | §4 步骤 6：不调用 `makeComponentPartConfig`、不注册 B 根 store、不二次注入；C2b | 已落实 |
| R4 模板默认 parts validator | §6.3：`validateComponentDefinitions()` 递归模板，使用目标组件 parts 表，深度/循环共用；C4b/C13 | 已落实 |
| R5 诊断去重 | §2/§7：key = 外层实例 id + 完整 part 路径 + leaf 字段 | 已落实 |
| R6 CR13002 边界 | §5/N8：v4 不承诺运行期 target 替换/recreate 重放，N8 转 CR20261213002 | 已落实 |

## 3. 实施注意

- 实施时保持 v4 范围：首次加载/设计器编辑/重开/预览/导出；不要顺带承诺运行期重放。
- 主题 C15 需在引擎测试中固定断言，不能以“如支持”跳过。
- 结构 orphan Error 与运行期 target missing Warning 分开断言，避免 strict 语义冲突。
- 组件目标 part 的跳过分支必须有防二次应用测试/行为断言。

## 4. 记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.2 | 2026-12-13 | 复核 R1~R6 已落成；通过，进入实施准备 |
| v1.2 实施 | 2026-12-13 | 引擎实施完成：nested parts 19/19、validator 32/32、全量 106 OK；DLL `e8253f07…`、schema `c7ec9432…`、tool `4e5a191c…`；设计器 auto=2 774/0、auto=3/ strict/Release 通过，CR20261213001 双方 closed；CR20261213002 仍独立 open |
