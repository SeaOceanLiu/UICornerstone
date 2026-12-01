# CR20261127003 设计：Button 空 caption 懒创建内嵌 caption-label

> 状态：**v2 已实施并交付（2026-11-27）· 引擎 closed；设计器接入待完成**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261127003（设计器 open / 引擎 closed）
> 类型：bug（运行期句柄与内嵌 Label 生命周期）
> 评审：`CornerstoneDesigner/Temp/CR20261127003_设计评审意见_2026-11-27.md`（设计通过，同意方案 B）
> 复现：`CornerstoneDesigner/Temp/slot_canvas_probe.csd` 第 2 行 Beta 的空 caption Button；同文件第 1 行 `cellCtl`（caption“编辑”）正常
> 边界：引擎实现已完成；设计器槽 ghost 回放/提示移除由设计器会话完成

## 1. 问题与根因

### 1.1 现象

- 空 caption 的 Button 没有内嵌 `caption-label`：
  ```c
  UIControlHandle btn = UICornerstone_CreateButton(inst, "", ...);
  void* cap = NULL;
  UICornerstone_GetPtr(inst, btn, "caption-label", &cap);   // 返回 0，cap == NULL
  ```
- 设计器属性面板“内嵌文本”组只能显示“文本为空：内嵌 Label 尚未创建 / 字体请用上方字体及阴影组”，无法配置内嵌 Label 的 `alignment`、`line-height`、`font`、`colors` 等。
- 已有非空 caption 的 Button（如 `cellCtl`）正常，因为 `setCaption` 在文本非空时创建了内部 Label。
- `LayoutParser` 的 `caption-label` JSON 分支可以通过 `setCaptionLabel` 建立 Label，但 C ABI/设计器运行期没有等价入口。
- 设计器打开/撤销重建走 C ABI 创建 + `GetPtr("caption-label")` 回放（`CanvasPane.cpp:9735` 的 `applyExtended`）；空 caption 时 `GetPtr` 返回 null，`caption-label` 配置（font/alignment/line-height 等）在重建后丢失。

### 1.2 源码证据

| 项 | 现状 | 依据 |
|---|---|---|
| caption 创建条件 | 仅当 `m_captionText.length() > 0` 才创建 Label | `src/Button.cpp:345-371`（`Button::setCaption`） |
| 清空 caption | 无条件 `removeControl(m_caption)` 并 `reset()`，即使新文本为空 | `src/Button.cpp:350-354` |
| 句柄查询 | `m_caption == nullptr` 时 `getPtrProperty("caption-label")` 返回 0 / null | `src/Button.cpp:465-474` |
| C++ 查询 | `getCaptionLabel()` 直接返回 `m_caption`，无懒创建 | `src/Button.cpp:391-393` |
| JSON 内嵌路径 | `caption-label` 对象分支用 `LabelBuilder` 建 Label 后 `setCaptionLabel` | `src/LayoutParser.cpp:1133-1213` |
| JSON 简单路径 | 无 `caption-label` 时调用 `setCaption`，空串同样不建 Label | `src/LayoutParser.cpp:1214-1230` |
| CheckBox 对照 | CheckBox 构造即 `createCaption()`，空 caption 也有内嵌 Label | `src/CheckBox.cpp:40`、`:117-152` |
| 属性/手册契约 | `caption-label` 被描述为“内部 caption Label 句柄”，但未说明空 caption 时不存在 | `docs/appendix/properties.html:97`、`:115`；`docs/controls/button.html:142-165` |

### 1.3 根因

Button 的 `caption` Label 生命周期被**错误地绑定到“文本非空”**：

1. `setCaption("")` 会销毁已有 Label，而不是只清空文本；
2. `getPtrProperty("caption-label")` 是纯查询，没有“确保存在”的路径；
3. 因此空 caption Button 既没有 Label，也无法通过现有 C ABI 创建。

由此还带来两个次生问题：

- **句柄不稳定**：非空 caption 每次变化都会销毁/重建 Label，设计器缓存的句柄会失效；直接通过句柄设置的 `alignment`/`font-size` 等也会在下次 `setCaption` 时丢失。
- **布局口径不一致**：自动 caption 创建时使用 `{0,0,rect.w,rect.h}`，而 `setCaptionLabel`/`setContentPadding`/`setRect` 使用 content-padding 内矩形；带 `content-padding` 的 Button 首次创建 caption 时文本位置与外层不一致。

## 2. 目标与非目标

### 2.1 目标

