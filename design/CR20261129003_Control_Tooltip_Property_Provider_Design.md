# CR20261129003 设计：控件级显式 Tooltip 属性 + 显示前 Provider

> 状态：**v4 定稿：已通过复核并实施（2026-11-29）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261129003（设计器 open / 引擎 open）
> 类型：requirement（通用控件能力 + 实例级回调）
> 方案：CR 已确认 **方案 B**——新增通用控件属性 `tooltip`，复用现有 `TooltipManager`/overlay，不新增独立布局控件
> 关联：CR20261127004（候选/遮挡/延迟/浮层）、CR20261129001（最终绘制阶段）、CR20261129002（主题 padding/尺寸）
> 边界：本文档只做引擎设计；设计器侧属性面板“提示文本”字段、Provider 接入与自测由设计器会话完成。评审通过并收到实施指示后才改源码。

## 1. 背景与需求

### 1.1 现状

CR20261127004 只实现“文本被截断时自动提示完整文本”：

- 候选由各控件在绘制期登记（`TooltipManager::addCandidate`，`src/Tooltip.cpp:82-89`）；
- 提示内容固定为被裁剪的原文；
- 只有实例级开关/延迟/最大宽度（`UICornerstone_SetTooltipEnabled/Delay/MaxWidth`）；
- 没有逐控件自定义提示文本，也没有“显示前查询业务数据”的钩子。

### 1.2 用户需求

1. 给按钮、图标、控件加**自定义帮助文本**，内容可以与 caption 不同，且不要求文本被截断。
2. 显式提示与自动截断提示共存时，显式优先；子控件/内部 item 的提示优先于父控件显式提示（最深命中优先）。
3. Tooltip 显示前可触发用户回调，按控件/行/单元格查询业务数据，决定保留、替换或抑制提示。
4. 不新增独立 Tooltip 控件：Tooltip 不参与布局/命中/焦点，需要顶层 overlay、延迟、遮挡、边缘翻转；做成普通控件会造成“树内控件 + 树外浮层”的双重身份。

### 1.3 方案边界（CR 已确认）

- 采用方案 B：通用控件属性 `tooltip`（string，默认空）+ 现有 Manager/overlay。
- v1 只支持纯文本；不支持富文本/图片/可交互内容。
- 不做逐控件 `tooltip-delay` / `tooltip-placement`；复用实例 delay + 自动定位。
- 沿用通用 `SetString/GetString`，不新增专属属性 ABI。
- 实例级 Provider v1 只做一个回调，不逐控件注册。

## 2. 目标与非目标

### 2.1 目标

1. `ControlImpl` 增加通用字符串属性 `tooltip`，所有控件可读写；JSON、通用 C ABI、C++ Binding、schema、用户手册同步。
2. `tooltip` 非空 → 鼠标悬停该控件时显示该文本，与是否截断无关；空串 → 回退自动截断提示。
3. 同一控件同时存在显式提示与自动截断提示时，显式优先。
4. 子控件/内部 item（TreeView 行、ListView 列头/单元格、ComboBox 项、Tab、Status/Menu 项等）的提示优先于父控件显式提示（最深命中优先）。
5. 新增实例级 Tooltip Provider：在 hover delay 到达、候选已选中、overlay 尺寸计算/绘制之前调用一次；支持 Keep/Replace/Suppress；默认文本为当前解析出的文本（显式或自动）。
6. 复用实例 delay/maxWidth、主题 `.tooltip`、Popup/Menu 遮挡、边缘翻转、缩放/DPI、`DismissTooltip`；子视口/多实例各自独立。
7. 不参与布局、命中、焦点，不拦截鼠标；不新增控件类型/工具箱条目。

### 2.2 非目标

- 不做独立 Tooltip 控件/声明式节点。
- 不支持富文本、图片、超链接、可交互 Tooltip。
- 不做逐控件延迟/位置/最大宽度（v1 只用实例配置）。
- 不做每帧 Provider 轮询或显示期间自动刷新；数据变化由宿主 `DismissTooltip` 后移出再悬停触发（沿用既有 `m_dismissedKey`；原地刷新另议）。
- 不做 Tooltip 内容的多语言/变量替换（宿主可在 Provider 内完成）。
- 不改变 CR20261127004 的自动截断判定与省略号行为。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 新增独立 `Tooltip` 控件，挂到目标控件旁 | 声明式直观 | 需要布局/命中/焦点豁免；顶层 overlay/延迟/遮挡/翻转都要重做；树内树外双重身份 | 不采用（CR 已否决） |
| B | **通用控件属性 `tooltip` + 现有 Manager；实例级 Provider** | 复用全部既有能力；逐控件零新增 ABI；Provider 可集中查数据 | 需要明确优先级/候选登记点；Provider 生命周期/重入约束 | **推荐（CR 已确认）** |
| C | 每个控件新增专属 `SetXxxTooltip` ABI | 类型安全 | ABI 膨胀；与通用属性系统重复；Binding/Release 同步成本高 | 不采用 |
| D | 只在设计器侧维护提示映射 | 引擎零改动 | 引擎内部 item 命中/裁剪不可见；跨宿主不可复用 | 不采用 |

