# CR20261203004 WinFrame 关闭按钮背景色设计评审（v1）

> 评审方：CornerstoneDesigner
> 日期：2026-12-03
> 对象（引擎仓库，只读）：`D:/GitSpace/UIControls/design/CR20261203004_WinFrame_CloseButton_BG_Design.md`（v1）
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203004
> 结论：**有条件通过**。方案 A 正确，但需修正“部分状态覆盖”的合并语义与 schema/字符串口径后再实施。

## 1. 根因核对

设计与源码一致：

- 关闭按钮背景四态硬编码：`src/WinFrame.cpp:53-65`；
- `GetPtr("close-button")` 已暴露：`:602-608`；
- `colors-winframe` 只有 background/border/text/text-shadow，且 `additionalProperties:false`：schema `:2699-2717`；
- 运行期 `SetStateColor("background")` 可用，探针已验证。

## 2. 方案评价

- 方案 A（专用 `colors.close-button` 四态色组）正确；M2 再引入内嵌 Button，分层合理。
- 默认值不变、透明色支持、`GetPtr` 运行期通道保留，均正确。
- 不新增 C ABI/Binding 正确。

## 3. 实施前必须修正

### M1. 不要用 `parseStateColor` 整组覆盖默认四态

设计 §4.2 的伪代码：

```cpp
StateColor sc = parseStateColor(colors[kCloseButton]);
winFrame->setCloseButtonBackgroundStateColor(sc);
```

`parseStateColor` 对未提供的状态会使用 `StateColor(Type::Background)` 的默认色，而不是关闭按钮当前的 `#505050/#606060/#404040/#505050`。如果布局只写 `normal`，hover/pressed/disabled 会被冲成通用默认色，违反“缺省状态保持现有默认值”。

建议改为逐键合并：

```cpp
if (colors.contains(PropertyNames::kCloseButton))
    applyColorGroupPerKey(winFrame->getCloseButton().get(),
                          colors[PropertyNames::kCloseButton],
                          PropertyNames::kBackground);
```

`applyColorGroupPerKey` 的“未给键不写=天然合并”语义正好保留未声明状态；也支持字符串=normal。

### M2. schema 与“单色字符串”口径二选一

设计 §4.2 注释说“支持单色字符串/四态对象”，但 schema `state-color-4` 是 object；`colors.close-button` 若写字符串会被 strict 拒绝。请二选一：

- 推荐：`colors.close-button` 只接受四态对象（与现有 colors 组一致），删除“字符串”表述；
- 或 schema 使用 `oneOf: [state-color-4, color]`，并补 strict 样例。

### M3. `parseStateColor` 类型参数缺失

若保留 `parseStateColor` 方案，调用必须显式传 `StateColor::Type::Background`；当前伪代码缺第二个参数。

### M4. 测试补充

- T1 增加“只写 normal”用例，断言 hover/pressed/disabled 仍为原默认值；
- T1 增加“只写 hover/disabled”用例，验证逐键合并；
- T2/T3 读取 `GetPtr("close-button")` 的 `GetStateColor("background")`，断言四态；
- T5 增加 strict 对 `colors.close-button` 单色/对象的接受/拒绝口径用例（按 M2 决策）；
- T6 回归关闭按钮点击、标题栏布局、拖动/缩放。

## 4. 其他检查

- `WinFrame::setCloseButtonBackgroundStateColor` 可以保留为 helper，但内部应走逐键合并或接收完整目标 StateColor；不建议在 parser 里先构造整组默认色。
- 透明色 alpha=0 时图标仍绘制，需 T3 确认点击命中区域不变。
- `colors.close-button` 与 M2 内嵌 `close-button` 的别名顺序已在 CR005 评审 B4 中要求矩阵化，本 CR 只需注明“M2 inner wins”。

## 5. 结论

方案 A 通过，但实施前必须落实 M1（逐键合并）、M2（schema/字符串口径）、M3（类型参数）与 M4 测试补充。修正后无需二次设计评审，可直接实施。
