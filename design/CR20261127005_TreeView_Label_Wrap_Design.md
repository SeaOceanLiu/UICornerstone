# CR20261127005 设计：TreeView 节点标签可选换行（label-wrap）

> 状态：**v2 已实施并交付（2026-11-28）· 引擎 closed；设计器接入待完成**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261127005（设计器 open / 引擎 closed）
> 类型：requirement（TreeView 布局语义扩展）
> 评审：`CornerstoneDesigner/Temp/CR20261127004_CR20261127005_设计评审意见_2026-11-27.md`（方向通过；v2 增加 `label-wrap-max-lines`、lineGap/VPad=3、性能基准）
> 关联：CR20261127004（Tooltip）共用 `wrapTextLines` helper；本 CR 可独立实施
> 边界：本文档只做引擎设计；设计器属性树开启 `label-wrap`、移除临时拆行写法由设计器会话完成。

## 1. 问题与根因

### 1.1 现象

- TreeView 节点标签当前为**单行**绘制：`TextDraw::withShadow` 一次画完整 `node->label`，`label-width>0` 时用 `pushClipRect` 裁剪（`src/TreeView.cpp:505-516`）。
- 长字段（如 `background.normal（表达式）`、结构化输入格式说明）被直接裁掉；CR20261127004 只能悬停看全，静止状态仍不可读。
- 设计器为规避裁剪，把说明拆成多条短标签，破坏“标签-编辑器”一一配对，也无法适配窗口宽度变化。

### 1.2 现有 TreeView 布局基础

| 项 | 现状 | 依据 |
|---|---|---|
| 逐行几何 | `m_rowTops/m_rowHeights/m_contentHeight`；`effectiveRowHeight` = node.rowHeight>0 ? node.rowHeight : 行高 | `include/TreeView.h:112-123`、`src/TreeView.cpp:197-239` |
| 标签列 | `label-width` >0 为全局文本列：`editorColumnX = m_maxLabelStart + m_labelWidth`；标签裁剪到该列 | `src/TreeView.cpp:257-259`、`:505-516`；`design/CR20261117002...` |
| labelX | `LEFT_PADDING + depth*indent + arrowGap + leading槽宽 + leadingGap` | `src/TreeView.cpp:214-235` |
| 行高 | 逐节点 `rowHeight` 可覆盖；行槽 = 行高 + 行间距 | `src/TreeView.cpp:197-202` |
| 编辑器 | 位于标签列后，`layoutRowEditor` 垂直居中于整行、命中整行 | `src/TreeView.cpp:261-323` |
| 绘制 | 行背景/边框全槽高；文本单行垂直居中；箭头/leading 以整行高为基准 | `src/TreeView.cpp:389-518` |
| 命中/滚动 | `rowAtOffset/hitTestRow` 用 `m_rowTops/m_rowHeights`；`ensureSelectedVisible` 用行高 | `src/TreeView.cpp:240-255`、`:766-785`、`:1113-1128` |
| 标签矩形/双击编辑 | `nodeLabelRect` 单行；`beginEditNode` 用该矩形 | `src/TreeView.cpp:1814-1875` |

### 1.3 根因

TreeView 的行高是“节点/全局固定值”，文本绘制是单行；没有“按标签列可用宽度计算行数 → 反推行高”的环节。直接改绘制会导致：

- 行高/`m_rowTops`/滚动条/命中不同步；
- 编辑器仍按原行高居中，垂直错位；
- 箭头/leading 仍按单行中心绘制；
- 双击编辑/`nodeLabelRect` 只覆盖首行；
- 列宽/缩放变化后缓存/行高不更新。

## 2. 目标与非目标

### 2.1 目标

