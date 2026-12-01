# CR20261128002 设计：TreeView label-wrap 上下留白/行间距可调

> 状态：**v2 已实施并交付（2026-11-28）· 引擎 closed**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261128002（设计器 open / 引擎 open）
> 类型：requirement（TreeView label-wrap 排版属性）
> 评审：`CornerstoneDesigner/Temp/CR20261128001_CR20261128002_设计评审意见_2026-11-28.md`（v1 通过；单行不叠加 pad 为采纳前提）
> 关联：CR20261127005 已交付 `label-wrap` / `label-wrap-max-lines`；本 CR 仅增加间距可调
> 边界：本文档只做引擎设计；**评审通过后方可实施**。设计器设置属性与界面回归由设计器会话完成。

## 1. 问题与根因

### 1.1 现状

- `label-wrap` 行高公式（`src/TreeView.cpp:313-314`）：
  ```
  h = max(baseH, n * lineHeight + (n - 1) * TREEVIEW_LABEL_LINE_GAP + 2 * TREEVIEW_LABEL_VPAD)
  ```
- 两个间距是编译期常量：
  - `ConstDef::TREEVIEW_LABEL_VPAD = 3.0f`（`include/ConstDef.h:269-270`、`src/ConstDef.cpp:214-215`）
  - `ConstDef::TREEVIEW_LABEL_LINE_GAP = 3.0f`
- 字体 `getFontHeight` 本身已含 leading；再叠加 VPAD 后，属性树 2~3 行标签的上下留白偏大。
- 设计器只能改 `label-wrap-max-lines`（内容行数），无法只收紧上下 margin；减小字号会影响可读性。

### 1.2 影响面

- `TREEVIEW_LABEL_VPAD` / `TREEVIEW_LABEL_LINE_GAP` 还用于：
  - `draw` 文本块高度/逐行位置（`src/TreeView.cpp:552`、`:591`）
  - `nodeLabelRect` 双击/编辑块（`src/TreeView.cpp:1992`）
  - 行高 metrics（`rebuildRowMetrics`）
- 修改必须保持四处一致，否则绘制/命中/编辑块/滚动高度会错位。
- 单行（`label-wrap=false`）不使用这两个常量；编辑器垂直居中使用整行高，不受间距值影响。

## 2. 目标与非目标

### 2.1 目标

1. TreeView 增加两个可选 float 属性：
   - `label-wrap-pad-y`（默认 3，0..128）：换行文本块上下留白（仅 n>=2 应用）；
   - `label-wrap-line-gap`（默认 3，0..128）：换行行间距。
2. 只影响 `label-wrap=true` 的文本块行高与绘制；`label-wrap=false` 单行行为不变。
3. 与 `label-wrap-max-lines`（超限省略号 + Tooltip）、编辑器整行居中、箭头/leading 首行、滚动/命中/`GetNodeRect` 协同不变。
4. JSON / 通用 `SetFloat/GetFloat` / schema / 文档同步；不新增专用 ABI。
5. 默认值保持 3/3（不改变已使用 wrap 的宿主）；设计器显式设置 `pad-y=1`、`line-gap=2`。

### 2.2 非目标

- 不改变 `label-wrap=false` 的单行行高/绘制。
- 不改变字号/行高 `row-height` 的语义。
- 不引入每节点独立间距（仅树级；逐节点另行评估）。
- 不改变 `label-wrap-max-lines` 的省略号/Tooltip 逻辑。
- 不新增 C ABI 专用函数。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 仅把 `TREEVIEW_LABEL_VPAD` 常量从 3 改为 1 | 改动最小 | 行间距仍固定 3；其它宿主无法按场景调；以后还要改代码 | 快速兜底，不采用 |
| B | 新增 `label-wrap-pad-y` / `label-wrap-line-gap` 两个 Float 属性 | 可配置；设计器可设 1/2；默认 3/3 兼容 | 需 Parser/schema/docs/缓存失效 | **推荐** |
| C | 每节点独立 padding/line-gap | 最灵活 | 属性/缓存/API 膨胀；当前无用例 | 不采用 |