1. 空 caption Button 调用 `GetPtr("caption-label")` 返回有效句柄；重复调用返回同一句柄。
2. 通过句柄设置内嵌 Label 的 `alignment` / `font-size` / `line-height` / `colors` 等标准属性后可读回；随后设置 Button caption 文本，已设置的内嵌属性不丢失。
3. `setCaption("")` 只清空文本，不销毁已有 Label；再次设置文本复用同一 Label。
4. JSON `caption:""` + `caption-label:{...}` 可正常创建并往返；顶层 `caption` / `font` / `font-size` / `colors` 在内嵌未显式提供时回退到内嵌 Label；显式内嵌值仍优先（inner wins）。
5. 覆盖重建、主题、布局、命中、序列化读回；三后端行为一致。
6. 不新增 C ABI / C++ Binding / JSON 属性键 / schema 结构变更。

### 2.2 非目标

- 不要求“所有 Button 在构造时无条件创建 Label”（方案 A 作为评审备选，见 §3）。
- 不改变 CheckBox 的 `createCaption` 行为。
- 不新增 `SetPtr("caption-label", ...)` 注入任意 Label 的通道；运行期仍以 `GetPtr` + Label 标准属性为主，JSON 仍走 `setCaptionLabel`。
- 不新增引擎 JSON 导出器（引擎只解析/读回，持久化由设计器模型负责）。
- 不改变 `caption` 与 `caption-label.caption` 的既有优先级（`caption-label` 内嵌优先）。
- 不优化 Label 字体跨控件共享；懒创建已避免未使用 Button 的额外字体开销。
- **不新增/不改变 Button 顶层 `alignment` 语义**：设计器“槽控件通用对齐”组当前写宿主 `SetEnum("align")` 并持久化顶层 `alignment`，而 Button 属性链未处理 `align`、schema 也无该键（独立缺口）。本 CR 的 alignment 验收走 `caption-label` 句柄；若需顶层对齐对 Button 生效，请另开 CR 或在评审时明确纳入扩展（宿主 `m_captionAlignment` + parser/schema）。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | Button 构造即创建空 caption Label（CheckBox 同款） | 所有 API 永远非空；无 getter 副作用；状态最简单 | 每个 Button 多一个 Label 子控件与字体加载；ListView `cellControls`/纯图标按钮数量大时开销明显；空 Label 进入 children/hit 树，回归面大 | 备选 |
| B | **懒创建**：`GetPtr` / 非空 `setCaption` 首次确保 Label；已有 Label 复用 | 未使用的空 Button 零额外开销；回归面小；直接满足 CR；句柄一旦创建即稳定 | `GetPtr` 不再是纯查询（首次调用有创建副作用），需文档明确 | **推荐** |
| C | 新增 `UICornerstone_EnsureCaptionLabel` 专用 ABI | 语义显式，无 getter 副作用 | 新增 ABI/Binding/文档/设计器改动；CR 已允许 `GetPtr` 懒创建，收益不足 | 不采用 |

**决策：B。**

理由：

- 设计器属性面板本来就会对选中的 Button 调用 `GetPtr("caption-label")`；懒创建发生在该调用点，设计器无需新增 API。
- 避免为所有空 caption Button（尤其是 ListView 行内按钮、纯图标按钮）无条件创建 Label 和加载字体。
- 方案 A 与 B 可共享同一套 `ensureCaptionLabel()` / `captionRect()` / caption 复用实现；若评审最终选择 A，只需在构造函数追加一次 `ensureCaptionLabel()`，其余不变。

## 4. 详细设计

### 4.1 生命周期状态机

| 状态 | 触发 | 结果 |
|---|---|---|
| 无 Label，文本空 | 构造 / `setCaption("")` | 保持无 Label（不新增开销） |
| 无 Label，文本空 | `GetPtr("caption-label")` | `ensureCaptionLabel()` 创建空文本 Label；返回句柄 |
| 无 Label，文本非空 | `setCaption(text)` | 创建 Label 并设置文本；返回稳定句柄 |
| 有 Label | `setCaption(text)` / `setCaption("")` | 仅更新 Label 文本，**不销毁**；句柄与内嵌属性保持 |
| 有 Label | `setCaptionLabel(newLabel)` | 替换为调用方 Label（内嵌配置路径） |
| 有 Label | `setCaptionLabel(nullptr)` | 显式移除 Label；下次 `GetPtr` 或非空 `setCaption` 重新懒创建 |
| 有 Label | `setRect` / `setContentPadding` | 同步 Label 到 content-padding 内矩形 |