1. TreeView 新增 `label-wrap`（bool，默认 false）；开启后节点标签按标签列可用宽度自动换行。
2. 新增 `label-wrap-max-lines`（int，默认 0=不限；设计器设 3）；超限显示省略号，完整文本由 CR004 Tooltip 兜底。
3. 行高按实际行数 × 行高计算；展开箭头、leading 槽、层级缩进按**首行**对齐；编辑器垂直居中于整行。
3. 折叠/展开、滚动、选中、hover、键盘导航、双击编辑、行命中、`GetNodeRect` 不受破坏。
4. 标签列宽/窗口缩放/字体/leading 变化后，行高与换行缓存正确失效并重算。
5. 只对可见行绘制；换行测量按“文本 + 可用宽 + 字体”缓存，避免每帧重复测量。
6. 三后端一致；schema/PropertyNames/Binding/手册同步。

### 2.2 非目标

- 不改变 ListView 单元格/ComboBox 下拉项行高（另行评估）。
- 不实现 TreeView 标签列拖拽分界（设计器已有/另议）。
- 不以 `max-lines` 改变 `label-wrap=false` 的单行行为；`label-wrap-max-lines` 仅在 wrap 开启时生效。
- 不改变 `label-width=0` 的既有自适应语义，除非显式开启 wrap（见 §4.2）。
- 不改变 TreeView 节点数据结构/序列化格式（仅新增树级属性）。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 设计器逐节点设置 `rowHeight` 手动拆行 | 引擎零改动 | 无法适配宽度变化；破坏标签-编辑器配对；不可维护 | 不采用 |
| B | TreeView 原生 `label-wrap` + 可变行高 | 语义统一；命中/滚动/编辑器一致；适配列宽/缩放 | 需改 metrics/draw/hit/editor/cache | **推荐** |
| C | 每行放一个多行 `Label` 子控件 | 复用 Label 换行 | 每行一个控件，性能/生命周期/命中/主题复杂；与现有行绘制冲突 | 不采用 |

**决策：B。**

## 4. 详细设计

### 4.1 新属性与 API

- `PropertyNames` 新增：
  ```cpp
  PROP_CONSTEXPR const char* kLabelWrap = "label-wrap";
  PROP_CONSTEXPR const char* kLabelWrapMaxLines = "label-wrap-max-lines";
  ```
- TreeView：
  ```cpp
  void setLabelWrap(bool wrap);
  bool getLabelWrap() const { return m_labelWrap; }
  void setLabelWrapMaxLines(int maxLines);   // 0=不限；<0 归 0
  int  getLabelWrapMaxLines() const { return m_labelWrapMaxLines; }
  ```
- JSON：`tree-view.label-wrap`（boolean，默认 false）、`tree-view.label-wrap-max-lines`（integer，默认 0，minimum 0）；LayoutParser 读取。
- C ABI / Binding：沿用通用 `SetBool/GetBool("label-wrap")`、`SetInt/GetInt("label-wrap-max-lines")`，不新增专用函数。
- schema：`tree-view.properties.label-wrap` boolean、`label-wrap-max-lines` integer/minimum 0；`x-default` 分别为 false/0。
- 文档：`docs/controls/treeview.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/properties.html`。
- `label-wrap-max-lines` 仅在 `label-wrap=true` 时生效；默认 0 保持完整换行。

### 4.2 可用宽度定义

复用现有 `label-width` 全局列语义（`design/CR20261117002`）：

- `label-width > 0`（推荐，设计器属性树使用）：
  ```
  columnRight = m_maxLabelStart + m_labelWidth;      // 逻辑坐标
  availableW  = max(0, columnRight - labelX);        // labelX 见 rebuildRowMetrics
  ```
  最深行 `availableW = m_labelWidth`；浅层行因 `labelX < m_maxLabelStart` 获得额外空间（保持既有“浅层行额外文本空间”语义）。
- `label-width == 0`（自适应列）：
  ```
  contentViewW = m_rect.width - SCROLLBAR_WIDTH（保守预留，避免行高↔滚动条循环）
  availableW   = max(0, contentViewW - labelX - RIGHT_GAP)
  ```
  此时 wrap 宽度随窗口/控件宽度变化，适合设计器“窗口缩放自适应”场景。**不使用“滚动条当前是否可见”参与行高计算**：竖滚动条出现/消失会改变可用宽，若反过来影响行高会造成抖动；V1 始终预留 `SCROLLBAR_WIDTH`（无滚动条时右侧多一条窄留白）。

