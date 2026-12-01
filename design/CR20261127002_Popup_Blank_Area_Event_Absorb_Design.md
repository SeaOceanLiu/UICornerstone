# CR20261127002 设计：Popup/Dialog 空白区鼠标事件吸收（含 ColorPicker/ComboBox 浮层）

> 状态：**v2 已实施并交付（2026-11-27）· 引擎 closed；等待设计器接入原始轮询屏蔽**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261127002（设计器 open / 引擎 closed）
> 类型：bug（浮层事件穿透）
> 评审：`CornerstoneDesigner/Temp/CR20261127001_CR20261127002_设计评审意见_2026-11-27.md`
> 关联：ColorPicker 的弹窗为 `Dialog`（继承 Popup）；ComboBox 下拉为 `Popup`；ContextMenu 继承 Popup
> 边界：本文档只做引擎设计；**评审通过后方可实施**（CR 协作规则）

## 1. 问题与根因

### 1.1 现象

- Popup/Dialog 的**空白区**（非子控件区域）MouseDown/Up/Move/Wheel 返回 `false`，事件继续向下层控件/owner 树/宿主轮询链传播。
- 设计器实测：
  - 槽配置 Popup 空白区可拖动（宿主原始鼠标轮询驱动窗口移动）；
  - 拖动“新建类型”ComboBox 下拉滚动条时，槽配置窗跟着移动；
  - ColorPicker 打开的 Dialog 空白区同样可能把按下/移动传给下层画布。

### 1.2 根因（源码证据）

| 项 | 现状 | 依据 |
|---|---|---|
| Popup 事件入口 | `Popup::handleEvent` 对 MouseWheel 仅在命中自身 rect 时尝试子控件，未消费返回 false；其余直接 `Panel::handleEvent` | `src/Dialog.cpp:220-234` |
| Panel 行为 | `Panel::handleEvent` 先 `ControlImpl::handleEvent`（子控件/自身命中），空白区返回 false | `src/Panel.cpp:43-53` |
| 兄弟遮挡 | `dispatchToChild` 有 sibling 遮挡判断，通常能挡住下层引擎控件；但宿主原始轮询不看 consumed | `src/ControlBase.cpp:537-552` |
| 子视口回退 | `TopControl::eventLoopEntry` 未消费事件回退 owner 树；浮层不在同一兄弟链时仍会下发 | `src/ControlBase.cpp:1551-1589` |
| 已有浮层优先路由 | `hasVisibleOverlay` 让 owner 独占引擎鼠标路由，但**宿主原始轮询**仍可绕过 | `src/UICornerstoneAPI.cpp:277-301` |
| ColorPicker | 弹窗是 `Dialog`（`make_shared<Dialog>`），继承 Popup；空白区同样未吸收 | `include/ColorPicker.h:47`、`src/ColorPicker.cpp:105-137` |
| ComboBox | 下拉是 `Popup`，列表/滚动条为子控件；空白区未吸收 | `src/ComboBox.cpp:51-99` |

**结论**：浮层命中自身 rect 但子控件未消费时，事件没有“宿主边界吸收”语义；同时宿主原始轮询没有可查询的浮层命中 API。

## 2. 目标与非目标

### 2.1 目标

1. Popup/Dialog/ConfirmPopup/ColorPicker Dialog/ComboBox Popup/ContextMenu 的**空白区**吸收 MouseDown/MouseUp/MouseMove/MouseWheel，不再传给下层控件/owner 回退。
2. 子控件事件优先级不变：子控件消费则正常处理。
3. 外部点击关闭语义不变：`beforeEventHandlingWatcher` 先处理 outside-click；弹窗外部事件不吸收。
4. 提供宿主原始轮询可用的可见浮层命中查询（建议 C ABI），让设计器能在 SDL 原始鼠标处理前屏蔽拖窗/画布平移/框选。
5. ColorPicker/ComboBox 作为同源宿主一并回归，不单独加补丁。

### 2.2 非目标

- 不引入“透明浮层鼠标穿透”默认能力；如需 `mouse-through`/`modal=false` 另行评审（默认吸收）。
- 不改变 Popup 的 outside-click/Esc 关闭、焦点、层级、绘制。
- 不改变 MenuBar 面板（MenuPanel）既有交互；本 CR 聚焦 Popup/Dialog 族。
- 不改变子控件自身的 hover/press 判断。