`getCaptionLabel()` 保持无副作用查询：未创建时返回 null；需要“确保存在”的运行期入口为 `GetPtr("caption-label")` / `setCaption` / `setCaptionLabel`。

### 4.2 Button 内部改造

`include/Button.h` 增加私有辅助：

```cpp
void ensureCaptionLabel(void);   // 懒创建内部 caption Label（幂等）
SRect captionRect(void) const;   // content-padding 内的 caption 矩形
```

`src/Button.cpp`：

```cpp
SRect Button::captionRect(void) const {
    return SRect{m_contentPadding.left, m_contentPadding.top,
                 m_rect.width - m_contentPadding.left - m_contentPadding.right,
                 m_rect.height - m_contentPadding.top - m_contentPadding.bottom};
}

void Button::ensureCaptionLabel(void) {
    if (m_caption != nullptr) return;

    m_caption = LabelBuilder(this, captionRect())
                    .setFont(m_fontName)                       // 不再硬编码 HarmonyOS
                    .setAlignmentMode(AlignmentMode::AM_CENTER)
                    .setFontSize((int)m_captionSize)
                    .setCaption(m_captionText)
                    .setTextStateColor(m_textColor)
                    .setTextShadowStateColor(m_textShadowColor)
                    .setShadow(m_enableTextShadow)
                    .setShadowOffset(m_shadowOffset)
                    .build();
    if (m_caption == nullptr) return;

    m_caption->setThemeEligible(false);
    m_caption->setTransparent(true);
    addControl(m_caption);
    m_caption->setState(getState());   // 创建时同步当前状态
}
```

`setCaption` 改为“复用优先，空文本不销毁”：

```cpp
void Button::setCaption(string caption) {
    if (m_caption != nullptr) {
        if (caption == m_caption->getCaption()) { m_captionText = caption; return; }
        m_captionText = caption;
        m_caption->setCaption(caption);   // 复用：保留 font/alignment/line-height/colors
        return;
    }
    m_captionText = caption;
    if (!caption.empty()) ensureCaptionLabel();   // 空串不创建；非空首次创建
}
```

`setCaptionLabel` 保持替换语义，并统一矩形；`nullptr` 为显式移除：

```cpp
void Button::setCaptionLabel(shared_ptr<Label> label) {
    if (m_caption != nullptr) {
        m_captionText = m_caption->getCaption();   // 保留最后文本，供 nullptr 后懒创建
        removeControl(m_caption);
        m_caption.reset();
    }
    m_caption = label;
    if (m_caption != nullptr) {
        m_caption->setParent(this);
        m_caption->setRect(captionRect());
        m_captionText = m_caption->getCaption();
        addControl(m_caption);
        m_caption->setState(getState());
        m_caption->setShadow(m_enableTextShadow);
        m_caption->setShadowOffset(m_shadowOffset);
    }
}
```

`getPtrProperty` 增加确保路径：

```cpp
if (strcmp(prop, PropertyNames::kCaptionLabel) == 0) {
    if (m_caption == nullptr) ensureCaptionLabel();
    out = m_caption ? static_cast<Control*>(m_caption.get()) : nullptr;
    return m_caption ? 1 : 0;
}
```

读回口径：

```cpp
string Button::getCaption(void) const {
    return m_caption ? m_caption->getCaption() : m_captionText;   // 句柄直写 caption 后不读旧缓存
}
```

`getStringProperty("caption")` 先同步 `m_captionText = getCaption()` 再返回 `c_str()`，避免返回临时字符串指针。

布局同步统一改为 `captionRect()`：

- `setRect`：更新 Label 矩形；
- `setContentPadding`：更新 Label 矩形；
- `setCaptionLabel`：新 Label 矩形；
- `ensureCaptionLabel`：首次创建矩形。

`getCaptionRect()` 对空文本返回零矩形，保持“无可见 caption”时的既有查询语义：

```cpp
SRect Button::getCaptionRect(void) const {
    if (m_caption == nullptr || m_caption->getCaption().empty()) return SRect(0, 0, 0, 0);
    return m_caption->getHotRect();
}
```

### 4.3 LayoutParser 路径

- `caption-label` 对象分支：`LabelBuilder` + `setCaptionLabel` 创建完整 Label；空 `caption` 也有效。
- **caption 回退**：`caption-label` **未提供** `caption` 键时，沿用顶层 `caption`（与 CheckBox 现有行为一致）；`caption-label` 显式提供 `caption`（含空串）时仍 inner wins。修复当前“顶层 caption 被静默丢弃”的潜在往返问题：

  ```cpp
  // parseButton 的 caption-label 分支内
  if (cl.contains(PropertyNames::kCaption) && cl[PropertyNames::kCaption].is_string())
      builder.setCaption(cl[PropertyNames::kCaption].get<string>());
  else if (j.contains(PropertyNames::kCaption) && j[PropertyNames::kCaption].is_string())
      builder.setCaption(j[PropertyNames::kCaption].get<string>());
  ```
