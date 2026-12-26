# CR20261223002 设计：焦点环按输入来源显示（指针按下隐藏、仅键盘导航显示）

> 状态：**已实施（2026-12-23 设计 v1.1 经设计器复核通过后引擎实施/自检完成；设计器 2026-12-23 联调 closed；引擎项 closed / 设计器项 closed）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261223002（设计器 closed / 引擎 closed）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261223002（引擎分析记录）
> 类型：requirement（焦点环可见性/输入来源一致性）
> 关联：`design/FocusSystem_Design.md`、`design/ControlBase_Design.md`、`design/EventSystem_Design.md`；独立于 CR20261223001（TabControl trailingControl）
> 评审意见：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261223002_设计器评审意见.md`（v1.0 主体方向通过、需修订：事件级来源/多上下文/不新增指针聚焦/保持 FocusLost 生命周期/focusControl 默认口径）
> 约束：不新增 C ABI/Binding/PropertyNames/schema 键；不改变焦点遍历顺序/焦点边界/点击回调；两条 CR 均通过评审后再统一实施。

## 1. 问题与现状

- `ControlImpl` 已有 `m_focusByKeyboard` 与 `m_focusRingAlwaysVisible`（`include/ControlBase.h:420-424`，当前默认 `true`）：
  - `drawFocusRing()` 条件：`m_focused && m_showFocusRing && (m_focusRingAlwaysVisible || m_focusByKeyboard)`（`src/ControlBase.cpp:1296-1300`）。
- `ControlImpl::setFocused(bool focused, bool byKeyboard=false)`：`m_focusByKeyboard = byKeyboard && focused`（`src/ControlBase.cpp:1246-1257`）。
- 不一致现状：
  - `FocusManager::focusControl(Control*)` 固定 `ctl->setFocused(true, true)`（`src/FocusManager.cpp:89-95`），把任何路径都标记键盘来源；`TabControl` 鼠标点页签（`TabControl.cpp:422`）、`ListView` 鼠标点击（`ListView.cpp:1466/1547/1729`）、`TreeView` 鼠标点击/编辑（`TreeView.cpp:1967/2072`）调用它 → 鼠标点击仍显示焦点环（`always-visible=false` 下也显示）。
  - `EditBox`（`EditBox.cpp:434`）、`Slider`（`Slider.cpp:780`）、`NumericUpDown`（`NumericUpDown.cpp:117/120`）鼠标点击走 `setFocused(true)`（`byKeyboard=false`），不显示环；路径不一致。
  - `Button`/`CheckBox`/`ComboBox` 鼠标点击目前不主动获取焦点；键盘聚焦后再鼠标点击不一定会清除旧焦点环。
  - 默认 `focus-ring-always-visible=true`，指针聚焦默认常显。
  - 窗口 `FocusLost` 当前由现有实例/焦点路径清除焦点（不改其生命周期语义）；但焦点环隐藏与来源刷新尚无统一模型。
- 需求：指针按下/点击隐藏当前键盘焦点环；仅键盘导航/激活显示焦点环；保留 `show-focus-ring=false` 强制关闭与显式 `focus-ring-always-visible=true` 常显覆盖；统一各控件按来源驱动，同时不改变既有焦点归属、点击回调、失焦提交/IME 行为。

## 2. 目标与非目标

**目标**

1. **事件级、分发期派生来源**：仅 `MouseDown`/`FingerDown` 触发指针按下处理（隐藏当前焦点环/置 Pointer）；MouseMove/MouseUp/MouseWheel/FingerMove/FingerUp/TextInput/修饰键/普通字符等为中性，不改变当前焦点环来源；键盘白名单 `KeyDown` 标记键盘来源/显示环；来源不跨事件持久化。
2. 默认 `focus-ring-always-visible` 由 `true` 改为 `false`；优先级固定：`show-focus-ring=false`（永不上环，最高）→ `focus-ring-always-visible=true`（焦点存在即上环，覆盖来源）→ 否则仅 `m_focusByKeyboard=true` 显示。
3. 指针按下隐藏焦点环在**同窗口/实例的焦点上下文集合**生效：owner + 活动/相关子视口内实际持有焦点的 FocusManager，跨实例隔离；不改变焦点归属、不吞事件、不触发焦点回调；跨视口点击原有焦点回收行为保持。
4. 统一所有**既有主动聚焦路径**的来源传参：指针触发的焦点获取 `byKeyboard=false`，键盘导航/激活触发的焦点获取/内部导航 `byKeyboard=true`；`FocusManager::focusControl(ctl)` 默认固定 `byKeyboard=false`，显式来源用重载 `focusControl(ctl, byKeyboard)` 或内部事件来源参数，不使用持久 last source。
5. 状态同步：点击空白/失焦/隐藏/禁用/销毁/clearFocus/弹层关闭/就地编辑进出/键盘导航后，环不残留、不在隐藏或禁用控件绘制；窗口 `FocusLost` 保持既有清焦点/回调生命周期不变（环自然消失），`FocusGained` 不自动恢复环。
6. 兼容既有程序化聚焦源码、焦点顺序、点击回调、onFocusLost、编辑提交/IME；同步属性默认值、文档、测试、三后端/release 回归。

**非目标**

- 不新增 Button/CheckBox/ComboBox（含只读 ComboBox 箭头）的指针点击焦点转移；指针按下仅统一隐藏旧焦点环，焦点归属不变；如需统一点击聚焦另立 CR；
- 不改变窗口 `FocusLost` 清除焦点/FocusManager/焦点回调/EditBox/Slider/NumericUpDown 提交语义，不引入“保留焦点对象仅隐藏环”；
- 不改变焦点遍历顺序、`tabIndex`/`focusBoundary`、键盘按键对控件自身操作语义；不新增焦点环样式/颜色/动画；
- 不新增 C ABI/Binding/PropertyNames/schema 键；不将焦点环与 CR20261223001 溢出滚动耦合；
- 不把 `MouseMove`/`MouseWheel`/`MouseUp`/字符输入/快捷键/F 键作为来源切换信号。

## 3. 方案

### 3.1 焦点来源与事件级派生

- 保留 `ControlImpl::m_focusByKeyboard` 与 `m_focusRingAlwaysVisible`；后者默认改为 `false`（`ControlBase.h` 成员初始化、注释、文档/JSON 读取默认值同步）。
- **事件分类（仅 `KeyDown`/`MouseDown`/`FingerDown` 可能改变来源）**：

| 事件 | 来源效果 | 说明 |
|---|---|---|
| `MouseDown` / `FingerDown` | **Pointer 动作**：对同窗口/实例实际聚焦的 FocusManager 中当前焦点控件置 `m_focusByKeyboard=false`（隐藏环）；不改变焦点归属/不触发回调/不消费事件 | 任意鼠标键/指针按下（含空白/非焦点控件/子视口）；发生在该事件分发前或由 FocusManager 输入入口处理；后续控件既有聚焦仍照常执行（若有），传 false |
| `MouseMove` / `MouseUp` / `MouseWheel` / `FingerMove` / `FingerUp` | **中性**：不改变 `m_focusByKeyboard`、不清环、不点亮 | 仅移动/滚轮/抬起不清键盘聚焦；滚轮/悬停不点亮指针聚焦 |
| `KeyDown` 且属于键盘导航/激活白名单 | **Keyboard**：实际获得/持有焦点的上下文标记为 keyboard=true（见 §3.2） | 白名单：Tab/Shift+Tab、方向键（Left/Right/Up/Down）、Home/End、PageUp/PageDown、Ctrl+Tab/Ctrl+Shift+Tab、Enter/Return、Space |
| `KeyDown` 普通字符/修饰键/F 键/快捷键（非白名单） | **中性**：不把指针聚焦控件点亮；若当前已为键盘来源保持 true | 仅键盘自身按键路由/控件操作照常 |
| `TextInput` | **中性** | 输入文字不点亮鼠标聚焦控件的环 |
| `KeyUp` / `Finger*` 抬起等 | **中性** | 不改变来源 |

- **无持久 last-source**：来源在事件分发期间派生并仅在本次事件内使用/清除（可用调用栈/分发上下文简单作用域标志，事件结束清除）；绝不通过 `PushMouseButton`/`PushKey` 调用时刻或跨事件 `m_lastInput` 推断后续来源；队列中批量注入 `PushMouseButton` + `PushKey`、事件结束后的程序化 `focusControl` 均不受残留影响。
- **按钮/键盘调用点显式传源**：主动聚焦路径调用 `focusControl(ctl, byKeyboard)` 或 `setFocused(true, byKeyboard)`；
  - 指针路径：`MouseDown` 处理中获取焦点 → `false`（含 TabControl 页签点击当前 `focusControl(this)` 改 `focusControl(this,false)`；ListView/TreeView 鼠标点击/鼠标进入编辑 → false；EditBox/Slider/NumericUpDown 鼠标 `setFocused(true)` 保持 false；ColorPicker/弹层内指针点击 → false）；
  - 键盘路径：`focusNext/focusPrev/focusNextScope/focusPrevScope/focusFirstInScope` 继续 `setFocused(true,true)`；键盘触发编辑器/弹层初始焦点穿 true；Enter/Space/Tab 等白名单导航导致焦点对象变化时目标 true；
  - 控件内部方向键导航且焦点对象未变化（TabControl 切页/ListView/TreeView 选中/滑块调节等）：由事件来源/导航入口通知当前 FocusManager `markCurrentKeyboard()`，设置当前焦点 `m_focusByKeyboard=true`（不重触发 `onFocusGained`）。
- **`ControlImpl::setFocused` / 来源刷新**：
  - `void setFocusByKeyboard(bool byKeyboard)`（内部/虚接口，不新增 C ABI）：`m_focusByKeyboard = m_focused && byKeyboard`；已聚焦再次 `focusControl(ctl, byKeyboard)`/`setFocused(true, byKeyboard)` 时必须更新该标记（当前 `setFocused` 在 `m_focused == focused` 早退；需在早退前/由 FocusManager 刷新来源）；
  - 失焦 `setFocused(false)` 保持 `m_focusByKeyboard=false` 并触发既有 `onFocusLost`；`setFocused(true,true/false)` 中 `m_focusByKeyboard` 语义不变；
  - `notifyControlFocused(ctl, byKeyboard)` 当前只维护 `m_currentFocused`/作用域激活/旧焦点清理，不使用 `byKeyboard`：核对所有焦点来源由 `setFocused`/`setFocusByKeyboard` 统一设置，避免在该函数忽略或重复处理；必要时修正其调用链确保已聚焦控件来源更新生效。

### 3.2 多上下文 / 多视口传播

- 同一窗口/实例内存在 owner `UIContext` 与子视口 `UIContext` 各自的 `FocusManager`（`dispatchMouseByRouting` / `keyboardTarget` / `activeViewport`）。
- **指针按下**：由实例/窗口级输入入口调用 `FocusManager::notifyPointerDownInWindow(窗口/实例)`（或 `UIContext::notifyPointerDownInInstance` 等现有统一入口实现）：
  - 遍历该窗口/实例的 owner + 全部活动/子视口 FocusManager（同一实例、同一窗口范围；不跨实例/不跨独立窗口），对每个 `getCurrentFocused()!=nullptr` 的 FocusManager 将其当前焦点 `m_focusByKeyboard=false`；只隐藏环，不调用 `clearFocus`/`setFocused(false)`，不改焦点所属上下文；
  - 若现有跨视口点击逻辑随后回收/转移子视口焦点，按既有行为执行；指针按下处理不改变事件路由/不吞事件；
  - 跨实例/多窗口互相隔离（实例 A 点击不隐藏实例 B 焦点环）。
- **键盘事件**：按现有 `keyboardTarget`/活动视口路由，只有**实际接收焦点/持有键盘焦点的 FocusManager** 被标记 Keyboard；当焦点导航移动到另一目标控件/上下文时，目标 FocusManager 负责 `setFocused(true,true)` 并成为当前焦点；不要 blanket 将其他子视口 FocusManager 的焦点标 true；跨实例隔离。
- 指针按下隐藏环需覆盖所有实际持有焦点的 FocusManager（owner + 子视口），确保 owner 焦点时点击子视口/空白、子视口焦点时点击 owner/另一子视口都能清除环。
- `FocusLost`（窗口失焦）保持现有实例/焦点路径：`clearFocus`/失焦回调照旧，环随焦点清除自然消失；`FocusGained` 不自动设置/显示环。控件级 `EventType::FocusLost` watcher（EditBox/Slider/NumericUpDown 等）保持。

### 3.3 `FocusManager` / API 口径

- 保留 `bool focusControl(Control* ctl);`：**固定默认 `byKeyboard=false`**，不使用任何 last source/事件残留；行为：合法可聚焦/可见/可启用控件设焦点（旧焦点 `setFocused(false)`、新焦点 `setFocused(true,false)`，更新 `m_currentFocused`）；既有源码兼容。
- 新增重载 `bool focusControl(Control* ctl, bool byKeyboard);`：显式指定来源；`byKeyboard=true` 用于键盘导航/激活/键盘触发的焦点交接（显示环）；`false` 用于指针/程序化默认（不显示环）；若 `ctl` 已聚焦，同样刷新 `m_focusByKeyboard=byKeyboard`。
- 键盘导航方法（`focusNext/focusPrev/focusNextScope/focusPrevScope/focusFirstInScope/focusFirstBoundaryInterior*`）保持 `setFocused(true,true)`；`currentScope`/scope 激活 true；`focusControl` 不参与键盘遍历顺序。
- 当前事件上下文无需暴露给外部程序化 API；内部调用点自行传 `byKeyboard`。`setFocused(true, true)` 仍允许核心/测试显式键盘聚焦；`setFocused(true)` 默认 false。
- **属性优先级与绘制**（`drawFocusRing`）：
  1. `show-focus-ring=false` → 永不上环；
  2. `focus-ring-always-visible=true` → 焦点存在即上环（覆盖指针/键盘来源）；
  3. 默认 `focus-ring-always-visible=false` → 仅 `m_focusByKeyboard==true` 上环；
  4. 增加 `!m_enable || !m_visible` 早退（禁用/隐藏不绘制）；禁用不清焦点对象/焦点顺序/回调（Q2），重新启用后按当前来源与属性判定。
  5. 运行期 `SetBool` 修改 `show-focus-ring`/`focus-ring-always-visible` 立即生效；`GetBool` 读取新默认 false。
- `ControlImpl` 来源刷新接口 `setFocusByKeyboard(bool)`（内部/虚函数即可，不新增 C ABI）；`FocusManager` 通过它更新已聚焦控件来源；`m_focusByKeyboard` 在失焦/销毁/clearFocus 清零。

### 3.4 控件聚焦路径审计（按 Q3 不改焦点归属）

**仅调整来源传参，不新增 Button/CheckBox/ComboBox（含只读箭头）的指针点击焦点转移。** 指针按下统一隐藏旧环（§3.2），既有焦点归属、点击/按压回调、`onFocusLost`、IME/提交顺序保持不变。

| 调用点/控件 | 现有行为 | v1.1 调整 |
|---|---|---|
| TabControl 页签鼠标点击 | `focusControl(this)`（被当 true） | 改用 `focusControl(this,false)`（指针来源）；不改变点击切页/焦点归属/回调；点击 interactive 槽不聚焦 TabControl（保持） |
| TabControl 键盘导航 | 键盘方向键切页不转移焦点；当前已聚焦 | 白名单 KeyDown 标记当前焦点 keyboard=true（显示环），不改切页逻辑 |
| ListView 鼠标点击/行 | `focusControl(this)` | 指针路径传 false；原有焦点归属/点击逻辑保持 |
| ListView 进入/退出 cell 编辑 | `focusControl(box)` / 编辑结束 `focusControl(this)` | 按触发源：鼠标双击/点击→false，键盘 Enter/F2/方向键→true；退出时继承当前编辑启动/结束按键来源；不改变提交/onFocusLost 顺序 |
| TreeView 鼠标点击/行 | `if (!getFocused()) setFocused(true)` / `focusControl` | 指针点击 false（已 false 语义）；编辑进出按鼠标/键盘来源传 false/true；不改变节点回调 |
| EditBox / TextArea / ComboBox 可编辑 | 鼠标 `setFocused(true)` false；键盘导航 true | 保持；不改变编辑/失焦 watcher/选择/IME |
| ComboBox 只读/箭头 | 鼠标点击不新增聚焦（Q3） | 不新增指针焦点转移；焦点环由指针按下统一隐藏（若有旧焦点） |
| NumericUpDown / Slider | 鼠标 `setFocused(true)` false；箭头键/键盘操作 | 鼠标 false 保持；键盘激活/内部按键（白名单及值调节键）通过键盘来源通知当前焦点为 true 显示环；不改变提交顺序 |
| ColorPicker / Dialog / Popup / 弹层 | `Dialog` 初始 `focusControl(m_content)` 固定 true；ColorPicker hexInput 焦点交接 | 按打开/交接触发源：指针点击打开/进入→false；键盘打开/导航→true；弹层焦点环按当前来源；不改变控件关闭/回调顺序 |
| Splitter / 其他 focusable | 既有鼠标/focus 逻辑 | 指针若已有聚焦保持 false；不新增指针焦点转移至未聚焦控件；键盘导航 true |
| Button / CheckBox / ComboBox/其他未主动聚焦控件 | 鼠标点击不改焦点，键盘可聚焦 | **不新增指针聚焦**；鼠标按下仅通过 §3.2 隐藏旧焦点环，旧焦点归属不变；点击回调/切换/onFocusLost 保持；键盘 Tab/Enter/Space 聚焦/激活 true |
| 非 focusable/空白鼠标按下 | 不改焦点（部分 watcher 失焦） | 统一隐藏同窗口实例实际焦点的环；不改变焦点归属（既有失焦 watcher 照常） |

- 审计所有 `focusControl()`/`setFocused(true)` 调用点（grep 清单：`src/TabControl.cpp`、`src/ListView.cpp`、`src/TreeView.cpp`、`src/Dialog.cpp`、`src/ColorPicker.cpp`、`src/EditBox.cpp`、`src/Slider.cpp`、`src/NumericUpDown.cpp`、`src/UICornerstoneAPI.cpp`、`src/UIContext.cpp` 等）并逐项确认来源；默认仅键盘导航/键盘激活/键盘触发的编辑/弹层焦点进入为 true，其余 false。

### 3.5 状态清理与边界

- **隐藏**：控件自身/祖先不可见时不绘制焦点环（既有 draw 可见性守卫）；不修改焦点对象。
- **禁用**（Q2）：仅隐藏焦点环（`drawFocusRing` 增加 `!m_enable` 早退），保留焦点对象/顺序/回调；重新启用后按当前 `m_focusByKeyboard` 与属性决定；不自动 `clearFocus`。
- **销毁/注销**：`unregisterControl`/`~ControlImpl` 清当前指针（现有）；销毁前不访问悬垂；焦点环自然消失。
- **失焦/清空**：`setFocused(false)`/`clearFocus()` 清 `m_focusByKeyboard`；指针点击只隐藏环（§3.2），是否失焦由既有控件/watch路径决定，不新增焦点转移/清理；弹层关闭/就地编辑退出按既有焦点交接，来源按触发键/指针决定。
- **窗口失焦/恢复**（Q4）：保持现有 `FocusLost` 生命周期（焦点清除/回调/提交顺序不变），不新增“保留焦点对象仅隐藏”；`FocusGained` 不自动显环。环因焦点清除自然消失；后端失焦事件在 `EventType::FocusLost` 路由下行为保持不变。
- **中性事件**：MouseMove/MouseUp/MouseWheel/FingerMove/FingerUp/TextInput/修饰键/F 键/非白名单字符/KeyUp 均不得修改 `m_focusByKeyboard` 或隐藏/点亮环；测试覆盖键盘聚焦后仅移动/滚轮/抬起仍显示环。
- **键盘白名单**（Q1 确认）：Tab/Shift+Tab、Left/Right/Up/Down、Home/End、PageUp/PageDown、Ctrl+Tab/Ctrl+Shift+Tab、Enter/Return、Space。白名单 KeyDown 在控件内部导航（焦点对象不变）也令当前焦点 keyboard=true；普通字符/TextInput、修饰键、F 键、普通快捷键为中性；KeyUp 中性。
- **无持久来源**：`focusControl(ctl)` 永远 false；不在 `Push*`/事件结束保留 last source；`notifyControlFocused` 忽略 `byKeyboard` 的现状核对并保证只由显式 `setFocused`/`setFocusByKeyboard` 更新来源。

### 3.6 属性/兼容/文档

- 默认值变化：`include/ControlBase.h` `m_focusRingAlwaysVisible = false`（注释同步）；`docs/appendix/properties.html` 默认值/说明更新；`docs/focus.html`、`docs/faq.html`、`docs/appendix/debugging.html` 等旧“默认 true/鼠标常显”说明更新；发布说明记录行为变化与显式 `focus-ring-always-visible=true` 恢复方式。
- 优先级/默认口径文档：`show-focus-ring=false` 最高；`always=true` 覆盖来源；否则仅键盘来源；`GetBool("focus-ring-always-visible")` 默认 false；运行期切换即时生效。
- 无 C ABI/Binding/PropertyNames/schema 新符号；C ABI `SetBool/GetBool` 通用属性继续可用；旧 DLL 保持旧默认/旧行为（版本锁步说明）。
- 文档补默认/显式覆盖/键盘白名单/中性事件/多实例多视口/窗口失焦说明；无需新增控件截图，但现有焦点环示例截图/文档描述若依赖旧常显需核对刷新。

## 4. 测试与验收计划

新增专项 `test/test_cr_focus_ring_source.cpp`（必要时扩展像素/属性探针；复用 `test_gaps_cabi`/现有焦点测试）：

1. **默认/属性优先级**：默认 `GetBool("focus-ring-always-visible")==false`、`show-focus-ring==true`；显式 always=true + 鼠标聚焦显环；show-focus-ring=false（无论 always/source）无环；always=false + 鼠标/程序化 false 无环 + 键盘 true 有环；运行期 SetBool 切换立即生效（下一帧像素/状态断言）。
2. **事件级来源/中性事件**：
   - 键盘 Tab 聚焦后仅 MouseMove/MouseWheel/MouseUp/FingerMove/TextInput/字符键/修饰键/F 键：环保持显示（`m_focusByKeyboard` 不变），不隐藏/不点亮错误来源；
   - Pointer 聚焦/隐藏后白名单 KeyDown（Tab/Shift+Tab/方向键/Home/End/PageUp/PageDown/Ctrl+Tab/Ctrl+Shift+Tab/Enter/Space）：焦点环显示（含焦点对象不变的内部导航）；KeyUp 中性；
   - 批量注入 `PushMouseButton`+`PushKey` 顺序、事件后程序化 `focusControl(ctl)` 一律固定 false，不因残留来源显示环；指针按下发生在分发前/后不改变焦点归属、不吞事件、不重复回调。
3. **逐控件指针点击隐藏（不新增焦点转移）**：TabControl（页签/槽）、ListView、TreeView、Button、CheckBox、ComboBox（含只读箭头）、EditBox/TextArea、Slider、NumericUpDown、ColorPicker、Splitter：先键盘聚焦显环，再鼠标按下/点击 → 环消失；焦点归属按现有行为（Button/CheckBox/ComboBox 不新增聚焦；已有主动聚焦控件传 false）；点击回调/pressed/onFocusLost/IME/提交顺序与基线一致。
4. **多上下文/多视口/多实例**：
   - owner 控件焦点时点击空白/子视口 → 环隐藏（不改变既有焦点回收）；子视口焦点时点击 owner/另一子视口 → 子视口环隐藏；
   - 键盘事件只标记实际获得焦点的上下文，不把其他子视口焦点标键盘；跨实例各自焦点环互不影响；
   - 窗口 FocusLost 保持既有清焦点/回调/提交行为、环消失；FocusGained 不自动显环；子视口 FocusLost 同上。
5. **禁用/隐藏/销毁/清焦**：当前焦点控件禁用仅隐藏环、焦点对象/顺序/回调不变，重新启用按当前来源恢复判定；隐藏/祖先隐藏/销毁/clearFocus/弹层关闭/就地编辑退出无残留环、无悬垂；多实例不串扰。
6. **控件路径回归**：ColorPicker hexInput 焦点交接、Dialog/Popup 初始焦点（指针打开 false/键盘打开 true）、ListView/TreeView 鼠标/键盘编辑进入退出来源、ComboBox 下拉/只读、NumericUpDown/Slider 失焦提交；既有 Tab/方向键/Home/End/Ctrl+Tab 焦点顺序、焦点边界、EditBox watcher、Button/CheckBox 回调不回归。
7. **渲染/兼容**：像素探针验证焦点环存在/消失（焦点环颜色像素）及缩放/主题/裁剪/滚动/弹窗；三后端构建与冒烟；旧布局/旧 DLL/旧测试基线（默认变化同步）、全量 Debug/Release 回归；文档/截图核对。

## 5. 开放问题 / 实施前确认

Q1/Q2/Q5 已由设计器评审确认；Q3/Q4 已按评审决策收敛（不新增 Button/CheckBox/ComboBox 指针焦点转移；保持 FocusLost 现有生命周期）。遗留需设计器/用户确认的细节：

1. **指针按下处理与其他控件失焦顺序**：指针 `MouseDown` 统一在同窗口/实例 FocusManager 隐藏环发生在分发前（仅置来源 false），既有控件自身的失焦/聚焦逻辑随后执行；是否同意（预计无行为冲突，需测试旧焦点 `onFocusLost` 次数/顺序）。
2. **键盘白名单中 Enter/Space**：评审已确认计入 Keyboard；当焦点在 Button/CheckBox 已由指针聚焦？Q3 不新增指针聚焦，Button 一般不会 pointer-focused；若其他控件已 pointer-focused，按 Enter/Space 视为键盘激活并显示环（符合 Q1）——确认无例外。
3. **`focusControl(ctl)` 默认 false** 对现有内部调用的影响：所有键盘导航使用真正的导航方法（`focusNext/Prev/...`）或显式 `byKeyboard=true`；审计到的 `Dialog/ColorPicker/ListView/TreeView` 内部焦点交接按 §3.4 来源补齐，如需某个内部路径保持旧常显请评审列出。

## 6. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-23 | 初稿（待评审，未实施）：FocusManager 输入来源、默认 always-visible=false、统一指针/键盘聚焦路径、优先级、状态清理、测试/文档计划 |
| v1.2 | 2026-12-23 | 引擎实施/自检完成（待设计器联调）：按 v1.1 落点实现默认 always-visible=false、事件级 `EventDispatchScope`（仅 MouseDown/FingerDown 隐藏；白名单 KeyDown 置 Keyboard；中性事件不改来源；无持久 last source）、多上下文指针传播、`focusControl(ctl)` 默认 false + 显式重载/已聚焦刷新、内部交接按来源传参、Button/CheckBox/ComboBox 不新增指针聚焦、FocusLost 生命周期保持；新增测试/文档/release 同步；详见 §7 |
| v1.1 | 2026-12-23 | 按设计器评审修订（待复核）：来源改为事件级/分发期派生（仅 MouseDown/FingerDown 隐藏环；Move/Up/Wheel/FingerMove/TextInput/修饰键/普通字符中性；白名单 KeyDown 显环；无持久 last source）；指针按下跨 owner/子视口同实例传播且跨实例隔离；Q3 明确不新增 Button/CheckBox/ComboBox(只读) 指针聚焦；Q4 保持 FocusLost 清焦点/回调/提交生命周期；`focusControl(ctl)` 固定默认 false + 显式重载 + 已聚焦来源刷新/notifyControlFocused 核对；确认 Q1 键盘白名单/Q2 禁用仅隐藏/Q5 默认与优先级；补审计/多视口/中性事件/兼容测试与开放细节 |
| v1.3 | 2026-12-24 | 代码检视跟进：`notifyControlFocused` 的 `byKeyboard` 保留兼容形参并注释来源由 `setFocused()/setFocusByKeyboard()` 写入；同批修复 TabControl 混合手势 Pressed 残留并复跑三后端/全量；详见 §7.4 |

## 7. 实施与自检记录（2026-12-23）

### 7.1 实施落点

- `include/ControlBase.h` / `src/ControlBase.cpp`：`m_focusRingAlwaysVisible` 默认改为 `false`；新增 `Control::setFocusByKeyboard(bool)`（`ControlImpl` 仅在已聚焦时刷新来源不触发回调）；`setFocused` 同状态时刷新来源；`drawFocusRing` 增加 `!m_enable || !m_visible` 早退（优先级 `show-focus-ring=false` → `always-visible=true` → `m_focusByKeyboard`）。
- `include/FocusManager.h` / `src/FocusManager.cpp`：`focusControl(Control*)` 固定转调 `focusControl(ctl, false)`；新增 `focusControl(Control*, bool byKeyboard)`（旧焦点失焦、新焦点聚焦、已聚焦用 `setFocusByKeyboard` 刷新来源）；新增事件级、分发期派生的 `EventDispatchScope`（`MouseDown/FingerDown` 指针动作；键盘白名单 `KeyDown` Tab/Left/Right/Up/Down/Home/End/PageUp/PageDown/Return/Space 标记键盘，含 Ctrl/Shift 修饰；其余含 Move/Up/Wheel/TextInput/字符/修饰/F 键/KeyUp 中性；作用域结束恢复，无持久 last source）；`notifyPointerDownInWindow` 递归同窗口/实例 owner+全部子视口实际持有焦点的 FocusManager 仅清 `m_focusByKeyboard=false` 不改焦点/不回调；`notifyKeyboardInput` 仅标记实际接收上下文；`focusFirstInScope(scope, byKeyboard=true)` 兼容默认；`isKeyboardEventInProgress` 供内部交接按触发源显式传参。
- `src/ControlBase.cpp`（`TopControl::eventLoopEntry`）与 `src/Bench.cpp`（`Bench::handleEvent`）：统一在事件分发入口创建 `EventDispatchScope`（OS 轮询、注入队列、直接派发、观察者/捕获路径一致）。
- 内部焦点交接来源补齐：`TabControl` 页签鼠标点击 `focusControl(this,false)`；`ListView`/`TreeView` 编辑进出与 `focusHandling` 按 `isKeyboardEventInProgress()` 传参；`ColorPicker` open/close/togglePopup 显式 `bool byKeyboard`（鼠标/键盘分支区分）；`Popup::focusFirstContent` 按事件来源传 `focusControl(...,byKeyboard)` / `focusFirstInScope(this,byKeyboard)`；`EditBox`/`Slider` 已聚焦刷新来源；`setFocused(true)` 鼠标路径保持默认 false。
- 未改变：Button/CheckBox/ComboBox（含只读箭头）不新增指针聚焦；窗口 `FocusLost` 现有清焦点/回调/生命周期保持（`UICornerstoneAPI` FocusLost 路径未改）；无新增 C ABI/Binding/PropertyNames/schema 键；`UICornerstone_Debug_IsControlFocused` 等调试接口不变。
- 文档：`docs/focus.html`（3.6.2/3.6.3）、`docs/faq.html` Q10、`docs/appendix/properties.html`（默认/优先级）、`docs/appendix/debugging.html`、`docs/advanced/tools.html`（FocusManager API）、`docs/advanced/multiwindow.html`、`README.md`、`design/API_Mapping_Table.md`。

### 7.2 自动化测试与验证

- 新增专项 `test/test_cr_focus_ring_source.cpp`（注册 `test/CMakeLists.txt`）：默认 `focus-ring-always-visible=false` / `show=true`；`focusControl` 默认 false/显式 true/已聚焦刷新/同状态 `setFocused` 刷新；中性事件（Move/Wheel/Up/TextInput/字符/修饰/F/KeyUp）保持环；指针按下空白隐藏环且不改焦点；白名单 KeyDown（Home/End/PageUp/PageDown/方向键/Return/Space）显示环；Tab 导航焦点跟随；Q3 Button/CheckBox 点击不抢焦点并隐藏旧环；EditBox 指针聚焦无环、键盘导航显示；优先级 `always=true`/`show=false`；禁用/隐藏在保留焦点对象前提下隐藏环并可恢复；`focusControl` 无残留 last source；多视口 owner+子视口指针按下统一隐藏、键盘仅点亮接收上下文；窗口 FocusLost 清焦点生命周期保持；像素焦点环探针。Debug **75/75 PASS**。
- 既有 `test_tabcontrol` 45/45、`test_cr_leading_interactive` 22/22 通过；全量 Debug 回归：`**115 OK / 0 FAILED**（`bash testing_scripts/run_regression.sh`，SDL3 Debug；含 `test_cr_tab_trailing`、`test_cr_focus_ring_source`、`test_release_binding_probe` 31/31、`test_tabcontrol`、`test_cr_leading_interactive`）`。
- 三后端构建/运行：`三后端 Debug：SDL3 / SFML / raylib 均构建并运行 `test_cr_tab_trailing` **112/112** 与 `test_cr_focus_ring_source` **75/75**（SFML 首帧字体加载较慢，测试在首帧渲染后立即执行检查；raylib 链接仅既有 LNK4098 警告）`。
- 发布同步：`Release 三后端构建 + `test_release_binding_probe` **31/31**；交付哈希 DLL `b21f8dde…`、validator `5cfc7ec2…`、schema `efb4f63b…`、PropertyNames `419b0b7b…`、`UICornerstone.h` `1e324539…`、`UICornerstone.cpp` `75f9968a…`；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（LICENSE/README/.git 保留），`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、negative `bad_tab_trailing_control_type.json` 正确报错 FAIL；文档/手册截图随 release/docs 同步`。

