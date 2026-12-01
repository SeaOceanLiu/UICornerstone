# CR20261129002 设计：Tooltip 主题 padding 与尺寸计算一致

> 状态：**v4 定稿：已通过复核并实施（2026-11-29）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261129002（设计器 open / 引擎 open）
> 类型：bug（主题属性与布局计算不一致）
> 关联：CR20261127004（Tooltip 浮层/尺寸/翻转基础）、CR20261129001（最终绘制阶段，不影响尺寸公式）、CR20261129003（显式 tooltip/provider，复用同一尺寸路径）
> 边界：本文档只做引擎设计；设计器侧在引擎结论明确前不设置 `.tooltip { padding }`。评审通过并收到实施指示后才改源码。

## 1. 问题与根因

### 1.1 现状

`TooltipManager::showOverlay` 目前用编译期常量计算文本区与盒子：

```cpp
// src/Tooltip.cpp:220-255（行号为当前实现）
const float maxTextW = std::max(40.0f, m_maxWidth - 2.0f * ConstDef::TOOLTIP_PADDING_X);
vector<string> lines = wrapTextLines(c.text, maxTextW, measure);
...
const float boxW = std::min(m_maxWidth, std::max(80.0f, textW + 2.0f * ConstDef::TOOLTIP_PADDING_X));
const float boxH = blockH + 2.0f * ConstDef::TOOLTIP_PADDING_Y;
```

而 `TooltipOverlay` 构造时：

```cpp
// src/Tooltip.cpp:11-40
setMargin(Margin{ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y,
                 ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y});
setThemeClasses({PropertyNames::kTooltipThemeClass});
setThemeCategory(PropertyNames::kThemeCatTooltip);
```

主题 `.tooltip { padding: ... }` 经 `ThemeRuntime::applyValue` 映射为 **`content-padding`**：

```cpp
// src/ThemeStyle.cpp:633-710
if (key == "padding" || key == PropertyNames::kContentPadding)
    key = PropertyNames::kContentPadding;
...
ctl->setFloatProperty(PropertyNames::kContentPadding, ...);
```

Label 的文本内容区由 `getMarginedRect()` 决定，同时扣除 **margin + content-padding**：

```cpp
// src/ControlBase.cpp:765-774
SRect ControlImpl::getMarginedRect(void) {
    Margin margin = getMargin();
    return {
        margin.left + m_contentPadding.left,
        margin.top + m_contentPadding.top,
        rect.width - margin.left - margin.right - m_contentPadding.left - m_contentPadding.right,
        rect.height - margin.top - margin.bottom - m_contentPadding.top - m_contentPadding.bottom
    };
}
```

### 1.2 根因

- 盒子尺寸/换行宽度只按 `ConstDef::TOOLTIP_PADDING_X/Y`（8/6）计算；
- 实际文本区还受主题 `padding` 映射出的 `content-padding` 影响；
- 当主题 padding 与 8/6 不一致时：
  - padding 偏大 → 文本区比盒子计算的小，文字可能被裁/贴边；
  - padding 为 0 → 实际文本区仍保留 8/6（margin），与“padding=0”预期不符；
  - padding 非对称 → 左右可用宽度与盒子尺寸都不对。
- `docs/theme.html:59` 当前宣称 Tooltip 可配置 `padding`，但实际只有一半链路生效，属于“文档承诺与实现不一致”。

### 1.3 影响面

- 只影响 Tooltip 浮层的文本换行、盒子尺寸、右/下边缘翻转和最终绘制位置；
- 不影响候选/遮挡/延迟/命中/焦点；
- 不影响普通 Label 的 `content-padding` 语义；
- 默认主题（不设 padding）下，当前视觉是正确的，因此修复必须保持默认 8/6 不变。

## 2. 目标与非目标

### 2.1 目标