**决策：B。**

## 4. 详细设计

### 4.1 属性与 API

- `PropertyNames` 新增：
  ```cpp
  PROP_CONSTEXPR const char* kLabelWrapPadY     = "label-wrap-pad-y";
  PROP_CONSTEXPR const char* kLabelWrapLineGap  = "label-wrap-line-gap";
  ```
- TreeView：
  ```cpp
  void setLabelWrapPadY(float px);
  float getLabelWrapPadY() const { return m_labelWrapPadY; }
  void setLabelWrapLineGap(float px);
  float getLabelWrapLineGap() const { return m_labelWrapLineGap; }
  ```
- 默认：构造函数使用 `ConstDef::TREEVIEW_LABEL_VPAD` / `TREEVIEW_LABEL_LINE_GAP`（当前 3/3），不重复写字面量。
- JSON：`tree-view.label-wrap-pad-y` / `label-wrap-line-gap`，number，`minimum:0`，`maximum:128`，`x-default:"3"`。
- C ABI / Binding：沿用通用 `SetFloat/GetFloat`，不新增专用函数。
- 文档：`docs/controls/treeview.html`、`docs/appendix/{properties,declarative-syntax}.html`、schema、API mapping、README。

### 4.2 取值与校验

- 输入 `float`；`NaN`/`Inf` 拒绝（返回 0，保留旧值）。
- 负数归 0；上限 **128** 逻辑 px（评审建议 0..64/0..128，取 128）；`std::clamp(value, 0.0f, 128.0f)`。
- 逻辑 px，随 TreeView 复合缩放；不预乘 scale。
- 设置后：
  ```
  m_labelWrapPadY / m_labelWrapLineGap = value
  clearWrapCache()（可保留文本行缓存；保守清空）
  rebuildRowMetrics()
  updateScrollBar()
  ```
- `label-wrap=false` 时属性可设置/读回，但不参与行高/绘制。

### 4.3 行高公式

`rebuildRowMetrics`（`src/TreeView.cpp`）：

```cpp
if (m_labelWrap) {
    const auto& wm = wrapMetricsFor(i, g.availableW, sx, sy);
    int n = max(1, (int)wm.lines.size());
    // 单行不叠加上下 pad：开启 wrap 不能让短行整体变松。
    float padTerm = (n > 1) ? (2.0f * m_labelWrapPadY) : 0.0f;
    float textH = n * wm.lineHeight
                + (n - 1) * m_labelWrapLineGap
                + padTerm;
    h = max(h, textH);
}
```

- `label-wrap=false`：完全走原 `effectiveRowHeight`，两属性不参与。
- **单行（n=1）：padTerm=0**，行高 = `max(baseH, lineHeight)`；短行不因开启 wrap 变高。
- `node.rowHeight>0` 仍为最小行高；wrap 文本块更高时增长。
- `label-wrap-max-lines>0`：`n` 为截断后的可见行数；pad/gap 作用于可见行块，最后一行省略号逻辑不变。
- 文本块垂直居中于整行：
  ```
  blockTop = y + (rowh - blockH) / 2
  ```
  绘制 `blockH` 不含 pad（仅行间距），多行行高多出的 `2*padY` 在居中后自然形成上下留白；单行 blockH=lineHeight，不受 pad 影响。

### 4.4 绘制与编辑块同步

必须同步使用新字段：

1. `draw` 行文本块高度：
   ```
   blockH = n*lineH + (n-1)*m_labelWrapLineGap
   ```
2. `draw` 逐行 y：
   ```
   lineY = blockTop + li*(lineH + m_labelWrapLineGap)*scaleY
   ```