- `labelX` 包含：`LEFT_PADDING + depth*m_indentWidth + m_arrowGap + leading 槽宽 + leadingGap`；leading 槽宽与现有逻辑一致（字体高 × 宽高比）。
- 为避免重复公式，新增内部几何 helper：
  ```cpp
  struct TreeRowLabelGeom {
      float labelX;       // 逻辑
      float slotW;        // leading 槽宽（无则 0）
      float slotH;
      float availableW;
      float columnRight;
  };
  TreeRowLabelGeom rowLabelGeom(int row, float scaleX, float scaleY) const;
  ```
  `rebuildRowMetrics`、`draw`、`layoutRowEditor`、`nodeLabelRect`、`calcContentWidth` 统一使用，消除现有重复计算。

### 4.3 换行 helper（与 CR20261127004 共用）

`include/Utility.h` 新增：

```cpp
std::vector<std::string> wrapTextLines(
    const std::string& text, float maxWidth,
    const std::function<float(const std::string&)>& measureFn);
```

- 显式 `\n` 优先；ASCII 在空格处断行；CJK/无空格按 UTF-8 码点断行；超长 token 逐码点兜底。
- 不使用省略号；`maxWidth<=0` 返回显式行（不无限循环）。
- 以 UTF-8 码点边界切分，避免破坏多字节字符。

### 4.4 行高计算与缓存

新增字段：

```cpp
bool m_labelWrap = false;
int  m_labelWrapMaxLines = 0;   // 0=不限
struct NodeWrapCache {
    std::string text;
    float availableW = -1.0f;
    FontName fontName = FontName::HarmonyOS_Sans_SC_Regular;
    int fontSize = 0;
    int maxLines = 0;
    std::vector<std::string> lines;   // 已按 maxLines 截断/加省略号后的可见行
    bool truncatedByMaxLines = false;
    float lineHeight = 0.0f;
};
std::unordered_map<const TreeNode*, NodeWrapCache> m_wrapCache;
```

`rebuildRowMetrics()` 改为：

```cpp
for each flat row:
    baseH = effectiveRowHeight(node);          // node.rowHeight>0 ? node.rowHeight : m_rowHeight
    if (m_labelWrap) {
        geom = rowLabelGeom(row);
        lines = wrapLinesCached(node, geom.availableW);   // 仅文本/宽/字体/maxLines 变化时重测
        lineH = nodeFontLogicalHeight(node);              // fontHeight / scaleY
        textH = lines.size()*lineH + (lines.size()-1)*kLabelLineGap;
        h = max(baseH, textH + 2*kLabelVPad);
    } else {
        h = baseH;
    }
    m_rowTops.push_back(top);
    m_rowHeights.push_back(h);
    top += h + m_lineSpacing;
```

- `node.rowHeight>0` 在 wrap 下作为**最小行高**，行高不足时自动增长；`0` 继承 `row-height` 后再取 max。
- 常量（`ConstDef`）：
  - `TREEVIEW_LABEL_LINE_GAP = 3`
  - `TREEVIEW_LABEL_VPAD = 3`
  （v2 评审建议 18px 字号下使用 3/3；最终以属性树观感为准）
- `lineHeight` 取节点字体 `renderer->getFontHeight(font)/scaleY`；无字体时回退 `m_fontSize`。
- 文本块垂直居中于行高：
  ```
  blockTop = y + (rowH - blockH)/2
  ```
  单行时等价现有效果。

#### 4.4.1 `label-wrap-max-lines` 超限