1. Tooltip 的实际内边距成为唯一尺寸来源：`showOverlay` 在主题 apply 后读取 overlay 的真实 `content-padding`，用它计算换行宽度、盒子宽高和文本区。
2. `.tooltip { padding: 0 }` 表示**真正 0 内边距**；`padding: 16 12` 表示水平 16、垂直 12；支持 1/2/4 值及对象形式（沿用通用 content-padding 解析）。
3. 默认（主题未设 padding）仍为水平 8、垂直 6，现有视觉/回归不变。
4. 多行、最大宽度、右/下翻转、缩放/DPI、子视口裁剪在任意 padding 下正确。
5. 文档与实现一致：`docs/theme.html` 明确 padding 语义、默认值、取值顺序与上限/钳制行为。
6. 不新增 C ABI / Binding / JSON 字段；`padding` 继续走主题通用 `content-padding`。

### 2.2 非目标

- 不新增每实例/每控件 Tooltip padding 配置（主题已够用；逐控件另议）。
- 不改变 Tooltip 字体/颜色/圆角/边框的既有主题映射。
- 不改变 `maxWidth` 的实例级 ABI 语义（仍为逻辑 px，80..4096）。
- 不改变 Label 的通用 `content-padding` 解析规则。
- 不做富文本/图片 Tooltip。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 保持 8/6 固定，主题 padding 不生效，删除文档声明 | 改动最小；无布局风险 | 设计器已计划配置 padding；文档能力倒退；主题一致性差 | 不采用 |
| B | 保留 margin 8/6，主题 padding **叠加**到 margin 上 | 兼容默认；实现简单 | `padding:0` 仍为 8/6，与用户预期不符；无法真正收紧/归零 | 不采用 |
| C | **构造时把默认 8/6 设为 content-padding；margin 归 0；主题 padding 覆盖 content-padding；showOverlay 读取实际 content-padding 计算** | 语义单一；默认不变；padding=0/16/12/非对称全部正确；无需新 API | 需调整构造与尺寸公式；运行期主题变化需重排策略 | **推荐** |
| D | 主题 padding 作为额外“外框”而不是文本内边距 | 可做双 padding | 语义混乱；文档/设计器无法理解；无需求 | 不采用 |

**决策：C。**

理由：Tooltip 的“padding”本质就是文本内容区内边距。把默认值放进 `content-padding`，主题 `padding` 自然覆盖；尺寸计算只读一个来源，避免 margin + padding 双轨。

## 4. 详细设计

### 4.1 TooltipOverlay 默认样式

构造改为：

```cpp
TooltipOverlay::TooltipOverlay()
    : Label(nullptr, SRect(0, 0, 0, 0)) {
    ...
    // CR20261129002：默认内边距放入 content-padding，主题 padding 可覆盖；
    // margin 保持默认 0（不调用 setMargin，避免构造期 recreate），
    // 从而消除“主题 padding + 固定 margin”双轨。
    setContentPadding(Margin{ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y,
                             ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y});
    ...
}
```

- `setContentPadding` 是 `ControlImpl` 虚函数，Label 覆写会 `computeLineOffsets()`；构造期无 caption/font，安全。
- 仍使用 `ConstDef::TOOLTIP_PADDING_X/Y`，不新增字面量。
- `setThemeClasses({"tooltip"})` / `setThemeCategory("tooltip")` 不变；主题 apply 后 `content-padding` 被覆盖。
- 若主题未命中或未声明 padding，默认 8/6 保留。

### 4.2 尺寸计算读取真实 padding

`showOverlay` 在 `applyControl`、`refreshScaleWith` 之后读取：

```cpp
const Margin pad = m_overlay->getContentPadding();
const float padL = pad.left, padT = pad.top, padR = pad.right, padB = pad.bottom;

const float maxTextW = std::max(1.0f, m_maxWidth - padL - padR);
vector<string> lines = wrapTextLines(c.text, maxTextW, measure);
float textW = 0;
for (const auto& line : lines) textW = std::max(textW, measure(line));

const float minBoxW = std::max(80.0f, 40.0f + padL + padR);   // 兼容既有 80 最小宽度
const float boxW = std::min(m_maxWidth, std::max(minBoxW, textW + padL + padR));
const float boxH = blockH + padT + padB;
```