3. `nodeLabelRect`（双击/编辑命中）：
   ```
   textH = n*wm.lineHeight + (n-1)*m_labelWrapLineGap
   hitH  = textH + ((n > 1) ? 2*m_labelWrapPadY : 0)
   ```
   `blockTop` 按整行居中；双击/编辑命中包含上下 pad，便于点击。
4. Tooltip 候选矩形仅使用**文本块**（不含 pad），避免悬停留白也弹提示。
5. `layoutRowEditor`：仍整行垂直居中，不使用 pad/gap（编辑器高度不变）。
6. 箭头/leading：仍按首行带中心/对齐，首行由 blockTop 决定。
7. `calcContentWidth`：wrap 文本不贡献内容宽；间距不影响横向宽度。
8. 滚动/命中/`GetNodeRect`：由 `m_rowHeights` 统一驱动，无需额外公式。

### 4.5 缓存与失效

- `NodeWrapCache` 只缓存文本行/lineHeight，不缓存 pad/gap；行高每次 `rebuildRowMetrics` 用当前字段计算。
- 为简单一致，setter 仍 `clearWrapCache()`；随后 `rebuildRowMetrics/updateScrollBar`。
- 与 `label-wrap`/`max-lines`/`label-width`/字体/缩放/leading/content-padding 的既有失效路径一致。
- 主题字号变化走 `setFontSize`；DPI/缩放走 `refreshScaleWith`；均会重建行高。

### 4.6 与 CR20261127005 / CR20261127004 的协同

- CR20261127005 的 `label-wrap-max-lines`：先按 max-lines 截断，再按 n 计算 pad/gap；超限最后一行省略号；Tooltip 候选仍按 `truncatedByMaxLines` 登记。
- CR20261127004 Tooltip：TreeView 行候选 rect 使用新的 `blockH`（含 pad/gap），保持悬停命中与文本块一致。
- `label-wrap=false` 时 CR004 的水平截断规则不变。

## 5. 兼容性与风险

| 项 | 影响 | 处理 |
|---|---|---|
| 默认 3/3 | 既有 wrap 行高不变 | 设计器显式设 1/2；T1 回归 |
| 单行 wrap | 1 行文本块也会应用 2*pad-y（可能比 baseH 高） | 语义明确；T2 覆盖 |
| `label-wrap=false` | 两属性不参与行高 | T3 回归 |
| 单行 wrap | 不叠加 2*pad-y；短行保持 baseH/lineHeight | T2 单行断言 |
| 大值/NaN | 行高异常/布局破坏 | clamp 0..128；NaN/Inf 拒绝 |
| 绘制/命中不同步 | 文本块与双击/编辑块错位 | 四处统一使用字段；T4/T5 |
| 缓存 | 改间距后旧行高 | setter 清缓存 + rebuild |
| DPI/缩放 | 逻辑 px 随缩放 | 现有 metrics/refresh 路径；T7 |

## 6. 测试计划

新增/扩展 `test_cr_treeview_label_wrap`：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 默认 3/3 | 与 CR20261127005 既有行高/绘制一致 |
| T2 | pad=1/gap=2，1/2/3 行标签 | 单行不因 pad 变高；多行 = max(base, n*lineH+(n-1)*2+2*1)；逐项断言 |
| T3 | `label-wrap=false` + 设置两属性 | 单行行高/绘制/命中不变 |
| T4 | `label-wrap-max-lines=3` + 自定义间距 | 3 行上限、最后一行省略号、Tooltip 完整文本；行高按 3 行 |
| T5 | 编辑器整行居中 + 新间距 | 编辑器中心 = 行中心；`GetNodeRect` 高度一致 |
| T6 | 0/负数/NaN/Inf/超大值 | 0 接受；负数归 0；NaN/Inf 拒绝并保留旧值；上限 128 |
| T7 | 修改 pad/gap + 缩放/DPI/resize/列宽 | GetNodeRect/滚动条/编辑器中心/绘制同步 |
| T8 | 三后端 | SDL3/SFML/raylib 全部通过 |
| T9 | strict/schema | `validate_layout --strict` PASS；属性键接受 |