## 0. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-27 | 初版：Popup 空白区吸收 + 可见浮层查询 |
| v2 | 2026-11-27 | 按设计器评审修订：Wheel 统一走 Panel（保留 Popup 自身回调）；查询递归子视口；纳入 Finger 事件；查询仅 Popup 族并明确 MenuPanel 缺口；补捕获手势/浮层外 Move-Up/底层 hover 语义与测试 |

## 3. 方案

### 3.1 Popup 基类吸收（核心）

`Popup::handleEvent` 改为：

```cpp
bool Popup::handleEvent(shared_ptr<Event> event) {
    if (!m_enable || !m_visible) return false;

    const bool isDown = event->m_type == EventType::MouseDown ||
                        event->m_type == EventType::FingerDown;
    const bool isUp = event->m_type == EventType::MouseUp ||
                      event->m_type == EventType::FingerUp;
    const bool isMove = event->m_type == EventType::MouseMove ||
                        event->m_type == EventType::FingerMotion;
    const bool isWheel = event->m_type == EventType::MouseWheel;
    float mx = 0, my = 0;
    bool hasPos = false;
    if (event->m_type == EventType::MouseMove || event->m_type == EventType::FingerMotion) {
        mx = event->mousePos.x; my = event->mousePos.y; hasPos = true;
    } else if (isWheel) {
        mx = event->mouseWheel.x; my = event->mouseWheel.y; hasPos = true;
    } else if (event->m_type == EventType::MouseDown || event->m_type == EventType::MouseUp) {
        mx = event->mouseButton.x; my = event->mouseButton.y; hasPos = true;
    } else if (event->m_type == EventType::FingerDown || event->m_type == EventType::FingerUp) {
        mx = event->mousePos.x; my = event->mousePos.y; hasPos = true;
    }
    const bool inside = hasPos && isContainsPoint(mx, my);

    // 浮层外滚轮：不吸收；内部滚轮统一给 Panel（子控件 + Popup 自身 wheel 回调）
    if (isWheel && !inside) return false;

    if (isDown && inside) m_absorbGesture = true;
    if (isDown && !inside) m_absorbGesture = false;

    // 捕获手势：按下在浮层内 → Move/Up 即使移出浮层也吸收，避免下层收到无配对 Up
    const bool gesture = m_absorbGesture && (isMove || isUp);
    const bool consumed = Panel::handleEvent(event);
    if (isUp) m_absorbGesture = false;
    if (consumed) return true;
    return inside || gesture;
}
```

- Wheel：无论空白/子控件均先走 `Panel::handleEvent`，保留 Popup 自身 `mouse-wheel` 回调；仅“命中浮层”时在未消费后吸收。
- Down/Up/Move：子控件/Popup 自身优先；空白区命中即吸收。
- **捕获手势**：按下起点在浮层内时 `m_absorbGesture=true`，后续 Move/Up（含移出浮层）继续吸收，避免下层收到无配对 Up/Hover；Up 清除。`FingerDown/Up/Motion` 同语义。
- 外部事件：`inside == false` 且无捕获手势 → 返回 false，不吞 outside-click；watcher 仍负责关闭其他浮层。
- `close()`/`setVisible(false)` 复位 `m_absorbGesture=false`；避免关闭后残留。
- ColorPicker 的 Dialog、ComboBox 的 Popup、ConfirmPopup、ContextMenu 自动继承，无需各宿主重复实现。

### 3.2 可见浮层命中查询（宿主原始轮询）

建议新增 C ABI（可选但解决设计器原始轮询的关键）：

```c
/* 判断窗口坐标点是否落在当前实例（含子视口）任一可见 Popup/Dialog 浮层内。
 * 1=是，0=否/无实例/无可见浮层。供宿主原始鼠标轮询在引擎事件前屏蔽拖窗/画布操作。
 * 注意：本查询只覆盖 Popup 族（Popup/ConfirmPopup/Dialog/ContextMenu），
 *       MenuPanel 不在本 CR 范围（已知缺口，另议）。 */
UICORNERSTONE_API int UICornerstone_IsPointInVisiblePopup(
    UIInstance instance, float x, float y);
```

实现：