- `maxTextW` 的下限从 40 改为 1：当 padding 很大、`maxWidth` 较小时，仍保证至少 1px 文本宽，避免 `max(40, ...)` 反推出超过 `maxWidth` 的换行宽度；盒子宽度仍由 `maxWidth` 封顶。
- `minBoxW` 使用 `max(80, 40 + padL + padR)`：默认 8/6 时仍是 80，与现状一致；大 padding 时保证文本区至少 40px。若 `minBoxW > maxWidth`，`boxW = maxWidth`，此时文本区会被压缩，但不会出现负内容区。是否对 padding 设上限见 4.3。
- `boxH` 只加 `padT + padB`；行高/行距算法不变（`lineH`、`lineGap`）。
- `boxW/boxH` 是逻辑 px；后续 `wPx = boxW * bsx`、`hPx = boxH * bsy` 不变。

### 4.3 取值、默认与钳制

- 默认：`TOOLTIP_PADDING_X = 8`、`TOOLTIP_PADDING_Y = 6`（`include/ConstDef.h:276-277`）。
- 主题 `padding` 取值：
  - number：四边同值；
  - `"v h"`：**先上下、后左右**（`ControlBase.cpp:1282-1290` 实测 `Margin{v[1], v[0], v[1], v[0]}`；与 schema `content-padding` 描述、设计器主题编辑器一致；评审 B1 修正）；
  - `"t r b l"`：上/右/下/左；
  - object `{left,top,right,bottom}`：**评审 B2 定案 (a)**——主题解析侧归一化为 `"t r b l"` 字符串后走同一链路（`ThemeStyleSheet::collectDecls` 对 padding 对象检测四键并输出 CSS 顺序；`ThemeRuntime::applyValue` 无需改）；
  - 3 值及 1/2/4 以外的字符串：**忽略该声明 + 诊断**。
- **B3 关联修复（同批）**：`captureExplicitFromJson` 的 `content-padding` 对象序列化由 `"l t r b"` 改为 CSS 顺序 `"t r b l"`，与 4 值解析/比较一致；补回归「布局对象 padding → 切主题 → 数值不变」。**比较口径（复核建议）**：`explicitValueMatches` 的 4 值比较前将两侧统一到 CSS 顺序（避免 `"l t r b"` vs `"t r b l"` 恒不等导致每次主题 apply 都重放）；对象部分键缺省按 0（会覆盖默认 8/6，文档明示；补“对象部分键”测试）。
- 负值：`setContentPadding` 已归 0（`ControlBase.cpp:738-744`）。
- **钳制（v2 复核定案，按序执行）**：
  1. 单边：`padX = clamp(padX, 0, min(256, maxWidth/2))`（四边分别）；
  2. 总和：若 `padL + padR > maxWidth - 8`，按比例缩到和为 `maxWidth - 8`（保底 0）；
  3. 文本区：`maxTextW = max(8, maxWidth - padL - padR)`；
  `padT/padB` 只做单边上限（高度无 `maxWidth` 约束）。钳制只作用于浮层计算，不改控件主题值。
- **文本下限（评审 4.3-2）**：`maxTextW = max(8, maxWidth - padL - padR)`（下限 8 而非 1，避免 1px 宽度下换行退化；默认视觉不变）。
- NaN/Inf：主题解析为 float 时由现有 `setContentPadding` 只做 `>0` 判断；NaN 比较为 false → 0。可在 `showOverlay` 读取后做 `std::isfinite` 保护。

### 4.4 与 maxWidth / 最小宽度

- `maxWidth` 仍是盒子外宽上限（含 padding），语义不变。
- 文本区下限为 **8px**（`maxTextW = max(8, maxWidth - padL - padR)`）；不存在 1px 换行路径。盒子宽度仍不超过 `maxWidth`，极端情况下文字会被裁。文档说明“padding 过大时可用文本区会变小”。
- 最小盒子宽度：`max(80, 40 + padL + padR)`，再被 `maxWidth` 封顶；默认 8/6 时仍为 80，与现状一致。