## 7. 文档与交付计划

1. `docs/controls/treeview.html`：增加两属性、公式、示例（pad=1/gap=2）；更新/新增换行截图（建议 `treeview-label-wrap-spacing.png`，展示 1/2/3 行行高）。
2. `docs/appendix/properties.html`：新增 `label-wrap-pad-y` / `label-wrap-line-gap` 行（Float，默认 3，范围 0..128）。
3. `docs/appendix/declarative-syntax.html`：tree-view 示例补两键（示例 `pad-y=1`/`line-gap=2`）。
4. `docs/schema/declarative-ui.schema.json`：number/minimum 0/maximum 128/x-default 3。
5. `design/API_Mapping_Table.md`：TreeView 行新增两属性（通用 SetFloat/GetFloat）。
6. `README.md`：测试清单/能力描述补间距可调。
7. `design/CR20261127005...`：在设计实现记录中补 CR20261128002 扩展引用。
8. 交付：三后端 Debug/Release、全量回归、Release DLL SHA256、`release/` → `subModules/UICornerstone`。

## 8. 评审关注点

1. **默认值**：默认 3/3 保持既有行为，设计器显式设 1/2；已接受。
2. **取值范围**：0..128，负数归 0、NaN/Inf 拒绝；已接受。
3. **单行 wrap**：v2 已改为 `n=1` 不叠加 pad；短行保持 baseH/lineHeight（设计器采纳前提）。
4. **属性命名**：`label-wrap-pad-y` / `label-wrap-line-gap` 是否与设计器/schema 命名一致？
5. **是否保留常量兜底**：CR 提到“至少把 VPAD 从 3 降到 1”；本设计用属性默认 3，设计器显式 1/2，是否满足急用？
6. **截图**：是否刷新/新增 `treeview-label-wrap-spacing.png`（实际引擎渲染）。

## 9. 实施与验证

- 实现：TreeView `m_labelWrapPadY/m_labelWrapLineGap`（默认 `ConstDef::TREEVIEW_LABEL_VPAD/LINE_GAP`，0..128）；`setFloatProperty/getFloatProperty`、JSON；行高 `padTerm=(n>1)?2*padY:0`；绘制 blockH/行距、`nodeLabelRect` 命中含 pad、Tooltip 候选仅文本块；缓存失效。
- 单行规则：`n=1` 不叠加 pad；属性树单行保持 baseH/lineHeight。
- 验证：`test_cr_treeview_label_wrap` 三后端 **39/39**（默认、单行、2/3 行公式、max-lines、编辑器、NaN/Inf、负值、resize）；`test_treeview`/`test_cr_treeview_editor`/`test_cr_slot_controls` 通过；SDL3 全量无 FAILED；strict PASS。
- 文档：TreeView 手册/properties/declarative syntax/schema/API mapping/README 已更新；新增 `docs/assets/controls/treeview-label-wrap-spacing.png`（单行/多行对比，实际引擎渲染）；无新增 ABI。
- 交付：Release DLL SHA256 `2a663a40f1464af12b3e2cfab7734d450d4872e27c3b64dbc19ea9ff7fb576f7`；已同步 `release/` 与 `subModules/UICornerstone`。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-28 | 初版：新增 `label-wrap-pad-y` / `label-wrap-line-gap`（默认 3/3，0..256）；行高/绘制/nodeLabelRect 同步、缓存失效、max-lines/Tooltip 协同；测试 T1~T9 |
| v2 | 2026-11-28 | 评审通过：单行 n=1 不叠加 pad；范围 0..128；默认引用 ConstDef；nodeLabelRect 含 pad/Tooltip 文本块不含 pad；补单行/逐项/NaN/GetNodeRect 测试 |
| v2 实施 | 2026-11-28 | 落地两属性/单行规则/命中口径；三后端 39/39；全量/strict PASS；Release 交付 |
