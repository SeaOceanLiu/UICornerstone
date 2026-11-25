# CR20261121001 统一声明式槽控件 — 引擎复核意见 v2

> 复核对象：设计器 `design/12_槽控件标准加载器设计.md` v2、`design/13_标准加载器兼容性缺口.md` v2、CR20261121001 修订段
> 复核日期：2026-11-24
> 复核方：引擎
> 结论：**通过**（B1~B6/N1~N5 全部闭合，设计可进入实施）

## 一、阻塞项复核

| # | 复核结果 | 核对依据 |
|---|---|---|
| B1 | ✅ 闭合 | 设计 6.2 明确 ListView 行/列 icon deferred、无兼容回退、leadingControl 为首个机制、schema icon deprecated + 导出迁移；缺口 G2（`13:12/39-46`）同步修正 |
| B2 | ✅ 闭合 | 能力矩阵（`12:38-53`）5 宿主完整；Tab/Status 仅展示、无事件/焦点、显式缩放注入、挂树化另立 CR；设计器注册表 visual-only + 交互控件警告 |
| B3 | ✅ 闭合且技术可行 | 所有权矩阵（`12:85-94`）；**TreeView editor 新增 parser-only `setNodeEditorControl(shared_ptr)` 重载可行**：`TreeNode::editorControl` 本身为 `shared_ptr`（`TreeView.h:32`），重载不改变类布局/vtable，不触碰既有 `Control*` 签名与 C ABI；ListView/Tab/Status/Menu setter 现签名即 `shared_ptr`，直接注入即宿主拥有；强制约束"禁止走 CABI 空 deleter"正确（否则声明式槽立即析构） |
| B4 | ✅ 闭合 | 四层映射（`12:131-142`）键全部存在并核对：`item-leading-control`（`PropertyNames.h:334`）、`item-leading-gap`（:315）、`item-leading-align`（:316）、`item-editor-control`（:325）、`item-editor-width`（:326）、`item-editor-gap`（:327）、`item-editor-align`（:328）、`item-row-height`（:329）；`alignment`=leading / `editorAlign`=editor 区分明确；`rowHeight` 节点级新增说明准确 |
| B5 | ✅ 闭合 | schema 策略（`12:287-291`）：宽松 items 维持 + 新增显式 properties 不收紧；`list-view.columns` 保持 closed 并新增 `leadingControl`（现状 `additionalProperties:false`，必须补，正确）；`status-bar.items` 补 icon + leadingControl；存量 strict 回归 |
| B6 | ✅ 闭合 | RAII 深度计数（`12:96-101`）覆盖槽/components/caption-label，超限 warning 跳过 |

## 二、非阻塞建议（不阻塞实施）

- **N-a**：设计 6.4/6.5 示例同时出现 `icon` 与 `leadingControl`——建议示例注明"迁移后仅保留 `leadingControl`"，避免用户照抄双字段（当前语义已写 leading 优先 + warning，不会歧义）。
- **N-b**：宽松 items（`tree-view.items`/`list-view.rows`/`menu-bar.menus`/`tab-control.tabs`）中新增显式 properties 不会产生 strict 类型校验（items 未设 `additionalProperties:false`）——设计中已述"不收紧"，建议补一句"新字段在宽松段仅作文档/生成器声明，类型校验由 LayoutParser 运行时 warning 兜底"，便于验收预期一致。

## 三、缺口文档复核（v2）

- G1/G2/G3 与引擎现状一致（G2 已按 deferred 修正；G3 补仅展示）；G4 边界清单完整（解析时序/缺失 id/多目标/销毁解绑/内嵌优先级），另立 CR 合理；G5/G6/G7 设计器侧不阻塞；G8 原则正确。
- "已确认原生支持"补充 StatusBar icon schema 注记，准确。

## 四、结论

设计 v2 通过，可进入实施。实施顺序按设计 13：schema + LayoutParser（含深度计数/所有权注入/visual-only 缩放）→ 测试（能力矩阵/所有权/深度/优先级/三后端）→ 文档；设计器侧（能力注册表/行式编辑器/端到端联调）独立验证，不作为引擎 closed 条件。