### 4.5 多行与行高

- `blockH` 公式保持：
  ```
  lineH = renderer->getFontHeight(font) / sy
  lineGap = lineH * 0.2
  blockH = n * lineH + (n - 1) * lineGap
  boxH = blockH + padT + padB
  ```
- 换行宽度改为 `maxTextW = maxWidth - padL - padR`；`wrapTextLines` 对 CJK/英文/显式 `\n` 的行为不变。
- Label 内部 `computeLineOffsets` 也使用 `getMarginedRect()`（rect - content-padding），与盒子计算一致；不再有“盒子按 8/6、文本按 8/6+主题”的双轨。

### 4.6 边缘翻转与 clamp

- 位置计算仍使用 `wPx/hPx`（新盒子尺寸），右/下翻转逻辑不变：
  ```cpp
  if (x + wPx > vp.right() - margin) x = mouse.x - offsetX - wPx;
  if (y + hPx > vp.bottom() - margin) y = mouse.y - offsetY - hPx;
  ```
- padding 变大导致盒子变宽/变高时，翻转会更早触发；clamp 到 viewport 的 8px 边距不变。
- 子视口/缩放：`boxW/boxH` 为逻辑值，乘 `bench` 缩放后参与像素翻转；与 CR20261129001 的最终绘制阶段无关。

### 4.7 运行期主题变化

当前 `showOverlay` 只在 `!(m_visible && m_visibleText == c.text)` 时调用；若 Tooltip 已显示期间主题 padding 改变，文本相同则不会重排。

v1 实现（低成本，评审 B4 已采纳）：

- `TooltipManager` 记录 `m_lastPadL/T/R/B`、`m_lastMaxWidth`、`m_lastFontSize`、`m_lastWindowScale`；
- `endFrame` 在“已可见且文本相同”分支检查上述签名；任一变化 → 重新调用 `showOverlay`（重算 rect/换行/尺寸）；
- 重排不改变悬停计时/候选/Provider token；改动仅影响浮层几何；
- 兜底语义：若宿主在浮层绘制后修改主题，最迟下一帧重排。

### 4.8 与 CR20261129001 / CR20261129003 的关系

- 29002 只改 `showOverlay` 内的尺寸计算与 overlay 默认 padding，不改变绘制阶段；29001 的 `drawOverlay` 可直接复用。
- 29003 的显式文本/provider 替换文本最终仍走同一 `showOverlay`，因此 padding 修复自动覆盖新入口。
- 若三条同批实施，建议顺序：29002（尺寸/默认）→ 29001（绘制阶段）→ 29003（属性/provider）；29002/29001 可先行交付，不阻塞 29003。

## 5. 风险与处理

| 风险 | 说明 | 处理 |
|---|---|---|
| 默认视觉变化 | 把 margin 改为 content-padding 后，若 Label 内部还有 margin 相关假设，默认盒子可能变 | 默认仍 8/6；T1 像素/尺寸对比旧实现 |
| 主题 `padding:0` 行为变化 | 旧实现 padding=0 仍有 8/6；新实现真正 0 | 这是 CR 期望的修复；文档/Release Notes 说明 |
| padding 过大 | 文本区被压缩、盒子受 maxWidth 限制 | 建议单边 0..256 钳制；文档说明 |
| 2 值顺序歧义 | 现有 content-padding 的 `"v h"` 解析可能与 CSS 习惯不同 | 以 `ControlBase` 现有语义为准并在文档写清；不在本 CR 改通用解析 |
| 主题运行期变化 | 显示中不重排 | 4.7 的低成本检测；或文档约定下次悬停生效 |
| 字体/行高 rounding | `boxH` 用 float，Label 内部行高为 int | 既有实现已存在；T4 多行像素检查，不扩大改动 |
| 缩放/DPI | padding 不预乘 scale，盒子乘 scale | 与现有逻辑一致；T7 覆盖 |
| Release/文档不同步 | `docs/theme.html` 仍写“可配置”但实现变了 | 同批更新 theme.html、appendix、截图 |

## 6. 测试计划

