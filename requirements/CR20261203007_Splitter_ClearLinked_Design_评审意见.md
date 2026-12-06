# CR20261203007 Splitter 清空 first-linked/second-linked 设计评审（v1）

> 评审方：CornerstoneDesigner
> 日期：2026-12-04
> 对象（引擎仓库，只读）：`D:/GitSpace/UIControls/design/CR20261203007_Splitter_ClearLinked_Design.md`（v1）
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203007
> 结论：**通过，无需重新设计。**

## 1. 根因核对

设计与源码一致：

- `Splitter::setPtrProperty` 对 `first-linked`/`second-linked` 只在 `value` 可转为 `ControlImpl*` 时设置；
- `value == nullptr` 时既不清除，也直接返回 1；
- `m_first/m_second` 保留旧指针，拖拽继续按旧链接布局。

## 2. 方案评价

方案 A（null 时 reset 对应 weak/raw、非空错误类型返回 0）正确：

- 单侧清空不影响另一侧；
- 两侧空后 `applySplitRatio` 自然早退，回到无 linked 手柄模式；
- 不新增 ABI/JSON/schema，边界合理；
- 非空错误类型返回 0 与通用 SetPtr 语义一致，可接受。

## 3. 实施确认

- 清空分支需同时 `m_firstWeak.reset(); m_first=nullptr;`（second 同理），不要只 reset weak；
- `GetPtr` 空值语义保持返回 0/out nullptr；
- 清空后不主动改 Splitter rect 正确；rect 由 CR3008/宿主决定；
- 测试 T3 建议明确“拖拽不调整旧面板”而不是仅检查 GetPtr；T4 覆盖重新链接后拖动；
- 建议补一条 C ABI `UICornerstone_SetPtr(inst, split, "second-linked", NULL)` 路径，确认 binding/C ABI 不会提前拒绝 null。

## 4. 结论

设计通过，可按方案 A 实施；无需二次设计评审。