- `maxLines == 0`：完整换行，行数 = 全部换行行数。
- `maxLines > 0` 且换行行数 > maxLines：
  - 仅保留前 `maxLines` 行；最后一行用 `truncateText(lastLine, availableW, measure)` 加省略号；
  - 行高按 `maxLines` 计算；`NodeWrapCache.truncatedByMaxLines=true`；
  - 该行在 CR004 中按“实际裁剪”登记完整文本候选（即使 `label-wrap=true`），Tooltip 兜底；
  - 双击编辑仍使用完整 `node->label`，不修改节点数据。
- `maxLines > 0` 且行数 ≤ maxLines：与不限一致。
- `maxLines` 变化：全量失效 wrap 缓存并 rebuild metrics/scroll。
- 行数上限不改变 `label-wrap=false` 的单行行为（此时 maxLines 不参与）。

### 4.5 缓存失效

`NodeWrapCache` key 为 `(text, availableW, fontName, fontSize, maxLines)`；以下操作清空/按节点失效并 `rebuildRowMetrics + updateScrollBar`：

- `setLabelWrap` / `setLabelWrapMaxLines`（全清）
- `setLabelWidth` / `setIndentWidth` / `setArrowGap` / `setRowHeight` / `setLineSpacing`（全清）
- `setFont` / `setFontSize`（主题 `font-size` 最终走此通道）/ `refreshScaleWith`（DPI/视口缩放；全清）
- `setContentPadding`（labelX/content 可用宽变化；全清）
- `setNodeLabel` / `applyNodeLabelInternal`（该节点清 + rebuild metrics；现有只 `updateScrollBar`，需修）
- `item-leading-control` / `item-leading-gap` / `item-font` / `item-font-size` / `item-row-height`（相关节点清 + rebuild metrics；`leadingGap` 现有未 rebuild，需修）
- `setItems` / 增删/移动节点（清或按节点）
- `setRect` / `resized`（`label-width=0` 时 availableW 变化；需 rebuild metrics/scroll；现有 `setRect` 只记录 rect，需补）
- 折叠/展开只改变 flat rows，不改变单节点文本宽；`rebuildFlatRows` 自然重算，缓存可保留。

### 4.6 绘制

行绘制循环（`src/TreeView.cpp:389-518`）调整：

1. 取 `lines = wrapLinesCached(node, geom.availableW)`（wrap 关闭时仅一行原文）。
2. 计算 `lineHLogical`、`blockH`、`blockTopDevice`；文本块垂直居中。
3. 逐行 `TextDraw::withShadow`：
   ```
   lineY = blockTop + i * (lineH + gap)
   TextDraw::withShadow(renderer, font, lines[i], textX, lineY, ...)
   ```
4. 标签列裁剪：`label-width>0` 时仍按 `columnRight` 裁剪；wrap 下高度覆盖整行，宽度不越列。
5. 箭头：`drawArrow(dev, arrowX, blockTop, expanded, lineHLogical)` → 箭头中心在**首行**中心。
6. leading 槽：垂直基准从 `scaledRowH` 改为 `firstLineH`：
   ```
   slotTopPx = blockTop + (firstLineH - slotH*scaleY)*verticalFactor(leadingAlign)
   ```
   默认 `leadingAlign=mid-left` 时首行居中；显式 top/bottom 时仍在首行带内。
7. 行背景/边框/选中/hover 仍用整行槽高；滚动/命中不变。
8. 行内编辑器：`layoutRowEditor` 已用 `(rowH - h)*0.5`，保持整行垂直居中；wrap 下无需改公式，仅确保 `rowH=m_rowHeights[row]`。

### 4.7 编辑器、标签矩形与命中

- 固定 `label-width>0`：编辑器列 `editorColumnX = m_maxLabelStart + m_labelWidth` 不变；标签换行不挤占编辑列。
- `label-width=0`：编辑器跟随标签块最大行宽：
  - `layoutRowEditor` 中 `labelW` 由完整文本宽改为“wrap 后最大行宽”；
  - `editorX = labelX + maxLineW + editorGap`；避免用未换行的完整文本宽把编辑器推到很右。