- 简单路径：不修改。`caption` 非空 → `setCaption` 创建；`caption` 为空 → 不创建，等待设计器 `GetPtr` 懒创建。
- JSON 往返：设计器导出 `caption-label` 对象（含空 caption）后，重新加载会走 `setCaptionLabel`，Label 与字段均恢复。

#### 4.3.1 宿主字段转发补齐（建议同批）

现状：`parseCommonProperties` 在 caption-label 分支之前把顶层 `font` / `font-size` / `colors` 应用到 Button；此时 Label 尚不存在。caption-label 分支的 `LabelBuilder` 只以**主题**字体/字号为初值，`setCaptionLabel` 也只应用宿主 shadow，不复制宿主字体/字号/文本色。因此：

```json
{ "type":"button", "caption":"", "font-size":22,
  "colors": { "text":"#FF0000FF" },
  "caption-label": { "alignment":"top-left" } }
```

重新加载后内嵌 Label 仍是主题字号/默认文本色，顶层 `font-size`/`colors` 被静默丢弃；这与设计器运行期 ABI 路径（宿主 setter 已更新/懒创建快照）及 CheckBox 行为不一致，也会让“font-size 读回/JSON 往返”验收出现假阴性。

建议在 `LabelBuilder` 的**主题初值之后、`caption-label` 字段之前**注入宿主值，保证内嵌显式字段随后覆盖：

```cpp
// builder.setFont(主题字体); builder.setFontSize(主题字号); 之后：
if (顶层 font.name 显式) {
    const char* hostFont = nullptr;
    if (btn->getEnumProperty(PropertyNames::kFont, hostFont) && hostFont)
        builder.setFont(FontNameFromString(hostFont));
}
if (顶层 font.size 或 font-size 显式)
    builder.setFontSize((int)btn->getCaptionSize());
// 文本色始终跟随宿主（主题/JSON 已合并）
builder.setTextStateColor(btn->getTextStateColor());
builder.setTextShadowStateColor(btn->getTextShadowStateColor());
// 之后仍按现有顺序应用 cl.caption / cl.font / cl.alignment / cl.shadow...
// cl.colors 在 setCaptionLabel 之后应用，均可覆盖宿主值（inner wins）
```

- **仅限 parser 的 caption-label 分支**：`setCaptionLabel` 本身仍不覆盖调用方 Label 的字体/颜色，保持“替换自定义 Label”的既有语义。
- 仅对**顶层显式**字体名/字号注入；未显式时保留 builder 的主题初值，避免把默认 16/HarmonyOS 强加给主题按钮。
- 宿主 shadow 已由 `setCaptionLabel` 应用；`cl.shadow` 随后覆盖（现有顺序）。
- `cl.font` / `cl.colors` 在 builder/后续步骤中应用，显式内嵌值仍 inner wins。
- 顶层 `alignment` 的缺口不在本节范围（见 §2.2、§7）。



### 4.4 主题、状态、文本色与阴影

- 自动创建的 Label 继续 `setThemeEligible(false)`（与现有 `setCaption` 一致），不参与主题选择器，避免主题直接覆盖内嵌配置；通过 `setCaptionLabel` 注入的 Label 保持既有 theme-eligible 状态，本 CR 不改变，避免扩大主题回归面。
- 懒创建时从宿主当前字段快照：`m_fontName`、`m_captionSize`、`m_textColor`、`m_textShadowColor`、`m_enableTextShadow`、`m_shadowOffset`、`getState()`。
- Label 已存在时，既有转发路径继续生效：
  - `setState` → Label 状态；
  - `setTextStateColor` / 单态色 / 阴影色 → Label；
  - `setTextShadowEnable` / `setShadowOffsetX/Y` → Label；
  - `setFont` / `setCaptionSize` → Label。
- 主题在 Label 创建前改变宿主字段 → 懒创建使用新值；主题在创建后改变 → 既有 setter 同步 Label。

### 4.5 布局与命中