**决策：B。**

## 4. 详细设计

### 4.1 属性与存储

#### 4.1.1 PropertyNames

```cpp
// include/PropertyNames.h
PROP_CONSTEXPR const char* kTooltip = "tooltip";   // CR20261129003：控件级显式提示（纯文本）
```

- 与主题类 `.tooltip`（`kTooltipThemeClass = "tooltip"`）**命名空间不同**：一个是控件属性键，一个是 CSS class；运行时不冲突。
- 属性键为 `"tooltip"`，JSON 字段同名；设计器属性面板“提示文本”直接映射。
- 若评审认为与主题类混淆，可改为 `"tooltip-text"`；本设计推荐 `"tooltip"`，与 CR 一致。

#### 4.1.2 ControlImpl 存储

```cpp
// include/ControlBase.h（ControlImpl）
std::string m_tooltipText;
void setTooltip(const std::string& text) { m_tooltipText = text; }
const std::string& getTooltip() const { return m_tooltipText; }
bool hasTooltip() const { return !m_tooltipText.empty(); }
```

- 属性在 `ControlImpl::setStringProperty` / `getStringProperty` 增加分支：
  ```cpp
  if (strcmp(prop, PropertyNames::kTooltip) == 0) { setTooltip(value ? value : ""); return 1; }
  ...
  if (strcmp(prop, PropertyNames::kTooltip) == 0) { out = m_tooltipText.c_str(); return 1; }
  ```
- 存储放在基类，`recreate()`/主题重放/控件重建后仍保留；不需要各控件重复实现。
- 不改 `Control` 纯虚接口；绘制期通过 `dynamic_cast<ControlImpl*>` 或 `ControlImpl::beforeDraw` 内部访问。若需要从 `Control*` 查询，提供 `virtual bool hasTooltip() const` 到 `Control` 接口（推荐，避免频繁 dynamic_cast；由 `ControlImpl` 实现）。
- `tooltip` 不是主题键：`ThemeStyle::applyValue` 不映射；主题规则里若出现 `tooltip` 等价于设置实例属性，不建议使用。为避免主题重放覆盖声明式值，`ThemeRuntime::captureExplicitFromJson` 应把 JSON `tooltip` 记入 explicit，`replayExplicit` 时恢复；或在 `applyValue` 显式忽略该键（评审点）。

#### 4.1.3 JSON / schema

- `LayoutParser` 通用控件段（`src/LayoutParser.cpp:3418` 附近，`placeholder` 之后）增加：
  ```cpp
  if (j.contains(PropertyNames::kTooltip) && j[PropertyNames::kTooltip].is_string())
      ctrl->setStringProperty(PropertyNames::kTooltip, j[PropertyNames::kTooltip].get<string>().c_str());
  ```
- `docs/schema/declarative-ui.schema.json` 的 `$defs/common.properties` 增加：
  ```json
  "tooltip": {
    "type": "string",
    "x-default": "",
    "description": "CR20261129003：控件级显式悬停提示（纯文本）；非空优先于截断自动提示；子项/子控件更深命中优先"
  }
  ```
- 所有控件经 `allOf: [$defs/common]` 自动获得；`additionalProperties:false` 不冲突。
- `tools/validate_layout --strict` 必须通过。

#### 4.1.4 C ABI / Binding

- 沿用现有通用字符串通道，**不新增属性 ABI**：
  - C：`UICornerstone_SetString(instance, ctl, "tooltip", text)` / `UICornerstone_GetString(...)`；
  - Binding：`Control::SetString("tooltip", text)` / `Control::GetString("tooltip")`。
- Release 头文件同步：`PropertyNames.h` 常量数 771 → 772；`check_release_headers.py` 键集检查通过；`test_release_binding_probe` 增加 `tooltip` 读写编译/运行探针。
- 不新增 `kTooltip` 之外的结构/枚举。

### 4.2 候选登记与优先级

#### 4.2.1 登记点

在 `ControlImpl::beforeDraw()` 中统一登记显式候选：

```cpp
void ControlImpl::beforeDraw() {
    if (!getVisible()) return;
    if (m_context && m_context->tooltip && hasTooltip()) {
        // 绘制序：父先于子；子控件/内部 item 后登记 → 更深命中优先
        m_context->tooltip->addCandidate(this, "tooltip", m_tooltipText, getDrawRect());
    }
    m_frameDrawRect = getDrawRect();
    ...
}
```