### 7.3 已知边界/设计器联调注意

- `Control::setFocusByKeyboard` 为新增纯虚接口 → `Control`/`ControlImpl` vtable 变化，核心 C++ 集成需同批重编译；C ABI/旧 DLL 保持旧默认/旧行为（版本锁步）。
- `focus-ring-always-visible` 默认 `true→false` 为明确行为变更：旧布局/宿主如依赖指针聚焦常显环，需显式设置 `true`。
- 指针按下隐藏环不吞事件、不改变焦点归属；`always-visible=true` 时指针按下仍显示；`show-focus-ring=false` 始终不显示。
- 多窗口/多视口宿主跨线程/自定义输入分发时，通过现有队列/Bench 入口派发即遵循事件级来源；直接调用控件 `handleEvent` 的单测/嵌入自定义路径可由调用方显式 `focusControl(ctl, byKeyboard)` 指定来源。

### 7.4 代码检视跟进（2026-12-24）

- 设计器《CR20261223001_CR20261223002_引擎代码检视意见.md》通过（无阻塞项）。处理观察项：`FocusManager::notifyControlFocused(Control*, bool byKeyboard)` 的 `byKeyboard` 保留为兼容形参并加注释（来源由 `setFocused()/setFocusByKeyboard()` 统一写入），无行为变更。
- 同步修复 TabControl 混合手势左键抬起 Pressed 残留（详见 CR20261223001 §9.4；因同批回归复跑）：`test_cr_focus_ring_source` **75/75**、三后端与全量回归通过；Release 三后端核心 DLL 已重编同步（`UICornerstone.dll 58d1c5f2`），`test_release_binding_probe` Debug/Release 31/31，`check_release_headers.py --submodule-root` PASS（788 常量）。