- 递归遍历 `instance` 及其 `children` 子视口；
- 每个实例检查 `bench->getChildren()` 中 `ControlType::Popup/ConfirmPopup/Dialog`（ContextMenu 的 ctlType 为 Popup）且 `visible` 的控件；
- `c->isContainsPoint(x,y)` 命中返回 1；多浮层叠放返回任一命中（不要求最顶层身份）；
- 隐藏/已 close 的浮层不计（`close()` 已置 visible=false）；
- 坐标与引擎事件一致（窗口绝对坐标）；子视口 Popup 的 `getDrawRect` 也是窗口绝对坐标，可直接判断；
- 不改变引擎事件路由，仅提供查询。
- **MenuPanel 语义**：本查询不包含 MenuBar 的 MenuPanel；MenuPanel 空白穿透问题若确认，另立 CR。命名保持 `Popup` 而非 `Overlay`，避免语义扩张。

C++ Binding：

```cpp
bool IsPointInVisiblePopup(float x, float y);
```

**宿主约定**：设计器在 SDL 原始鼠标 Down/Move 之前先查该 API；命中则跳过拖窗/画布平移/框选，把原始事件交给引擎（或忽略）。这样即使宿主轮询绕过 consumed，也不会再拖宿主。

> 若评审不希望新增 ABI，可退化为文档约定：宿主自行缓存可见 Popup rect 并屏蔽原始轮询；但需要设计器维护所有浮层生命周期，风险更高。推荐新增该查询。

### 3.3 ColorPicker / ComboBox 专项

- **ColorPicker**：`m_dialog` 为 `Dialog`，基类吸收即覆盖空白区；`ColorPicker::handleEvent` 的 swatch 点击逻辑不变。需回归：
  - Dialog 空白区 MouseDown/Move 不触发下层画布；
  - 颜色预设/滑块/hex 子控件点击正常；
  - outside-click/Esc 关闭仍生效。
- **ComboBox**：`m_popup` 为 `Popup`；列表空白、滚动条外侧、popup 底部空白均吸收；滚动条子控件拖动正常；`beforeEventHandlingWatcher` 的点击 combo 收起语义不变。
- **ContextMenu**：继承 Popup；菜单项/子菜单命中正常，空白不穿透。
- **MenuPanel**（MenuBar 下拉）不在本 CR 改动范围；查询也不包含它，避免“查询命中但引擎不吸收”的语义错位；如后续确认穿透问题另立 CR。
- **Finger/Touch**：`FingerDown/FingerUp/FingerMotion` 纳入空白区吸收与捕获手势；坐标取 `event->mousePos`（与 ControlImpl 现有触摸路径一致）。
- **底层 hover 定稿（T17）**：本 CR **接受底层 hover 可能保留**（`ControlImpl::update` 仍按坐标判定，不因浮层遮挡清除）；事件吸收/查询不受影响，文档明确此视觉残留；若后续需要清理另立 CR。T17 按“不要求清除、不得影响吸收”验收。
- **手势生命周期**：`close()` / `setVisible(false)` / `beforeEventHandlingWatcher(FocusLost)` / 浮层外 MouseDown/FingerDown 均复位 `m_absorbGesture`；避免后续 Move 误吸收。
- **Finger 外部点击**：`beforeEventHandlingWatcher` 已支持 FingerDown 外部关闭（与 MouseDown 同语义）；Touch 不触发 outside 关闭的例外若存在，文档/测试明确。

## 4. 语义与边界

| 场景 | 行为 |
|---|---|
| 浮层内子控件命中 | 子控件消费，返回 true；不改变原逻辑 |
| 浮层内空白 MouseDown/Up/Move | 吸收，返回 true；下层不收到 |
| 浮层内空白 MouseWheel | 吸收，返回 true；下层不滚动 |
| 浮层外 MouseDown | watcher 先 outside-click；事件继续派发（可能关闭浮层并点中下层） |
| 浮层外 MouseMove/Wheel（无捕获） | 不吸收；下层可见交互继续（与现有 outside 语义一致） |
| 浮层内按下 → 浮层外 Move/Up | 捕获手势吸收 Move/Up；下层不收到无配对 Up/Hover |
| 浮层内子控件捕获 → 拖出 | 子控件先收；未消费时 Popup 按捕获手势吸收 |
| 隐藏/disabled 浮层 | `m_visible/m_enable` 守卫，不吸收 |
| 嵌套浮层 | 顶层子 Popup 先命中吸收；父/下层不再收到 |
| FingerDown/Up/Motion | 与鼠标同语义吸收/捕获 |
| 宿主原始轮询 | `IsPointInVisiblePopup` 返回 1 时宿主跳过拖窗/画布操作 |

## 5. 兼容性与影响