- `nodeLabelRect`（双击/编辑起框）：
  - 宽度 = `min(availableW, maxLineW + 8)`（或列宽）；
  - 高度 = 文本块高度（wrap 关闭时仍为单行矩形）；
  - `fullyVisible` 要求整个块在内容视口内；
  - 双击编辑/`beginEditNode` 的编辑框覆盖整个块（多行标签也可在块内任意行双击）。
- `hitTestRow`/`rowAtOffset`/`firstVisibleRow` 使用 `m_rowHeights`，自动正确；无需额外改动。
- `getNodeRect` 高度用 `m_rowHeights[row]`，自动正确。

### 4.8 滚动与横向滚动优先级

- `m_contentHeight` 由新行高累加；`updateScrollBar` 的纵向范围/页大小自动正确。
- `ensureSelectedVisible` 使用行高，长行完整滚入。
- 滚轮步长仍按 `getStride()`（`m_rowHeight + m_lineSpacing`）；不因个别长行改变滚轮手感。
- **横向滚动**：
  - wrap 后标签文本不再贡献内容宽（固定列时用 `columnRight`，自适应时用最大行宽）。
  - `label-width>0` 且列宽/编辑器总宽超过视口时，横向滚动条仍可出现（滚动的是列/编辑器，不是标签文本）；这是明确的优先级。
  - `label-width=0` 时标签换行宽度取内容视口，标签通常不产生横向滚动；编辑器/leading 仍可能产生。
  - 文档注明：`label-wrap=true` 不强制禁用横向滚动；若设计器希望完全禁用，可同时将列宽/编辑器控制在视口内。

### 4.9 与 CR20261127004（Tooltip）的关系

- `label-wrap=false`：TreeView 按 CR004 规则登记水平截断候选。
- `label-wrap=true`：文本按列宽完整换行，默认不再登记 Tooltip；仅当：
  - 固定 `label-width` 本身宽于视口、文本仍被视口裁剪；或
  - 单个不可断字符/异常测量导致行仍超出列宽；
  时登记 Tooltip 作为兜底。
- `label-wrap-max-lines>0` 且超限：最后一行省略号 + CR004 完整文本 Tooltip（见 §4.4.1）；`maxLines=0` 完整换行。

### 4.10 性能

- 绘制仍只遍历可见行（现有 `firstVisibleRow` 起点）。
- 行高/滚动需要全量 metrics；本设计采用“**全量 metrics + 逐节点缓存**”：文本/宽/字体不变时不重复测量；列宽/缩放变化才全量失效。
- 对设计器属性树（数百行）可接受；若未来万行级树出现卡顿，再引入可视区惰性 metrics（需要额外的滚动高度估算/校准，不改变本 CR 语义）。
- **连续改列宽基准（v2 评审问题 5）**：500 行 × 40 字符、连续修改 `label-width` 100 次；记录单次 `rebuildRowMetrics` 耗时。若单帧 >8ms 或明显掉帧，再评估惰性 metrics；设计器侧拖动期间每帧最多一次 `label-width` 更新，必要时暂缓 wrap 重排。
- 缓存内存：每节点保存行文本；节点删除/`setItems` 时清理。

## 5. 兼容性与风险

| 变更 | 影响 | 处理 |
|---|---|---|
| `label-wrap` 默认 false | 既有布局零变化 | T1 回归 |
| wrap 行高增长 | 纵向滚动范围/命中/选中滚动变化 | 逐行 metrics 统一；T5/T6 |
| 固定 `label-width` 列宽语义 | 不使用 wrap 时不变；wrap 时不改列宽 | 文档明确 |
| `label-width=0` + wrap | 宽度随视口；`setRect/resized` 需重建 metrics | 失效表/T8 |
| 编辑器 | 整行居中；自适应列跟随最大行宽 | T9 |
| 箭头/leading 首行 | 与现有整行居中不同（仅 wrap 时） | T7；`leadingAlign` 语义 |
| 双击编辑 | 标签矩形变为文本块 | T10 |
| 横向滚动 | wrap 不强制禁用；列/编辑器仍可产生 | 文档/T11 |
| 性能 | 全量 metrics 对超大树上限 | 缓存 + 评审确认；后续惰性优化 |
| Tooltip 交互 | wrap 完整时不再提示 | 文档/T12 |