- `addCandidate` 自身只在鼠标位于 rect 内时入帧（`src/Tooltip.cpp:82-89`），无需控件自己判断 hover。
- **属性范围（评审 5.2.1 定案：26 类可放置控件全量）**：
  | 分组 | 控件（布局 type） | 登记路径 |
  |---|---|---|
  | 基础 | label/button/check-box/edit-box/text-area/numeric-up-down | `ControlImpl::beforeDraw`（NumericUpDown 经 `EditBox::draw`） |
  | 选择/数值 | combo-box/slider/scroll-bar/progress-bar/color-picker | `beforeDraw`（ComboBox 经 `EditBox::draw`） |
  | 图形/媒体 | shape/image/animation/splitter | `beforeDraw` |
  | 容器 | panel/win-frame/tab-control/tree-view/list-view/status-bar | `beforeDraw` |
  | 浮层 | menu-bar/context-menu/dialog/popup/confirm-popup | 浮层经 `Panel::draw`；MenuBar/ContextMenu 见下 |
- **自定义绘制登记点（评审 5.2.4）**：
  - `MenuBar::draw()`（`src/Menu.cpp:1770+`）：开头显式 `registerTooltipCandidate()`（顺序：容器显式 → `menu:<i>` 条目）；
  - `ContextMenu::draw()`（`src/ContextMenu.cpp:95+`）：同上，顺序 occluder → 容器显式 → 子项；
  - `MenuPanel::draw()`（`src/Menu.cpp:1080+`）：由面板统一注册 `item:<i>` 候选（MenuItem 自身不持有索引），不暴露自身属性；MenuItem 内部不暴露（如需 MenuItem 级提示另起 CR）；
  - ComboBox/NumericUpDown 经 `EditBox::draw()` 已覆盖；Popup/Dialog/ConfirmPopup/ComboBoxListPanel 经 `Panel::draw()`。
- **不暴露属性的内部控件（评审 5.2.5）**：TooltipOverlay、DragGhost、HandleControl、ComboBoxListPanel、MenuPanel、MenuItem、Bench、Actor/Material/Luoti*。
- **登记顺序**：`Popup`/`MenuPanel`/`ContextMenu`/`ComboBoxListPanel` 会先 `addOccluder(getDrawRect())`；显式候选必须在这之后登记，否则自身 occluder 的 seq 更大，会把浮层自身的 Tooltip 压制掉。`ControlImpl::beforeDraw` 路径天然在 occluder 之后（Popup::draw 先 occluder 再 Panel::draw），自定义 draw 需遵守同一顺序。

#### 4.2.2 优先级模型

现有选择规则是“绘制序 seq 最大者胜”（`candidateAllowed`，`src/Tooltip.cpp:96-110`）。本 CR 沿用该模型，并补充两条抑制规则：

1. **同控件显式 > 自动**：自动截断登记点在登记前检查 `owner->hasTooltip()`；非空则跳过该控件的自动候选。
   - `Label::draw`（`src/Label.cpp:450` 附近）的 `"label"` 候选；
   - `ComboBox::draw`（`src/ComboBox.cpp:129` 附近）的 `"closed"` 候选。
   - 其它控件级自动候选若未来新增，同样遵守。
2. **内部 caption Label 归宿主（评审 5.2.2 全量）**：
   | 宿主 | 内部 Label | 位置 | 备注 |
   |---|---|---|---|
   | Button | `m_caption` | `Button.cpp:35` | |
   | CheckBox | `m_caption` | `CheckBox.cpp:123` | |
   | ColorPicker | `m_closedLabel` + 对话框 Label | `ColorPicker.cpp:187/394/443` | 评审补全 |
   | Slider | `m_valueLabel` | `Slider.cpp:72/367` | 评审补全 |
   | WinFrame | 标题栏 Label（父 TitleBar） | `WinFrame.cpp:69` | 归宿主 WinFrame |
   | ProgressBar | `m_textLabel`（非树内） | `ProgressBar.cpp:207` | **定论：归宿主**（创建处设置 `m_tooltipHost`；Label 不登记自动候选） |
   | ComboBox | 无内部 Label（直接绘制） | `ComboBox.cpp:129` | 由 `hasTooltip()` 抑制自动候选 |
   机制：上述创建处设置 `m_tooltipHost = this`（parser 不承担宿主语义）；`Label` 自动登记前若 `m_tooltipHost && m_tooltipHost->hasTooltip()` → 跳过自动候选。真实子控件仍按绘制序胜出。

内部 item 候选（TreeView 行、ListView 列头/单元格、ComboBox 下拉项、Tab、Status/Menu 项）**不**因容器有显式 tooltip 而跳过：它们更具体，后登记，自然胜出。

#### 4.2.3 结果矩阵

| 场景 | 结果 |
|---|---|
| Label 有显式 + 文本截断 | 显式 |
| Label 无显式 + 文本截断 | 自动完整文本 |
| Button 有显式 + caption 截断 | Button 显式（caption 归宿主） |
| Panel 有显式 + 空格区域 | Panel 显式 |
| Panel 有显式 + 子控件有显式 | 子控件显式（后绘制） |
| Panel 有显式 + 子控件仅自动截断 | 子控件自动（更深） |
| TreeView 有显式 + 行文本截断 | 行文本（item 候选后登记） |
| TreeView 有显式 + 行未截断 | TreeView 显式 |
| ListView 有显式 + 单元格截断 | 单元格文本 |
| 显式空串 | 等同未设置，回退自动 |
| 控件 disabled | 仍可显示（不拦截事件/焦点） |