| 项 | 影响 |
|---|---|
| Popup/Dialog/ConfirmPopup/ContextMenu/ColorPicker/ComboBox | 空白区行为变为吸收；子控件/outside-click 不变 |
| MenuPanel/MenuBar | 本 CR 不改，查询也不包含；已知缺口，另议 |
| C ABI/Binding | 新增 1 个查询函数（推荐）；无既有签名变化；查询递归子视口 |
| JSON/schema | 无变化 |
| 事件消费 | 引擎内部 `dispatchToChild`/owner 回退不再收到浮层内空白事件 |
| 测试 | 需要覆盖 Popup/Dialog/ColorPicker/ComboBox/ContextMenu + 宿主原始轮询查询 |

## 6. 测试计划

新增 `test/test_cr_popup_absorb.cpp`（或扩展现有 `test_dialog`/`test_colorpicker`/`test_combobox`，三后端）：

| # | 用例 | 断言 |
|---|---|---|
| T1 | Popup 空白 MouseDown/Up | 返回 true；下层 Button click 不触发；Popup 不关闭 |
| T2 | Popup 空白 MouseMove | 返回 true；下层 hover 不变化 |
| T3 | Popup 空白 MouseWheel | 返回 true；下层滚动不变化 |
| T4 | Popup 子 Button 点击 | 正常触发；Popup 不关闭（若按钮未 close） |
| T5 | 外部点击 | `onOutsideClicked` 触发；事件继续，下层可收到（现有语义） |
| T6 | Dialog/ConfirmPopup 空白 | 同 T1~T3；确认/取消子按钮正常 |
| T7 | ColorPicker Dialog 空白 | 不触发下层画布；预设/滑块/hex 正常；Esc/outside 关闭 |
| T8 | ComboBox 下拉空白/滚动条 | 空白不穿透；滚动条拖动正常；combo 收起逻辑不变 |
| T9 | ContextMenu 空白 | 菜单项正常；空白不穿透 |
| T10 | `IsPointInVisiblePopup` | 可见 Popup/Dialog/ColorPicker/ComboBox 内 1；外/隐藏 0；多浮层叠放 |
| T11 | 原始轮询集成约定 | 查询 1 时宿主跳过 drag（设计器侧自测/文档） |
| T12 | 1.5×/2× 缩放 | 命中与吸收使用 getDrawRect，缩放一致；查询坐标一致 |
| T13 | Popup 自身 mouse-wheel 回调 | 空白滚轮返回 true **且** Popup 注册的 wheel 回调触发；子控件滚轮优先 |
| T14 | 浮层内按下 → 外 Move/Up | 捕获手势吸收；下层不收到无配对 Up/Hover |
| T15 | 子视口浮层查询 | 主实例查询能看到子视口内 Popup/Dialog；子视口实例查询也为 1 |
| T16 | MenuPanel 查询语义 | 可见 MenuPanel 不计入 `IsPointInVisiblePopup`（返回 0）；文档已知缺口 |
| T17 | 底层 hover 语义定稿 | 接受底层 hover 可能保留并文档化；验证不影响吸收/查询（不要求清除） |
| T18 | Finger 空白区 | FingerDown/Up/Motion 与鼠标同语义吸收/捕获 |

- 既有回归：`test_dialog`、`test_dialog_cabi`、`test_colorpicker`、`test_combobox`、`test_combobox_cabi`、`test_contextmenu`、`test_cr_contextmenu_*`、`test_cr_slot_controls`。
- 三后端 `auto=5`；SDL3 全量回归（历史失败已清零）无新增。
- `validate_layout --strict`：schema 不改，仍 PASS。

## 7. 文档与交付

| 文件 | 更新 |
|---|---|
| `include/UICornerstoneAPI.h` | `IsPointInVisiblePopup` 声明/坐标/生命周期说明 |
| `binding/include/UICornerstone.h` / `.cpp` | `IsPointInVisiblePopup` |
| `binding/src/DynamicApi.h` / `.cpp` | 函数指针 |
| `docs/controls/dialog.html` / `popup` 相关页 | 空白区吸收/outside-click 语义、宿主原始轮询约定 |
| `docs/controls/colorpicker.html` | Dialog 空白吸收 + 子控件/关闭回归 |
| `docs/controls/combobox.html` | 下拉空白/滚动条吸收 |
| `docs/appendix/capi.html` / `binding.html` | 查询函数 |
| `design/API_Mapping_Table.md` | CR20261127002 行（新增查询 API） |
| `README.md` | 新测试条目 |
| `design/guidelines/history.md` | 实施记录 |

