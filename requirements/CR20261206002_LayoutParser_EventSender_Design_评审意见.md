# CR20261206002 设计 v1 评审意见

> 评审对象：`D:/GitSpace/UIControls/design/CR20261206002_LayoutParser_EventSender_Design.md` v1（2026-12-06）
> 关联：CR20261206001、history 529（设计器事件面板补 onSplitterMoved）
> 结论：**通过（附实施注意 + 补测）**

## 1. 核对通过项

- 根因准确：`LayoutParser::parseEvents` 的 `handler(nullptr)` 丢 sender；`UIActionCallback` 的 ctl 最终来自 `shared_ptr<Control>`，null 导致 `GetFloat("ratio")` 恒 0。
- 方案 A 最小且不改 ABI：lambda 的 sender 参数传给 handler；所有审计到的 Control sender 事件（ContextMenu MenuItem、ListView column/cell、Tab、Tree node edit、ColorPicker、NumericUpDown、Splitter）都有 `shared_ptr<ControlImpl>` 类型的 sender 参数，可直接传。
- StatusItem 不是 Control，保留 `nullptr` 符合现有接口；E4 覆盖。
- E1~E7 覆盖 Splitter 的 C++/C ABI、导出链路、StatusItem、同类 sender、event_list、全量回归，方向正确。

## 2. 实施注意

1. **不要为了 sender 捕获 owning shared_ptr**
   - 所有审计到的回调都提供 sender 参数，直接使用 `sender` 即可，不要在控件自身的回调里捕获 `shared_ptr<TreeView/ListView/...>` 自己；那会形成 `control -> callback -> control` 引用环，控件永不析构。
   - 设计 §4.3 的“捕获对应控件 shared_ptr”建议删除或限定为 `weak_ptr`/有明确生命周期的外部对象；不得捕获 self shared_ptr。

2. **ContextMenu MenuItem 的异常路径**
   - 现有 lambda 包了 try/catch；把 `handler(sender)` 放在 try 内，保持菜单项异常不打断关闭流程。E5 覆盖 MenuItem sender 非空且点击后菜单正常关闭。

3. **E1/E2 的 ratio 断言按模式取值**
   - Splitter 有 linked 合法布局时 `setSplitRatio` 可能按 min/groupEdge 反算，实际 ratio 不一定等于请求；E1/E2 建议构造无 linked 手柄模式或断言 `GetFloat("ratio")` 与实际 first 比例一致，避免把反算误判为失败。
   - 导出工程 E3 用 `GetFloat("ratio")` 读回；不要再依赖已被丢弃的 `moved` 参数。

4. **同类 sender 全覆盖**
   - E5 建议逐一覆盖 6 类（ListView/Tab/Tree/ColorPicker/NumericUpDown/ContextMenu），至少断言 sender 非空且 `dynamic_cast` 类型正确；这些事件的触发成本可接受。
   - 不要改动已经 `handler(sender)` 的 ListView onSelectionChanged / TreeView onSelect 等路径。

5. **文档/导出示例**
   - 用户手册/Splitter 文档补：导出 `onSplitterMoved` handler 的 ctl 非空，用 `UICornerstone_GetFloat(inst, ctl, "ratio", &r)` 读比例；C++ Binding 直接 `GetMovedPosition()`。
   - event_list 不变；设计器事件面板不需要再改。

6. **StatusItem 语义**
   - 保留 nullptr 是合理约定，但需在用户手册明确 StatusBar item onClick 的 ctl 仍为空；如果后续需要 item id，另立 payload/API。

## 3. 结论

v1 通过：sender 修复方向正确、ABI 不变、审计完整。实施时请避免 self shared_ptr 捕获环、覆盖 ContextMenu 异常路径、按模式构造 ratio 断言，并补文档示例；其余 E1~E7 可进入实现。

## 4. 实施后复验（2026-12-06）

- 引擎 DLL `eb3c3472…`：Splitter/ContextMenu MenuItem/ListView column+cell/TabControl/TreeView node edit/ColorPicker/NumericUpDown 均使用回调 sender；StatusItem 保持 `nullptr`；ABI 未变。
- 设计器导出 `Splitter testing.csd` → C++ 工程，拖动 split_3/split_7：ctl 非空，ratio **58.008%/63.017%**，`GetMovedPosition()` **0.630168**；CR6002 设计器项 closed。
- 遗留同类问题：`TreeView onSelect` 仍 `[handler, tv]`、CheckBox 数据绑定仍捕获强引用 `weakCB`（未使用），均形成 self-cycle 泄漏；已另登记 **CR20261206003**（引擎 open），不影响 CR6002 功能验收。