### 4.3 Provider C ABI

#### 4.3.1 类型与函数

在 `include/UICornerstoneAPI.h`（Tooltip 小节，`UICornerstone_DismissTooltip` 附近）新增：

```c
/* CR20261129003：Tooltip 显示前 Provider。
   返回 -1 = 抑制本次显示；0 = 保持 defaultText；>0 = 替换文本长度（UTF-8 字节数，不含 NUL）。
   out 按 snprintf 语义写入；cap 不足时返回所需长度，引擎会用更大缓冲重试一次。
   out 写入空串（return > 0 且 out[0]=='\0'）视为抑制。
   defaultText/key 指针仅在回调期间有效；回调在 UI 线程、绘制决策期执行，必须只读，
   不得修改控件树/布局/主题，不得销毁控件。cb=NULL 解绑。 */
typedef int (*UITooltipProviderCallback)(void* userData, UIControlHandle control,
                                         const char* key, const char* defaultText,
                                         char* out, int cap);

UICORNERSTONE_API int UICornerstone_SetTooltipProvider(UIInstance instance,
    UITooltipProviderCallback cb, void* userData);
```

- 返回 1 = 设置/解绑成功；0 = 实例非法/销毁中。
- 每实例独立；子视口各自 provider，不继承 owner。
- 不新增 `GetTooltipProvider`（回调指针+userData 可由宿主自己保存；如需要再加）。
- 不新增逐控件注册。

#### 4.3.2 调用时机

```
endFrame():
  选候选 c
  if 本候选首次激活 && 已过 delay:
      effective = c.text
      if provider:
          r = provider(user, c.owner, c.key, c.text, buf, cap)
          if r < 0: 抑制（本候选不再调用）
          elif r == 0: effective = c.text
          else: effective = buf（空串→抑制）
      计算尺寸/换行（CR20261129002 的 padding 路径）
      显示
```

- **门控（评审 C2 + v2 复核）**：调用必须在**全部可见性门控之后**——实例 Tooltip 总开关 `m_enabled`（`SetTooltipEnabled`，**不是**控件 `getEnable()`；disabled 控件仍显示，见 §4.6）、`m_pointerDown == false`、候选未被 `m_dismissedKey` 抑制、hover delay 已到达、候选通过 occluder 检查；任一不满足不得调用 Provider。
- 只在“候选首次激活 + delay 到达”时调用一次；不每帧调用。
- 候选 key/rect 变化 → 重新激活 → 重新调用。
- 默认文本变化（同 key 但内容变化）→ 重新调用。
- 抑制后保持到候选变化/移出；不反复调用。
- `DismissTooltip` 后同一候选需离开再进入才重新调用（沿用 `m_dismissedKey`）。
- 调用发生在 overlay 尺寸计算/绘制之前，Provider 返回的文本参与换行/尺寸/翻转。
- **重入结论（评审 C2 定案）**：Provider 回调内调用 `SetTooltipProvider`/实例销毁类 API → 返回失败（不改状态）；调用 `DismissTooltip` → 允许但**延迟到回调返回后**生效（回调期仅记录 pending）。`SetTooltipProvider` 设置/解绑时同步 `hideOverlay()` 并清空 token/action/text，避免旧 Replace 文本残留。

#### 4.3.3 优先级

```
Suppress（-1/空替换） > Replace（>0） > 静态 tooltip > 自动截断默认文本
```

- Provider 收到的 `defaultText` 已经是“静态 tooltip 或自动截断文本”解析后的结果；
- Provider 选择 Keep 时使用该默认文本；
- Provider 选择 Replace 时完全替换（不再拼接默认文本，宿主可自行拼接）；
- 显式 tooltip 与自动截断的优先级在 Provider 之前已经确定（4.2）。

```mermaid
flowchart TD
    A["候选选中 + hover delay 到达"] --> B{"实例配置了 provider?"}
    B -->|否| C["effective = defaultText"]
    B -->|是| D["调用 provider（每候选首次激活一次）"]
    D -->|KeepDefault / 0| C
    D -->|Replace / >0| E["effective = 替换文本"]
    D -->|Suppress / -1 / 空替换| F["隐藏本次 Tooltip，保持到候选变化"]
    C --> G["padding / 换行 / 尺寸 / 边缘翻转（CR29002）"]
    E --> G
    G --> H["overlay 阶段 drawOverlay（CR29001）"]
```

#### 4.3.4 缓冲与 UTF-8