- 统一使用 `captionRect()` 后，带 `content-padding` 的 Button 首次创建 caption 也位于内容区，与 `setCaptionLabel` / `setRect` / `setContentPadding` 一致。
- 空文本 Label 的 `hotRect.width == 0`，且 Button 自身在命中矩形内先消费事件；空 Label 不改变 Button 的 hover/pressed/click 语义。
- `getCaptionRect()` 空文本返回零矩形，避免设计器把空 Label 当作可见 caption 热区。
- Label 创建后，`setRect`/`setContentPadding` 继续同步，缩放/布局变化不丢失。

### 4.6 序列化与读回

- 引擎不负责导出布局；设计器通过以下读回构建持久化模型：
  - `GetString(btn, "caption")` → 当前文本；
  - `GetPtr(btn, "caption-label")` → Label 句柄；
  - Label 标准属性 `GetEnum("align")`、`GetInt("font-size")`、`GetInt("line-height")`、`GetColor("text")` 等。
- `getCaption()` / `getStringProperty("caption")` 读取 Label 实时文本，避免通过句柄直写 `caption` 后 Button 缓存滞后。
- `setCaption` 复用 Label 后，设计器缓存的句柄在文本修改前后保持同一地址，避免“改一次文本，句柄失效”。

### 4.7 兼容性与风险

| 变更 | 影响 | 处理 |
|---|---|---|
| `setCaption` 不再销毁/重建 Label | 句柄稳定；句柄直设的 font/alignment/line-height/colors 在文本变化后保留 | 目标行为；测试 T2/T3/T11 |
| `setCaption("")` 保留 Label | 空文本 Button 仍可通过句柄配置 | 目标行为；测试 T3 |
| `GetPtr` 首次调用创建 Label | 只读查询出现一次性副作用；`children` 数量变化 | 文档明确；测试 T1/T9 |
| 自动 caption 首次创建改用 content-padding 内矩形 | 带 `content-padding` 的 Button 文本位置可能从“外框”变为“内容区” | 视为布局一致性修复；回归截图 `button-overview.png`；测试 T8 |
| 自动 caption 使用 `m_fontName` | `setFont` 在 `setCaption` 之前调用时字体不再被重置为 HarmonyOS | 视为修复；测试 T2/T7 |
| `caption-label` 缺省 `caption` 时沿用顶层 `caption` | 修复顶层文本被静默丢弃；显式内嵌 `caption`（含空串）仍 inner wins | 与 CheckBox 行为对齐；测试 T4b |
| parser 构建的 caption-label 转发宿主 font/size/colors | 顶层 `font`/`font-size`/`colors` 在存在 `caption-label` 时不再丢失；未写内嵌 colors/font 的既有布局外观可能改变 | 视为 `hostForwarded` 契约修复；与运行期 ABI/CheckBox 对齐；测试 T4c + 截图回归 |
| `getCaption()` 读取 Label 实时文本 | 句柄直写 Label caption 后 Button 读回同步 | 目标行为；测试 T11 |
| `getCaptionLabel()` 仍可能为 null | C++ 查询路径不触发创建；C ABI `GetPtr` 才是确保入口 | 文档明确；测试 T1/T12 |

主要风险：

1. **GetPtr 副作用**：宿主可能在“只读检查”中调用 `GetPtr`，从而创建 Label。这是 CR 允许的方案；文档标注“首次调用会懒创建”，并约定在 UI 线程、非渲染遍历中调用。
2. **空 Label 可见性/命中**：空文本 Label `hotRect.width == 0`，且 Button 先消费事件；测试 T9 覆盖点击。
3. **字体加载开销**：只有被 `GetPtr`/非空 caption 触达的 Button 才创建 Label；未触达的空 Button 零开销。
4. **JSON 优先级**：不改变 `caption-label` 内嵌优先；若设计器同时导出顶层 `caption` 与内嵌 `caption`，仍由内嵌值生效（既有契约）。
5. **主题适用性差异（既有）**：自动创建 Label 为 `themeEligible=false`，`setCaptionLabel` 注入的 Label 未被强制关闭；本 CR 不统一该差异，T13 回归确认既有行为不变。

## 5. 测试计划

新增 `test/test_cr_button_empty_caption.cpp`（三后端），并在 `test/CMakeLists.txt` 注册。