## 6. 测试计划

新增 `test/test_cr_treeview_label_wrap.cpp`（三后端）。

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | `label-wrap=false` 回归 | 行高/绘制/命中/滚动/编辑器与现状一致 |
| T2 | 中英文混排、无空格 CJK、超长单词 | 每行宽度 ≤ availableW；不丢字/不乱码 |
| T3 | 显式 `\n` + wrap | 显式换行保留，长段继续自动换行 |
| T4 | 固定 label-width（深/浅层、leading 槽） | 可用宽 = columnRight-labelX；行高按行数；浅层额外空间正确 |
| T5 | 行高/滚动/命中 | `m_rowTops`/`GetNodeRect`/`TreeViewGetNodeAt`/滚轮/PageUp/Down 与绘制一致 |
| T6 | 展开/折叠/增删/移动 | 行高重算；选中/滚动不跳变 |
| T7 | 箭头/leading 首行对齐 | 箭头中心在首行；leading 槽在首行带内；默认 mid-left |
| T8 | `label-width=0` + 窗口 resize | wrap 宽随内容视口变化；行高重算；无横向抖动 |
| T9 | 编辑器垂直居中/固定列 | 编辑器覆盖整行、垂直居中；列对齐不因 wrap 改变 |
| T10 | 双击编辑/`nodeLabelRect` | 文本块任意行双击进入编辑；编辑框覆盖块；只读/取消正常 |
| T11 | 横向滚动优先级 | wrap 后标签不产生内容宽；列/编辑器超宽时 h-scroll 仍可用 |
| T12 | CR004 Tooltip 协同 | wrap 关闭时提示水平截断；wrap 完整换行不提示；异常裁剪兜底提示 |
| T13 | 列宽/字体/缩放/leading/leadingGap 变化 | 缓存失效、行高/滚动/编辑器同步 |
| T14 | 性能/缓存 | 重复绘制不重复 measure；**500 行×40 字符连续改 label-width 100 次，单次 rebuild 基准**；>8ms 记录并评估 |
| T15 | 三后端全量 | 本测试通过；`run_regression.sh` 无 FAILED；`validate_layout --strict` PASS |
| T16 | Schema/ABI/Binding | JSON `label-wrap`/`label-wrap-max-lines`、`SetBool/GetBool`、`SetInt/GetInt` 同步；非法/缺省值保持 false/0 |
| T17 | max-lines | 0=完整换行；3 行超限最后一行省略号+行高≤3行；CR004 提示完整文本；maxLines 变化重算；双击编辑保留完整数据 |

## 7. 文档、手册与交付计划

1. `docs/controls/treeview.html`：`label-wrap` / `label-wrap-max-lines` 语义、行高/编辑器/箭头/leading/滚动说明；新增默认 vs wrap vs max-lines 对比截图 `docs/assets/controls/treeview-label-wrap.png`（实际引擎渲染，示例布局/主题存仓库）。
2. `docs/appendix/declarative-syntax.html`：tree-view 示例增加 `"label-wrap": true, "label-wrap-max-lines": 3` 注释。
3. `docs/appendix/properties.html`：新增 `label-wrap`（Bool，默认 false）、`label-wrap-max-lines`（Int，默认 0）行。
4. `docs/schema/declarative-ui.schema.json`：`tree-view.label-wrap` boolean、`label-wrap-max-lines` integer/minimum 0；`validate_layout --strict`。
5. `design/API_Mapping_Table.md`：TreeView 行新增 `label-wrap` / `label-wrap-max-lines`（通用 SetBool/GetBool、SetInt/GetInt）。
6. `design/TreeView_Enhancement_Design.md` / `design/CR20261117002...`：补 `label-wrap` 对 labelWidth/逐行行高的扩展说明（不改变既有结论）。
7. `README.md`：测试清单增加 `test_cr_treeview_label_wrap`。
8. 交付：三后端 Debug/Release、全量回归、Release DLL SHA256、`release/` → `subModules/UICornerstone`。