- 引擎首次使用 2048 字节栈缓冲调用；
- 若返回 `r >= cap`，按 `r+1` 分配并重试一次（Provider 必须可重入/无副作用；只在超长时发生）；
- 仍超长则按 UTF-8 码点边界截断，保证不产生半个多字节字符；
- `out` 必须以 NUL 结尾（cap>0 时）；引擎不信任未终止内容；
- `defaultText` 可能包含换行；替换文本同样支持 `\n`；
- 空替换（`r>0 && out[0]=='\0'`）按抑制处理。

#### 4.3.5 缓存与重入

`TooltipManager` 增加：

```cpp
UITooltipProviderCallback m_provider = nullptr;
void* m_providerUser = nullptr;
std::string m_providerToken;     // owner + key + rect + defaultText
std::string m_providerText;      // Replace 结果
int m_providerAction = 0;        // 0=未调用/Keep, 1=Replace, -1=Suppress
bool m_inProvider = false;
```

- `m_providerToken` 变化时清空 action/text 并重新调用；
- `m_inProvider` 防止 Provider 内重入造成状态竞争；**重入定案**：`SetTooltipProvider`/销毁类 API → 返回失败；`DismissTooltip` → 记 pending，**回调返回后立即应用且本帧不显示**（避免一帧闪烁）；
- Provider 内不得调用会修改控件树/布局/主题的 API；文档明确“只读查询”；
- 回调异常/崩溃由宿主负责（C ABI 无异常）。

#### 4.3.6 Binding 封装

`binding/include/UICornerstone.h` 增加（与 CR 建议一致）：

```cpp
struct TooltipContext {
    Control control;            // 候选所属控件/容器句柄代理
    std::string key;            // 稳定候选 key（见 4.4）
    std::string defaultText;    // 已解析的显式/自动默认文本
};
enum class TooltipResult { Keep, Replace, Suppress };
// Replace 使用 out（空串等价 Suppress）；Keep 保持 defaultText；Suppress 不显示
using TooltipProvider = std::function<TooltipResult(const TooltipContext& ctx, std::string& out)>;
bool SetTooltipProvider(TooltipProvider provider);   // 空 function 解绑；回调内调用返回 false
```

- Binding 侧持有一个 `shared_ptr<TooltipProvider>` 存于 `Impl`（生命周期与实例一致），C thunk 静态转发；
- `Control` 代理由 `ControlState{instance, handle, ownerImpl}` 构造，回调期有效；宿主若保存需自行校验 `IsValid()`；
- Binding：`Keep` 返回 0；`Replace` 文本经 `std::string& out` 由 thunk 写入 `out/cap`（空串等价 Suppress）；`Suppress` 返回 -1；
- C ABI 的 2048 首调/超长重试逻辑在 thunk 外层统一处理，Binding 回调只负责返回 `std::string`。

### 4.4 稳定候选 key

Provider 需要按控件/行/单元格分发。现有 key 多数已稳定，本 CR 统一并补强：

| 来源 | key | 说明 |
|---|---|---|
| 控件显式 `tooltip` | `tooltip` | `control` 句柄区分控件 |
| Label 自动截断 | `label` | 控件句柄区分 |
| ComboBox 闭合文本 | `closed` | |
| ComboBox 下拉项 | `item:<index>` | 索引；值重复时仍可区分 |
| TreeView 行 | `row:<node.id>` | 已稳定 |
| ListView 列头 | `header:<colIndex>` | 列顺序变化时变化 |
| ListView 单元格 | `cell:<rowIndex>:<colIndex>` | **C4 定案：v1 保持 rowIndex**（rowId 增强后续再做） |
| Tab 页签 | `tab:<index>` | |
| StatusBar 段 | `item:<item.id>`，空 id 回退 `item:<hoverIndex>` | C4：`StatusItem.id` 存在（`StatusBar.h:23`） |
| MenuBar 菜单 | `menu:<index>` | |
| MenuPanel/MenuItem | `item:<index>`（面板内唯一） | C4 定案：`MenuEntry` 无 id 字段（`Menu.h:372`），v1 不新增 itemId；**由 `MenuPanel::draw` 统一注册 `item:<i>`**（MenuItem 自身不持有索引）；跨面板由 `control` 句柄区分 |
| 其它内部 item | 沿用现有 key | 不破坏 CR20261127004 |

- key 只在“当前布局/当前数据”内稳定；插入/排序/删除会变化。Provider 应结合 `control` 句柄与 key 判断；
- key 字符串指针只在回调期有效，宿主需拷贝。

### 4.5 与既有能力的关系