| 编号 | 层级 | 用例 | 验收点 |
|---|---|---|---|
| T1 | C ABI | `CreateButton(inst, "", ...)` → `GetPtr("caption-label")` 两次 | 返回 1 且句柄非空；两次同一地址；Label 类型 |
| T1b | JSON/ListView | 复刻 `slot_canvas_probe.csd`：ListView 两行，第 2 行 `cellControls` 放空 caption Button（`layout:"leading"`，带 alignment/colors/events）；`ListViewGetCellControl(1,1)` → `GetPtr` | 与设计器复现同构；空 caption cell Button 句柄有效 |
| T2 | C ABI | `GetPtr` 后 `SetEnum(cap,"align","top-left")`、`SetInt(cap,"font-size",22)`、`SetInt(cap,"line-height",30)`、`SetColor(cap,"text",red)`；读回；再 `SetString(btn,"caption","Hello")` | 设置可读回；设置文本后句柄不变、属性保持、文本“Hello” |
| T3 | C ABI | 非空 caption → `SetString(btn,"caption","")` | Label 仍存在且同一句柄；文本为空；font/align 保持；`GetString(btn,"caption")==""` |
| T4 | JSON | `{"caption":"","caption-label":{"caption":"","alignment":"top-left","font":{"size":20},"line-height":24}}` | 解析后 Label 存在；字段读回一致；空 caption 不丢失 |
| T4b | JSON | `{"caption":"Host","caption-label":{"alignment":"top-left","font":{"size":20}}}`（内嵌未写 caption）；另一变体内嵌显式 `caption:""` | 缺省时 Label 文本“Host”且保留对齐/字号；显式空串时文本为空（inner wins） |
| T4c | JSON | 顶层 `font-size:22`、`colors.text:#FF0000FF`，`caption-label:{"alignment":"top-left"}`（内嵌未写 font/colors）；另一变体内嵌 `font.size:18`/`colors.text:#00FF00FF` | 缺省时 Label 字号 22、文本色红；内嵌显式时 18/绿（inner wins） |
| T5 | JSON | `{"caption":"X"}`（无 `caption-label`） | 既有行为：Label 存在、文本 X；`GetPtr` 同一句柄 |
| T6 | 两阶段/重建 | `parseLayout` 未挂树 → `BENCH->addControl` 触发 context/recreate → `setRect` | Label 存在；font/align/line-height 保持；矩形随 rect/padding 更新 |
| T7 | 主题 | 空 caption Button：先主题/`SetInt("font-size",20)`/`SetColor("text",...)`/`SetFloat("shadow-offset-x",...)`，再 `GetPtr` | Label 快照宿主当前值；主题再次变更后 Label 同步 |
| T8 | 布局/缩放 | rect 200×40、content-padding 10/5/10/5 → `GetPtr`；再 `setRect`/`setContentPadding`；`setScaleX/Y` | Label rect = 内容区；空文本 `getCaptionRect`=零矩形；设文本后热区非零；Label 复合缩放跟随 Button |
| T9 | 命中 | 空 caption + `GetPtr`；注入 MouseDown/Up 到按钮矩形；绑定 click 回调 | 回调触发一次；hover/pressed 状态正常；空 Label 不拦截 |
| T10 | 序列化 | 从 T4 控件读回字段 → 组装等价 JSON → 再加载 | 文本/对齐/字号/行高/颜色一致；句柄有效 |
| T11 | 直控 | `GetPtr` → `cap->setCaption("direct")` → `btn->getCaption()` / `GetString("caption")`；再 `setCaption("")` | Button 读回“direct”；清空后 Label 保留 |
| T12 | C++ API | `getCaptionLabel()` 未创建时为 null；`getPtrProperty` 后非空；`setCaptionLabel(nullptr)` 后再次 `getPtrProperty` | 懒创建幂等；null 为显式移除，随后可再确保 |
| T13 | 回归 | `test_colorfixes`、`test_cr_embedded_label`、`test_button`、`test_layout` | 既有非空 caption/caption-label 行为不变 |
| T14 | C++ Binding | `ui->CreateButton("",...)` → `GetPtr("caption-label")` → `FromHandle` → `SetInt("font-size",18)`/`SetEnum("align","center")` → 读回 | Binding 与 C ABI 一致 |
| T15 | 全量 | 三后端本测试 + `run_regression.sh`；`validate_layout --strict` | 三后端通过；无 FAILED；strict PASS |
| T16 | 幂等 | 空 caption → `GetPtr` → `setCaption("")` → 再 `GetPtr` | 同一句柄、Label 未销毁（已覆盖） |
| T17 | 生命周期 | `setCaptionLabel(nullptr)` 后再 `GetPtr`；直写 Label caption 后 Button 读回 | 重建使用保留文本；读回一致（已覆盖） |
| T18 | 宿主转发 | 顶层 font 名/字号 + `caption-label` 无 font；内嵌显式覆盖 | 与 T4c 合并（已覆盖） |
| T19 | 空热区 | `getCaptionRect` 零，但 Button 矩形 hover/click 正常 | 与 T9 合并（已覆盖） |
| T20 | 设计器槽往返 | ListView cellControl 空 caption 槽设置 caption-label → 结束编辑/撤销/重开 | 设计器侧自测（待设计器接入） |
| T21 | Binding | `GetPtr` → `FromHandle` 设属性；`setCaption("")` 不销毁；再次 GetPtr 同句柄 | Binding 与 C ABI 共用 `fnGetPtr`；C ABI 路径已覆盖 |