扩展 `test/test_cr_tooltip.cpp` 或新增 `test/test_cr_tooltip_padding.cpp`（三后端）。

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 默认主题（无 padding） | 盒子宽高与旧实现一致；文本位置/换行不变 |
| T2 | `.tooltip { padding: 0 }` | 文本起点 = 盒子左/上；无 8/6 残留；短文本盒宽受最小 80 约束 |
| T3 | `.tooltip { padding: 12 16 }` | 垂直 12、水平 16（`"v h"`）；盒子 = 文本 + padding；文本不裁 |
| T4 | `.tooltip { padding: 4 8 12 16 }` / object 非对称 | 四边分别生效；换行宽度 = maxWidth - 左 - 右 |
| T5 | 多行 + padding 0/16/12 | 行数/行距正确；盒高 = blockH + 上下 padding；无裁切 |
| T6 | `maxWidth` 边界 + 大 padding | 盒子不超 maxWidth；文本区 ≥ 8px；必要时裁切可解释 |
| T7 | 右/下边缘翻转 + padding | 翻转使用新盒子尺寸；不越出 viewport |
| T8 | 缩放/DPI/窗口 resize | 逻辑 padding 不预乘；像素位置正确 |
| T9 | 显示中切换主题 padding | 即时重排（v1 实现 4.7）；文本不裁、盒尺寸同步 |
| T12 | 布局对象 padding + 主题切换 | 数值不变（B3 修复 capture 顺序） |
| T13 | 3 值/非法字符串 padding | 忽略并诊断；不崩溃；默认值保持 |
| T14 | 对象部分键 `{left:16}` | 缺键按 0（top/right/bottom=0）；与文档一致；不崩溃 |
| T10 | 主题 padding 负值/NaN/超大值 | 归 0/钳制；不崩溃；文字仍可读 |
| T11 | 三后端 + 全量回归 | SDL3/SFML/raylib 通过；`run_regression.sh` 无 FAILED；`validate_layout --strict` PASS |

- 尺寸断言优先用 `TooltipManager::getOverlayRect()` 与新增测试用 `getOverlayContentRect()`（若需要）对比；像素断言检查文字未被裁、背景覆盖区域正确。
- 既有 `test_cr_tooltip` 的默认尺寸/可见性断言必须保持通过。

## 7. 文档、手册与交付计划

1. `docs/theme.html:59`：改写 Tooltip 主题说明：
   - `.tooltip` 的 `padding` 即文本内边距，默认 `8 6`；
   - `0` 表示无内边距；支持 number / `"v h"` / `"t r b l"` / object；
   - 盒子宽度仍受实例 `maxWidth` 限制；padding 过大时文本区会变小；
   - 颜色/字号/圆角/边框不受影响。
2. `docs/appendix/capi.html` / `docs/appendix/binding.html`：Tooltip 小节补充 padding 与 maxWidth 的关系（不新增 API）。
3. `docs/controls/treeview.html` 等 Tooltip 页面：如需，补充“主题 padding 可调”的一句说明。
4. 用户手册截图（实际引擎渲染，可复现）：
   - `docs/assets/controls/tooltip-padding-default.png`；
   - `docs/assets/controls/tooltip-padding-zero.png`；
   - `docs/assets/controls/tooltip-padding-16-12.png`；
   - 对应布局/主题 JSON 存入 `testing_scripts/shot_layouts/cr29002_*`，统一窗口尺寸/背景/缩放。
5. **示例可运行性**：三套主题 JSON + 布局可直接由 `tools/validate_layout --strict` 校验，并用 `test/test_cr_tooltip_padding.cpp` 的同一布局跑三后端；手册中的 `.tooltip { padding }` 片段可复制运行。
6. `design/API_Mapping_Table.md`：`content-padding` 行补充“Tooltip 主题 padding 走同一属性”；无新增 API。
7. `README.md`：Tooltip 能力说明补充“主题 padding 与尺寸一致”。
8. 交付：三后端 Debug/Release、全量回归、Release DLL SHA256、`release/` → `subModules/UICornerstone`；`check_release_headers.py --submodule-root` 通过。