- **实例配置**：`SetTooltipEnabled/Delay/MaxWidth` 继续生效；Provider 不改变延迟/尺寸/翻转。
- **主题**：仍用 `.tooltip` 类；显式/provider 文本不改变主题；CR20261129002 的 padding 修复同时覆盖。**C3 定案（推荐 a）**：`ThemeStyle::applyValue` 对 `tooltip` 键显式忽略（`return`），`tooltip` 只允许布局 JSON / 通用属性 / C ABI 通道；`captureExplicitFromJson` 相应不捕获该键，避免主题切换回放不一致。
- **遮挡**：Popup/Menu/Dialog/ComboBoxListPanel 仍登记 occluder；显式候选也受遮挡；浮层内 item 候选后登记可显示。
- **子视口**：每实例独立 Manager/Provider；owner 与子视口各自候选；最终绘制走 CR20261129001 的 overlay 阶段。
- **事件**：不新增事件；Provider 不是事件回调，不参与命中/焦点。
- **Dismiss**：点击/滚轮/键盘/失焦/移出仍立即隐藏；Provider 不阻止这些。

### 4.6 容器/叶子/disabled 语义

- **容器控件支持**：Panel/TreeView/ListView 等设置 `tooltip` 后，悬停容器空白区显示；子控件/内部 item 有更具体提示时后者胜出。
- **遮挡限制（评审 5.4-4）**：容器显式提示在全 rect 生效；普通兄弟控件重叠且无 occluder 时会“穿透”显示，与 CR20261129001 非目标一致。
- **叶子控件**：Button/Label/CheckBox 等直接显示。
- **disabled**：仍显示（用于解释禁用原因）；不改变事件/焦点。
- **不可见控件**：不绘制 → 不登记；无提示。
- **空串**：清除显式提示，回退自动。
- **内部 caption Label**：不作为独立用户目标；其自动提示归宿主（4.2.2）。
- **不参与布局**：`tooltip` 不改变 rect/尺寸/行高；不触发 layout/recreate。
- **不参与命中**：属性只影响绘制期候选；overlay 仍不拦截鼠标。

## 5. 风险与处理

| 风险 | 说明 | 处理 |
|---|---|---|
| 属性键与主题类同名 | `tooltip` 既是属性又是 `.tooltip` class | 命名空间不同；文档说明；必要时主题 apply 忽略该键 |
| 优先级歧义 | 父显式 vs 子自动/内部 item | 采用“绘制序最深优先 + 同控件显式压制自动”；结果矩阵 T1~T8 |
| 自定义 draw 漏登记 | MenuBar/ContextMenu/MenuPanel 不走 beforeDraw | 提供 `registerTooltipCandidate()` 并在这三处显式调用；测试覆盖 |
| 内部 caption 覆盖宿主 | Button 显式被 caption 自动覆盖 | `m_tooltipHost` 抑制；T3 |
| Provider 每帧调用 | 性能/业务查询抖动 | token 缓存 + 抑制缓存；T10 计数 |
| Provider 重入/改树 | 绘制期状态破坏 | `m_inProvider` 防重入；文档只读约束；T11 |
| 超长文本/UTF-8 | 截断半个字符 | 2048 首调 + 按需重试 + UTF-8 边界截断；T12 |
| key 不稳定 | 排序后 Provider 分发错 | ListView 用 rowId、Status 用 item id、MenuItem 用 itemId；文档说明 |
| Release 头文件不同步 | 新属性/Provider 未进 release | `PropertyNames.h` 772 常量、`check_release_headers.py`、Release binding probe |
| schema 漏字段 | 声明式 `tooltip` 被 strict 拒绝 | `$defs/common` 增加；`validate_layout --strict` |
| 与 29001/29002 交叉 | 绘制阶段/padding 改动影响尺寸 | 实施顺序 29002→29001→29003；回归 T13 |

## 6. 测试计划

新增 `test/test_cr_tooltip_property.cpp`（三后端），扩展 `test_cr_tooltip.cpp`。

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | Button/Label 设置 `tooltip`，短文本未截断 | 悬停显示自定义文本；无截断也显示 |
| T2 | Label 同时有显式 + 截断 | 显示显式文本；自动被抑制 |
| T3 | Button 显式 + caption 截断 | 显示 Button 显式；内部 caption 不覆盖 |
| T4 | 清空 `tooltip` | 回退自动截断提示 |
| T5 | Panel 显式 + 子控件显式 | 子控件文本（最深） |
| T6 | Panel 显式 + 子控件仅自动截断 | 子控件自动文本 |
| T7 | TreeView 容器显式 + 行截断/未截断 | 行截断→行文本；未截断→容器文本 |
| T8 | ListView 容器显式 + 单元格/列头截断 | 单元格/列头文本；key 正确 |
| T9 | Tab/Status/MenuBar/MenuItem 显式与 item 自动 | item 优先；MenuItem key 唯一 |
| T10 | Provider Keep/Replace/Suppress/空替换 | 四种结果正确；Suppress 后不反复调用 |
| T11 | Provider 调用次数/缓存 | 同候选只调一次；换候选/文本变化再调；Dismiss 后离开再进 |
| T12 | Provider 超长 UTF-8/多行 | 重试/边界截断正确；无乱码；换行/尺寸正确 |
| T13 | Popup/Menu 遮挡、边缘翻转、缩放/DPI、子视口 | 与 29001/29002 回归一致 |
| T14 | disabled/不可见/空串 | disabled 显示；不可见不显示；空串回退 |
| T15 | C ABI + Binding + JSON + GetString 读回 | 一致；schema strict PASS |
| T16 | 点击穿透/焦点 | Tooltip 不拦截；Provider 不改焦点 |
| T17 | 三后端 + 全量回归 | SDL3/SFML/raylib；`run_regression.sh` 无 FAILED；Release probe |
| T18 | 内部 caption 归宿主（ColorPicker/Slider/WinFrame） | 宿主显式 tooltip 不被内部 Label 截断候选覆盖 |
| T19 | Provider 门控 | 按下/已 dismiss/未到 delay 不调用；门控通过才调用；disabled 控件悬停仍调用（与 §4.6 一致） |
| T20 | Provider 重入 | 回调内 Set 返回失败；Dismiss 延迟生效；解绑清残留 |
| T21 | 主题 `tooltip` 键 | 主题规则出现该键被忽略；布局/属性通道正常 |
| T22 | MenuEntry/空 id key、cap==0 | `menu:<i>`/`item:<i>`；StatusBar 空 id 回退；cap==0 返回所需长度 |