**CR 验收映射**：

- “空 caption Button → GetPtr 有效”：T1；
- “设置 alignment/font-size 后读回”：T2/T4c；
- “再设 caption 文本显示正确”：T2/T3/T11；
- “setCaption('') 不清除已有 Label”：T3/T11；
- “JSON caption-label + 空 caption 往返”：T4/T4b/T4c/T10；
- “重建/主题/布局/命中/序列化”：T6/T7/T8/T9/T10；
- “三后端”：T15。

## 6. 文档与交付计划

实施并通过评审后同步：

1. `docs/controls/button.html`
   - “内部 caption Label 的直控（caption-label）”补充：空 caption 时首次 `GetPtr` 懒创建；`setCaption("")` 不销毁；句柄在文本变化后保持；句柄直设属性在文本变化后保留；空文本 `getCaptionRect()` 为零矩形。
   - 更新 `setCaption` 方法说明为“复用内部 Label（不重建）”。
2. `docs/appendix/properties.html`
   - `caption-label` 行注明“空 caption 时首次 `GetPtr` 懒创建”；Ptr 行去掉“必然存在”的隐含表述。
3. `docs/appendix/declarative-syntax.html`
   - `caption-label` 说明补充“允许空 caption；对象存在即创建 Label；`setCaption` 复用；内嵌未写 `caption` 时沿用顶层 `caption`；顶层 `font`/`font-size`/`colors` 会转发到内嵌 Label；显式内嵌值仍 inner wins”。
4. `design/Button_Design.md`
   - §5.4.1/§5.4.2 的伪代码与生命周期更新为懒创建 + 复用；补 `captionRect()` / `getCaptionRect()` 空文本语义。
5. `design/API_Mapping_Table.md`
   - `setCaptionLabel | caption-label` 行补“运行期 GetPtr 懒创建；空 caption 有效”。
6. `docs/schema/declarative-ui.schema.json`
   - 无结构变更；仅将 `button.caption-label.description` 补“允许空 caption，运行期 GetPtr 懒创建”。改后执行 `validate_layout --strict`。
7. `docs/assets/controls/button-overview.png`
   - 若 content-padding 首次布局修复造成可见差异，刷新截图（使用现有主题/示例布局，保持四态与 padding 对比口径）。
8. **README.md**：无新增控件/属性键，检查控件清单无需变更；如有“caption-label 仅非空 caption 可用”的表述则同步。
9. 交付：Debug/Release 构建、三后端回归、`validate_layout --strict`、Release DLL SHA256 记录，并按既定通道同步 `release/` → `subModules/UICornerstone`（仅引擎仓库写操作）。
10. 设计器侧：引擎交付后由设计器会话移除空 caption 临时提示、恢复正常内嵌组；本设计不修改设计器仓库。

## 7. 评审关注点

1. **方案选择**：推荐 B（懒创建）。若设计器/用户更希望“任何空 caption Button 的 `getCaptionLabel()` 也永远非空”，则选 A；实现可复用本设计，仅构造函数追加 `ensureCaptionLabel()`，但需接受每个 Button 的 Label/字体开销。
2. **GetPtr 副作用**：`GetPtr("caption-label")` 首次调用会创建 Label；是否接受并在手册中明确？
3. **content-padding 布局修复**：自动 caption 首次创建改用内容区矩形，可能让带 padding 的既有按钮文本位置发生可见变化；是否纳入本 CR 一并修复？
4. **`setCaption("")` 语义**：只清空文本、不删除 Label；未创建过的空 Button 仍保持无 Label（等待 GetPtr）。
5. **`getCaptionRect()` 空文本返回零矩形**：是否与设计器选择框/热区预期一致？
6. **`setCaptionLabel(nullptr)`**：定义为显式移除，随后 `GetPtr` 可再懒创建；是否需要额外的“永久禁用自动创建”开关（本设计不提供）。
7. **顶层 `alignment` 缺口**：设计器通用“文本对齐”组对 Button 写宿主 `align`/顶层 `alignment`，当前引擎未解析；本 CR 不覆盖。若设计器期望该组同时驱动 caption 对齐，需确认是否纳入本 CR（会增加 `m_captionAlignment` 宿主字段、parser/schema/文档改动）。
8. **parser 宿主转发是否同批**：推荐同批补齐 `font`/`font-size`/`colors` 到 parser 构建的 caption-label（§4.3.1），否则顶层字号/文本色在存在 `caption-label` 时仍会丢失；若评审要求最小改动，可将 T4c 拆到后续 CR，但本 CR 的“font-size JSON 往返”验收需相应调整。