## 8. 评审关注点

1. **默认 padding 放在 content-padding 是否接受**：这是让 `padding:0` 真正生效的关键；默认 8/6 不变。
2. **主题 padding 语义**：是“覆盖默认”还是“在默认上叠加”？本设计选择覆盖（默认值只是未设置时的 content-padding）。
3. **2 值顺序**：沿用 `ControlBase` 现有 `"v h"` 解析，还是借本 CR 改成 CSS 的 `"v h"`（上/下、左/右）？本设计不改通用解析，避免影响其它控件。
4. **padding 上限**：是否需要引擎侧 0..256 钳制，还是完全由主题负责？
5. **显示中主题变化**：v1 是否要求即时重排？本设计建议低成本检测，但可作为可选。
6. **文档/截图范围**：三种 padding 对比图是否足够；是否需要非对称 padding 图？
7. **与设计器主题的衔接**：设计器在引擎结论明确后再设置 `.tooltip` padding；本设计确认可以安全设置。

## 9. 评审意见处理（v2）

> 依据：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（设计器，2026-11-29）。结论：有条件通过（B1/B2，附 B3/B4）。

### 9.1 B1 2 值语义（已修正）

- 设计/文档统一为 **`"v h"` = 先上下、后左右**（与 `ControlBase.cpp:1282-1290`、schema 描述、设计器主题编辑器一致）；`"t r b l"` 仍为四值 CSS 顺序。

### 9.2 B2 主题对象 padding（定案 (a)：归一化实现）

- `ThemeStyleSheet::collectDecls`：padding 值为对象且含 `left/top/right/bottom` 时归一化为 `"t r b l"`（缺键按 0），再交 `splitFloatList` 链路；
- 对象含未知键/类型非法 → 忽略该声明 + 诊断；不改变现有字符串行为。

### 9.3 B3 关联修复（同批）

- `captureExplicitFromJson` 对象序列化改为 CSS 顺序 `"t r b l"`；
- 回归：布局对象 padding → 切主题 → 数值不变。

### 9.4 B4 显示中主题变化（v1 实现）

- 4.7 签名检测纳入 v1；T9 断言即时重排。

### 9.5 建议采纳

- 单边钳制 `[0, min(256, maxWidth/2)]`、`padL+padR ≤ maxWidth-8`；
- `maxTextW` 下限 8px；
- 3 值/非法字符串忽略 + 诊断；
- 测试补充：对象形式、3 值非法、显示中切主题、layout 对象 padding 回归、默认 8/6 逐像素对比。

### 9.6 复核确认（v3 已确认）

- 对象形式归一化在主题解析侧（`collectDecls`）实现（不改 `ThemeRuntime`）是否接受；
- 显示中主题变化的验收口径（最迟下一帧完成重排）。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-29 | 初版：确认 margin + content-padding 双轨根因；方案 C（默认 8/6 放入 content-padding，showOverlay 读取真实 padding）；尺寸/换行/翻转/钳制/运行期主题；测试 T1~T11；待评审 |
| v2 | 2026-11-29 | 回应评审：修正 2 值语义为 `"v h"`（B1）；主题对象 padding 归一化实现（B2）；capture 顺序修复（B3）；显示中主题变化纳入 v1（B4）；钳制/文本下限/非法值口径；待复核 |
| v3 | 2026-11-29 | v2 复核通过后的文档修正：§4.4 文本区下限统一 8px；T3 值改 `"12 16"`；钳制按序（单边→总和比例→文本区）；`explicitValueMatches` 顺序统一 + 对象部分键语义/T14 |
| v4 | 2026-11-29 | 实施：TooltipOverlay 默认 8/6 入 content-padding、margin 归 0；showOverlay 读实际 padding + 按序钳制/8px 下限；主题对象 padding 在 `collectDecls` 归一化；capture 改 CSS 顺序；`explicitValueMatches` 读 Margin；主题代际检测（B4）；测试 P1~P10 通过 |