- Debug 用 `UICornerstone_Debug_SetMousePosition` + delay=0；Provider 用计数器/返回文本断言；
- Release 验证 API 存在、属性读写、Provider 注册/解绑不崩溃；
- 既有 `test_cr_tooltip` 19 项、`test_cr_tooltip_viewport`、`test_overlay_viewport_cabi` 全过。

## 7. 文档、手册与交付计划

1. `docs/appendix/properties.html`：新增 `tooltip` 行（`kTooltip`，String，CR20261129003，默认空，显式优先/最深命中）。
2. `docs/appendix/declarative-syntax.html`：通用字段 `tooltip` 示例。
3. `docs/appendix/capi.html`：`SetTooltipProvider` 签名、返回值、时机、缓冲/UTF-8、只读约束；`SetString("tooltip")` 示例。
4. `docs/appendix/binding.html`：`Control::SetString("tooltip", ...)`、`UICornerstone::SetTooltipProvider` 封装。
5. `docs/controls/{button,label,checkbox,panel,treeview,listview,combobox,tabcontrol,statusbar,menu}.html`：补充“控件级提示文本”说明与截图。
6. `docs/theme.html`：说明 `tooltip` 是控件属性，不是主题键；`.tooltip` 仍只控制浮层样式。
7. 用户手册截图（实际引擎渲染，可复现）：
   - `docs/assets/controls/tooltip-explicit.png`（Button 自定义提示）；
   - `docs/assets/controls/tooltip-priority.png`（父显式 vs 行/单元格）；
   - `docs/assets/controls/tooltip-provider.png`（Provider Replace/Suppress 对比，可用两个状态截图）；
   - 布局/主题/Provider 示例存入 `testing_scripts/shot_layouts/cr29003_*` 或 `test/`，统一窗口/缩放。
8. **示例可运行性**：`test/test_cr_tooltip_property.cpp` 覆盖 JSON `tooltip`、C ABI `SetString("tooltip")`、Binding `Control::SetString`、`SetTooltipProvider` Keep/Replace/Suppress；手册中的 C/Binding 片段以该测试为编译基准，布局用 `validate_layout --strict` 校验。
9. `docs/schema/declarative-ui.schema.json` + `tools/validate_layout --strict`。
10. `design/API_Mapping_Table.md`：新增 `tooltip` 属性行、`SetTooltipProvider` 行。
11. `README.md`：能力/测试清单。
12. Release：`release/binding/include/{UICornerstoneAPI.h,PropertyNames.h}`、Binding 导出/动态解析（若维护）；`check_release_headers.py --submodule-root`、Release binding probe；三后端 Debug/Release、全量回归、DLL SHA256、`release/` → `subModules/UICornerstone`。
13. 设计器交付后：属性面板“提示文本”单行字段、Provider 接入与自测（设计器会话）。

## 8. 评审关注点

1. **属性名**：`tooltip` 与 `.tooltip` 主题类同名是否可接受？备选 `tooltip-text`。本设计推荐 `tooltip`。
2. **容器支持**：Panel/TreeView/ListView 等容器设置 `tooltip` 是否允许？本设计允许，子项/子控件更深命中优先；若要求仅叶子，需要额外白名单。
3. **disabled**：disabled 控件是否显示提示？本设计允许（解释禁用原因）。
4. **Provider 签名**：是否接受 `int(user, ctl, key, defaultText, out, cap)` 与 -1/0/>0 语义？是否需要鼠标坐标/候选类型额外参数？本设计 v1 不加，保持 CR 建议。
5. **Provider 调用次数**：同候选只调一次；文本变化/换候选再调；显示期间不刷新。是否满足业务？
6. **Provider 重入**：Provider 内调用 `DismissTooltip`/`SetTooltipProvider` 是返回失败还是延迟生效？本设计建议防重入并返回失败。
7. **key 稳定性**：ListView `cell:<rowId>:<col>`、Status `item:<id>`、MenuItem `item:<itemId>` 的调整是否接受（会改变 Provider 看到的 key，但不影响既有 Tooltip 行为）？
8. **内部 caption**：Button/CheckBox 内部 caption 的自动提示归宿主，是否接受？
9. **样式/截图范围**：三张截图是否足够；是否需要 Provider 的 C/Binding 两版示例？
10. **实施顺序**：建议 29002→29001→29003；29003 是否必须与 29001 同批交付（依赖最终绘制阶段）？