## 8. 评审结论（v2）

1. **可用宽度公式**：设计器认可 `availableW = columnRight - labelX`，保留现有全局列语义，不改回字面公式；文档需明确“浅层行可用宽更大”。
2. **行高**：`node.rowHeight` 作为最小行高、可增长；`lineGap/VPad=3` 按 18px 字号落地。
3. **横向滚动**：设计器接受“标签不贡献内容宽，列/编辑器超宽仍可 h-scroll”。
4. **性能**：接受 V1 全量 metrics + 缓存；增加 500 行×40 字符连续改 label-width 100 次基准（单次 rebuild >8ms 需评估惰性 metrics）。
5. **箭头/leading**：接受首行对齐；文档明确 `leadingAlign=bottom` 等值只在首行带内生效。
6. **编辑器**：接受固定列不变；`label-width=0` 跟随最大行宽；多行块内任意行双击进入单行编辑框，编辑框覆盖整块（文档注明）。
7. **超长标签**：v2 增加 `label-wrap-max-lines`（默认 0，设计器设 3）；超限省略号 + CR004 Tooltip 完整文本；不改变 `label-wrap=false` 单行行为。
8. **缓存失效**：补充 `setContentPadding`、主题字号（`setFontSize`）、DPI/缩放 `refreshScaleWith` 触发重建。
9. **Tooltip 协同**：wrap 完整换行不弹；max-lines 超限/异常裁剪时由 CR004 兜底。

## 9. 实施与验证

- 实现：`PropertyNames::kLabelWrap/kLabelWrapMaxLines`；TreeView `m_labelWrap/m_labelWrapMaxLines/NodeWrapCache`；`rowLabelGeom`/`wrapMetricsFor`；行高、绘制、箭头/leading 首行、编辑器整行居中、`nodeLabelRect`、`calcContentWidth`、滚动/缓存失效。
- Parser/schema：`tree-view.label-wrap`、`label-wrap-max-lines`（0=不限）；通用 `SetBool/GetBool`、`SetInt/GetInt`；无专用 ABI。
- 性能：全量 metrics + 逐节点缓存；`label-width`/字体/缩放/leading/content-padding 变化失效；设计器连续改列宽基准写入测试计划。
- 验证：`test_cr_treeview_label_wrap` SDL3 **21/21**、SFML/raylib **21/21**；`test_treeview`、`test_cr_treeview_editor` 29/29、`test_cr_slot_controls` 79/79、`test_layout_advanced` 通过；SDL3 全量无 FAILED；strict PASS。
- 文档：TreeView 手册（含 `tooltip-overview.png` 悬停截图）、properties/declarative syntax/schema/API mapping/README 已更新。
- 交付：Release DLL SHA256 `d5835b285f1f12bda16acd64c84380887b5f3c3317d554fd43171bbcb7ee63e1`；已同步 `release/` 与 `subModules/UICornerstone`。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-27 | 初版：现状/根因；方案 A/B/C；`label-wrap` 属性；可用宽公式；行高/缓存/绘制/编辑器/箭头/leading/滚动；与 CR004 协同；测试 T1~T16 |
| v2 | 2026-11-27 | 按设计评审：新增 `label-wrap-max-lines`（默认 0，设计器 3，超限省略号+Tooltip）；lineGap/VPad=3；补充连续改列宽性能基准、content-padding/主题字号/DPI 缓存失效；明确浅层行宽/编辑框覆盖块 |
| v2 实施 | 2026-11-28 | 落地 label-wrap/max-lines、行高/绘制/编辑器/滚动/缓存；三后端 21/21、全量/strict PASS、Release 交付 |