## 8. 实施与验证

### 8.1 实施内容

| 文件 | 变更 |
|---|---|
| `include/Button.h` | 新增 `ensureCaptionLabel()` / `captionRect()` 私有辅助 |
| `src/Button.cpp` | `GetPtr("caption-label")` 懒创建；`setCaption` 复用 Label，空串只清文本；`setCaptionLabel(nullptr)` 显式移除并保留最后文本；`getCaption()`/`getStringProperty("caption")` 读实时文本；`captionRect()` 统一创建/setRect/content-padding；`getCaptionRect()` 空文本零矩形 |
| `src/LayoutParser.cpp` | `caption-label` 分支：未写 caption 回退顶层 caption；顶层显式 font 名/字号 + 宿主文本色注入；显式内嵌值仍 inner wins |
| `test/test_cr_button_empty_caption.cpp` | 新增 CR 测试（T1/T1b/T2/T3/T4/T4b/T4c/T5/T6/T7/T8/T9/T10/T11/T12/T16/T17） |
| `docs/*`、`design/Button_Design.md`、`design/API_Mapping_Table.md`、schema | 懒创建/复用、空 caption、JSON 回退/宿主转发、GetPtr 副作用说明 |

### 8.2 评审意见落实

- 方案 B：已实施；未改为构造即创建。
- `GetPtr` 副作用：C ABI/Binding 文档与头注释已明确；审计引擎内部无渲染/主题/属性批量遍历调用 `getPtrProperty("caption-label")`（仅 Button/CheckBox 实现与通用 C ABI 入口）。
- content-padding 首次布局：已统一 `captionRect()`；T8 覆盖；`Temp/layout_probe_clean/button.json` 视觉探针显示 centered+caption 的宽 padding 按钮无文本位移（居中 + 对称 padding），既有 `button-overview.png` 无需刷新。
- 空文本 `getCaptionRect()`：返回零矩形；T8/T9 覆盖。
- 顶层 `alignment`：未纳入；文档明确另立 CR。
- 补充测试：T16 幂等、T17 nullptr 后重建、T4c 宿主转发、T9 空热区、C ABI/Binding 共用路径；T20 槽往返为设计器侧自测。

### 8.3 验证结果

- **三后端**（SDL3/SFML/raylib）：`test_cr_button_empty_caption` 各 **86/86**。
- **SDL3 关键回归**：`test_colorfixes`、`test_cr_embedded_label` 53/53、`test_button`、`test_layout`、`test_cr_slot_controls` 79/79、`test_layout_advanced` 全部通过。
- **SDL3 全量回归**：`run_regression.sh` 无 FAILED。
- **Schema**：`validate_layout --strict` `errors=0 warns=0 (strict) -> PASS`。
- **Release**：SDL3 `UICornerstone.dll` SHA256 `d43cd357627245600935d0a3e44015655ba57876654e014bd48b368d9de5f55d`；Release 新测试 86/86。
- **交付**：`release/` 已同步 DLL/docs/binding/tools，并 /MIR 至 `CornerstoneDesigner/subModules/UICornerstone`。

### 8.4 设计器侧待办（不阻塞引擎）

- `applySlotGhostProps` 回放 Button/CheckBox 的 `caption-label` 嵌套字段（font/alignment/line-height/colors）。
- 增加空 caption 槽 Button（普通/ListView cellControl/Tree leading）的创建/重建/撤销/重开往返自测。
- 验证 `getCaptionRect()` 零矩形不被选择框/命中选择当作可点击热区。
- 完成上述后移除“空 caption 提示”临时降级，并将设计器项置 closed。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-27 | 初版：根因分析；方案 A/B/C 比较，推荐 B（GetPtr 懒创建 + Label 复用）；统一 captionRect；测试 T1~T15；文档/交付计划 |
| v2 | 2026-11-27 | 设计评审通过并实施：方案 B、parser 宿主 caption/font/font-size/colors 回退转发、T16/T17/T4c/T9、三后端 86/86、SDL3 全量/strict PASS、Release 交付 |