## 9. 评审意见处理（v2）

> 依据：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（设计器，2026-11-29）。结论：有条件通过（C1~C4）。

### 9.1 C1 控件清单（全量实施）

- 属性范围：评审 5.2.1 的 26 类可放置控件（见 4.2.1 表）；
- 内部 caption 归宿主：Button/CheckBox/ColorPicker/Slider/WinFrame/ProgressBar（见 4.2.2 表）；
- 自定义登记点：MenuBar/ContextMenu 显式登记；MenuPanel 仅 item 候选；ComboBox/NUD 经 EditBox；
- 删除原文“如不需要用户级 tooltip，可以只在基类覆盖”的开放式表述。

### 9.2 C2 Provider 门控与重入（定案）

- 调用门控：控件启用、`!m_pointerDown`、未被 `m_dismissedKey` 抑制、delay 到达、通过 occluder；
- 重入：`SetTooltipProvider`/销毁类 API 在回调内 → 返回失败；`DismissTooltip` → 记 pending，回调返回后立即应用且本帧不显示；
- 设置/解绑 Provider 时 `hideOverlay()` + 清空 token/action/text。

### 9.3 C3 主题 `tooltip` 键（定案：忽略）

- `ThemeStyle::applyValue` 对 `tooltip` 键显式忽略；`captureExplicitFromJson` 不捕获；`tooltip` 仅布局 JSON / 通用属性 / C ABI 通道。

### 9.4 C4 候选 key（定案）

- MenuEntry 无 id（`Menu.h:372`）：MenuBar 用 `menu:<index>`，MenuPanel/MenuItem 用 `item:<index>`（面板内唯一），v1 不新增 itemId；
- StatusBar `item:<id>`，空 id 回退索引；ListView 单元格保持 `cell:<rowIndex>:<col>`（rowId 增强后续）。

### 9.5 建议采纳

- `tooltip` 属性 vs `.tooltip` 主题类命名空间说明写入 PropertyNames 注释/schema 描述/手册；
- Provider `cap==0` 返回所需长度、`out` 强制 NUL、结构体预留版本位；
- 容器提示遮挡限制写入 4.6；
- `hasTooltip()` 虚函数采纳；
- 测试补充：内部 caption（ColorPicker/Slider）、Provider 门控/重入、主题 `tooltip` 键、MenuEntry key、空 id 回退、cap==0。

### 9.6 复核确认（v3 已确认）

- C4 的 v1 不新增 itemId 是否接受；
- Dismiss 延迟生效 vs 全部拒绝的最终口径（本稿采用“延迟生效”）。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-29 | 初版：确认方案 B；通用 `tooltip` 属性（ControlImpl/JSON/schema/通用 ABI/Binding/主题重放捕获）；绘制期候选与优先级（显式>自动、最深命中、内部 caption 归宿主）；实例级 Provider C ABI/Binding、Keep/Replace/Suppress、缓存/UTF-8/重入；稳定 key；测试 T1~T17；待评审 |
| v2 | 2026-11-29 | 回应评审 C1~C4：控件清单全量（26 类 + 内部 caption 表 + 自定义登记点 + 内部控件排除）；Provider 门控/重入定案；主题 `tooltip` 键忽略；MenuEntry/ListView/StatusBar key 定案；补 T18~T22；待复核 |
| v3 | 2026-11-29 | v2 复核通过后的口径修正：门控首项改为实例总开关 `m_enabled`（disabled 控件仍显示）；§4.3.5 重入残留改为定案；Dismiss pending 本帧不显示；`MenuPanel::draw` 统一注册 `item:<i>`；ProgressBar 定论归宿主；T19 补 disabled 断言 |
| v4 | 2026-11-29 | 实施：`kTooltip` 属性 + `ControlImpl` 存储/候选/抑制；内部 caption 归宿主（Button/CheckBox/ColorPicker/Slider/WinFrame/ProgressBar）；MenuBar/ContextMenu 自定义登记；MenuPanel 分配 `item:<i>`；Provider C ABI + Binding + 门控/重入/缓存；主题忽略 `tooltip`；JSON/schema/手册；测试 A1~A5/B1~B8/C1~C5/D1~D3 通过 |
