# CR20261203001 WinFrame TitleLabel Create 设计评审（v1）

> 评审方：CornerstoneDesigner
> 日期：2026-12-03
> 对象（引擎仓库，只读）：`D:/GitSpace/UIControls/design/CR20261203001_WinFrame_TitleLabel_Create_Design.md`（v1）
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203001
> 结论：**通过（方案 A），实施前补充 3 项确认/测试，无需重新设计。**

## 1. 根因核对

设计中的链路与源码一致：

| 设计描述 | 源码核实 |
|---|---|
| WinFrame 构造函数经 Builder 创建内部控件 | `src/WinFrame.cpp:4-85` |
| `Label::create` 在 `GET_CONTEXT == nullptr` 时提前返回 | `src/Label.cpp:107-113` |
| `WinFrame::create` 只创建自身，不补建内部子控件 | `src/WinFrame.cpp:92-100` |
| `setTitle` 只写 `m_title` 与 `m_titleLabel->caption` | `src/WinFrame.cpp:430-435` |

实际导出工程读回已确认：`title` 与 `title-label.caption` 正确，但 `title-label.visible == 0`，与设计根因一致。

## 2. 方案评价

- 方案 A（`WinFrame::create` 内幂等补建四个内部控件）正确；局部修复、与 Button/CheckBox 的 create 补建模式一致。
- 不采用全局递归 create，边界合理；方案 C 只修 parser、方案 D 改 Builder 生命周期，均不如 A。
- 保持 WinFrame 初始隐藏（`vis` 保存/恢复）正确。

## 3. 实施前确认/修正

### W1. `Label::create` 除了 context，还受 TextRenderer 影响

`Label::create` 在 `src/Label.cpp:115-119` 还有：

```cpp
TextRenderer* renderer = getTextRenderer();
if (renderer == nullptr) { ... return; }
```

如果 `WinFrame::create()` 仍处于 renderer/font 尚未就绪的解析阶段，补建 titleLabel 会再次提前返回，修复不生效。请确认 `parseWinFrame` 的 `winFrame->create()` 调用点一定在 TextRenderer 就绪之后；否则需在首次 `update`/`show` 重试，或把补建延后到解析完成后的统一 create 阶段。T1 必须覆盖真实 `LoadLayout` 路径。

### W2. 补建后建议显式回放标题

虽然 `setTitle` 在 create 前会保存 caption，补建后应能渲染，但建议在 `WinFrame::create()` 末尾加一次防御性回放：

```cpp
if (m_titleLabel) m_titleLabel->setCaption(m_title);
```

成本极低，可避免 create 前后时序差异导致 caption 陈旧。

### W3. 初始隐藏语义的断言要精确

T3 除断言 WinFrame 自身 `visible==false` 外，还应断言：
- create 后内部 titleLabel 已 `visible==1`（子控件本身可见，仅父隐藏）；
- `show()` 后标题文字可见；
- 不因 `ControlImpl::create` 的 `setVisible(true)` 把 WinFrame 自己弹出。

## 4. 测试补充

- T1：除 `getTitleLabel()->getVisible()`/caption 外，截图/像素断言建议作为可选加强，不作为唯一硬断言；
- T2：Builder 路径要明确“先挂树 setContext，再 create”的顺序；覆盖“create 前 setTitle”；
- T4：`setTitle` 在 create 前后各一次；
- T5：关闭按钮 hide 后再次 show，标题仍可见；
- T6：三后端 + 全量回归。
- 建议补 T7：`setRect`/recreate（拖动缩放路径）后标题 Label 仍可见、caption 不丢。

## 5. 其他检查

- `m_titleBar` 先于 `m_titleLabel` 创建，顺序正确；
- `m_closeButton` 依赖 Button 的 Actor 补建，现有 `Button::create` 已覆盖；
- 不涉及 ABI/JSON/schema，正确；
- 重复 create 的幂等性依赖各子控件 `create` 早退，WinFrame 自身当前无 `m_isCreated` 早退，但重复注册焦点边界是既有行为，本 CR 不扩大。

## 6. 结论

设计通过，可按方案 A 实施。实施前确认 W1 的 renderer 时序，补 W2 的标题回放与 W3/T7 断言；无需二次设计评审。