- 截图：现有 ColorPicker/ComboBox/Dialog 视觉未变，不需要新截图；如需展示“拖动不再带动宿主”，可加交互示意（非必须）。
- 实施前审计：所有 `Popup/Dialog/ConfirmPopup/ColorPicker/ComboBox/ContextMenu` 创建点，确认无依赖空白穿透；当前未发现 `mouse-through` 用法。

## 8. 实施清单（评审通过后）

1. `Popup::handleEvent`：按 §3.1 吸收空白区；复用 `dispatchToChild`；ColorPicker/ComboBox/ContextMenu 无需各写。
2. `UICornerstone_IsPointInVisiblePopup`：API 头/实现；递归 instance + children 子视口；仅 Popup/ConfirmPopup/Dialog（不含 MenuPanel）；C++ Binding + DynamicApi。
3. 测试：新增/扩展浮层吸收与查询；三后端。
4. 文档/API 映射/README/history。
5. Release 构建/同步；引擎项 closed，等待设计器接入原始轮询屏蔽。

预估改动：~60 行引擎 + ~40 行 Binding + ~300 行测试/文档；无 schema 变更。

## 9. 风险与评审点

| 编号 | 问题 | 建议 |
|---|---|---|
| Q1 | 是否吸收 MouseMove/Wheel 空白区 | 已采纳：吸收；Wheel 统一走 Panel 保留自身回调 |
| Q2 | 是否新增 `IsPointInVisiblePopup` | 已采纳：新增；递归子视口；否则设计器原始轮询仍可能拖窗 |
| Q3 | `MenuPanel` 是否包含在查询/吸收 | 已定：查询不含 MenuPanel（命名保持 Popup）；MenuPanel 另议，文档列已知缺口 |
| Q4 | outside-click 是否仍不吞外部事件 | 保持不变：watcher 关闭后返回 false，事件继续 |
| Q5 | 透明浮层穿透 | 本 CR 不提供；默认吸收；实施前审计所有 Popup 创建点，确认无依赖穿透 |
| Q6 | 多浮层层级 | 依赖 bench children 反向顺序；查询任一命中即 1，吸收由顶层子 Popup 先处理 |
| Q7 | 捕获手势 | 已定：按下起点在浮层内时 Move/Up 移出仍吸收；Up 清除；close 复位 |
| Q8 | Finger/Touch | 已纳入吸收/捕获语义；补 T18 |
| Q9 | 底层 hover | 打开/首次吸收 Move 时检查；必要则清理底层 hover（T17） |

## 10. CR 状态

- 设计器：open（已加宿主侧临时防护）
- 引擎：open（**设计待评审，未实施**）
- 评审通过后按 §8 实施；未通过按意见修订再提交。

## 11. 实施记录（2026-11-27）

- 实现：`Popup::handleEvent` 统一 `Panel::handleEvent`（保留自身 wheel 回调）+ 空白区吸收；Finger 纳入；`m_absorbGesture` 捕获手势（Down 内 → Move/Up 外继续吸收，Up/close/隐藏/FocusLost/外部 Down 复位）；`beforeEventHandlingWatcher` 支持 FingerDown 外部关闭。
- `UICornerstone_IsPointInVisiblePopup`：递归 instance + children 子视口，仅 Popup/ConfirmPopup/Dialog（不含 MenuPanel）；子视口按 viewport 可见矩形守卫；C++ Binding + DynamicApi。
- ColorPicker Dialog、ComboBox Popup、ContextMenu 通过基类覆盖；T17 定稿为接受并文档化底层 hover。
- 测试：`test_cr_popup_absorb` 三后端 **22/22**（空白吸收、wheel 回调、finger、捕获跨边界、外部关闭、FocusLost、子视口查询、MenuPanel 排除）。
- 既有回归：SDL3 全量通过；`test_dialog`/`test_dialog_cabi`/`test_colorpicker`/`test_combobox*`/`test_contextmenu*` 通过。
- 文档：dialog/colorpicker/combobox/capi/binding/API 映射/README/history。
- 交付：Release DLL SHA256 `bbcaf2ce0b683f0dfa7747d69feef6f1ddfe046464ddabfe9e4c9e0ac7c9ebd4`；已同步 `subModules/UICornerstone`。
