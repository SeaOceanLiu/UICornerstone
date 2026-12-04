# CR20261203003 设计：WinFrame 布局标题字体/字号/文字色未生效

> 状态：**v2 定稿：复核通过并实施（2026-12-03）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261203003（设计器 open / 引擎 open）
> 类型：bug（WinFrame 解析遗漏）
> 关联：CR20261116001（caption-label 契约）、CR20261203005（EmbeddedPart v2 / title-label）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

布局 `win-frame` 声明 `font{name,size}` / `font-size` / `colors.text`，运行态标题仍为默认字体/字号/#DBDBDB 文字色；设计器编辑态立即生效、导出/预览加载后丢失。

源码核实：

1. `LayoutParser::parseWinFrame`（`src/LayoutParser.cpp:1943-2013`）未调用 `parseCommonProperties`，而是手工解析 `title/edge-margin/resizable/colors.background/border/title-bar/title-text/children/events`；
2. 因此 `parseCommonProperties` 内的 `applyFontDecl`（`:3527`）不执行：`font`/`font-size` 被忽略；
3. `colors.text`/`colors.text-shadow` 未映射到 `m_titleLabel`；只处理非标准 `colors.title-text`；
4. `WinFrame::setColorProperty`（`src/WinFrame.cpp:456+`）已转发 `kTextHover/kTextPressed/kTextDisabled/kTextShadow*`，但 **normal `kText` 落到 Panel**，标题 Label 的 normal 文字色无入口；
5. 读回漂移：`m_titleFontSize` 默认 14、`m_titleTextColor` 默认白色，而构造出的 title-label 初始字号 `WINDOW_TITLE_HEIGHT-4`（26）、文字色 #DBDBDB；属性面板读回与标题实际值不一致。

## 2. 目标与非目标

**目标**

1. `parseWinFrame` 在 `create()` 前应用 `font{name,size}`、`font-size`（复用 `applyFontDecl`），由 WinFrame 转发到 title-label；
2. `colors.text`（四态）与 `colors.text-shadow`（四态）应用到 title-label；`colors.text.normal` 走 `kText`；
3. 保留 `colors.title-text` 兼容；两者并存时 `colors.text` 优先（旧布局单用 title-text 不受影响）；
4. 读回校准：`GetInt("font-size")` / `GetEnum("font")` / `GetColor("text")` 与 title-label 实际值一致；默认字段与构造初始值一致；
5. 不回归标题可见性/拖动/缩放/关闭/标题栏配色；不新增 ABI/JSON 键/schema 变更（键已存在）。

**非目标**

- 不实现 WinFrame `title-label` 内嵌组（CR20261203005 / M2）；
- 不把 `parseWinFrame` 全量改为 `parseCommonProperties`（visible/enabled/tooltip 等通用键的遗漏审计另议，避免本 CR 扩大行为变更）；
- 不改变 `colors.title-text` 的历史语义。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. M1 最小修复：`applyFontDecl` + `colors.text` 映射 + WinFrame `kText` 转发 + 读回校准 | 改动局部、键已存在、可独立验收 | **采用（本 CR）** |
| B. 直接接 `parseCommonProperties` | 一次性补齐所有通用键 | 可能改变 visible/enabled/tooltip 等既有 WinFrame 行为，风险大，另议 |
| C. WinFrame `title-label` 内嵌组（CR005 M2） | 统一样式入口 | M2 再做；本 CR 先修运行期丢失 |
| D. 只在设计器写 `GetPtr("title-label")` | 导出/重开仍丢失 | 不采用 |

## 4. 详细设计

### 4.1 解析顺序

`parseWinFrame` 在 `adoptContext` 之后、`setTitle`/`create()` 之前：

```cpp
applyFontDecl(std::static_pointer_cast<ControlImpl>(winFrame), j);   // font{name,size} + font-size
```

- `WinFrame::setEnumProperty(kFont)` / `setIntProperty(kFontSize)` 已转发 `m_titleLabel`；
- 由于 title-label 在构造期已存在（即使未 create），转发可立即写 caption 字体字段；create 补建后按字段渲染（配合 CR20261203001）。

### 4.2 文字色映射

`parseWinFrame` 的 colors 段增加：

```cpp
if (colors.contains(PropertyNames::kText))
    applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kText], PropertyNames::kText);
if (colors.contains(PropertyNames::kTextShadow))
    applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kTextShadow], PropertyNames::kTextShadow);
```

`WinFrame::setColorProperty/getColorProperty` 增加 normal 转发：

```cpp
if (strcmp(prop, PropertyNames::kText) == 0 && m_titleLabel) {
    m_titleLabel->setTextNormalStateColor(color); return 1;
}
// getter 返回 m_titleLabel 的 text normal（无 label 时回退字段）
```

- `applyColorGroupPerKey` 会按状态生成 `text` / `text.hover` / `text.pressed` / `text.disabled`，现有 WinFrame 转发覆盖后三者；
- `colors.title-text` 仍走 `kTitleText`（既有 `setTitleTextColor` 同步 normal）；
- 解析顺序：先处理 `title-text`（兼容），再处理 `text` → 两者并存时 `text` 覆盖 normal（旧布局不受影响）。

### 4.3 读回校准

- 构造函数：`m_titleFontSize = (int)ConstDef::WINDOW_TITLE_HEIGHT - 4`（与 Label 初始一致）；`m_titleTextColor` 在创建 title-label 后取 `m_titleLabel->getTextStateColor().getNormal()`（#DBDBDB），避免白/灰漂移；
- `getEnumProperty(kFont)` / `getIntProperty(kFontSize)` / `getColorProperty(kText/kTextShadow*)` 优先读 title-label 实际值，label 缺失时回退宿主字段；
- setter 继续双写字段 + label，保持 recreate 后一致。

### 4.4 评审实施确认（W1~W6）

- **W1**：`setColorProperty(kText)` 转发 title-label 时同步 `m_titleTextColor`；`GetColor("text")` 与 `GetColor("title-text")` 一致（T2g/T5c）。
- **W2**：构造 title-label 后立即同步 `m_titleTextColor` 与 `m_titleFontSize`（取 Label 实际字号 26），不等待首次 create。
- **W3**：`applyFontDecl` 在 `adoptContext` 后、`setTitle/create` 前执行；测试覆盖 create 前后与 setRect/recreate（T6）。
- **W4**：`font.size` 与顶层 `font-size` 并存时顶层优先（`applyFontDecl` 现有顺序）；补四态读回、text/title-text getter 一致性、关闭/拖动回归。
- **W5**：`getEnumProperty(kFont)`/`getIntProperty(kFontSize)` 优先读 title-label 实际值，未创建时回退宿主字段。
- **W6**：旧 `colors.title-text` 改为走 `applyColorGroupPerKey(winFrame, ..., kTitleText)`（normal→kTitleText 同步字段，其余状态转发 text 状态），补旧布局 getter 断言（T4）。

## 5. 测试计划

新增 `test_cr_winframe_title_style.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 布局 `font{name,size}` + `font-size` | title-label font/font-size 与布局一致；Get 读回一致 |
| T2 | `colors.text` 四态 | title-label text normal/hover/pressed/disabled 全部生效 |
| T3 | `colors.text-shadow` 四态 | title-label 阴影四态生效 |
| T4 | 旧布局仅 `colors.title-text` | 仍生效；与 `colors.text` 并存时 text 优先 |
| T5 | 默认布局（不写字体/颜色） | 默认值仍为 #DBDBDB/26；Get 与实际一致 |
| T6 | setRect/recreate、拖动/关闭 | 字体/颜色不丢；行为不回归 |
| T7 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED；Schema strict PASS |

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| `applyFontDecl` 影响 WinFrame 其它键 | 只调用 font 解析；不通读 common |
| `colors.text` 与 `title-text` 冲突 | 明确 text 优先，T4 覆盖 |
| 读回改造影响主题/显式回放 | getter 以 label 实际值为准，setter 双写；回归测试 |
| title-label 未创建时 getter | 回退宿主字段，不崩溃 |
| 主题写入 title-label（theme category） | 既有路径不变；显式布局值仍优先（现有显式回放） |

## 7. 交付

- 源码：`LayoutParser.cpp`（parseWinFrame）、`WinFrame.cpp/.h`（kText 转发 + 默认值/读回）；
- 测试；手册无需新增键（已有 font/font-size/colors.text）；
- 回归 + release + subModules 同步；清单「引擎」置 closed。

## 8. 评审关注点

1. 本 CR 仅做 M1（不接 parseCommonProperties）是否接受；
2. `colors.text` 与 `colors.title-text` 并存时“text 优先”是否接受；
3. 读回以 title-label 实际值为准是否接受（字段作为缓存）；
4. 是否要求同步提供 WinFrame `title-label` 内嵌组（本 CR 不做，CR005 M2）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-03 | 初版：确认 parseWinFrame 漏 applyFontDecl / colors.text，kText normal 未转发，读回默认漂移；M1 方案；测试 T1~T7；待评审 |
| v2 | 2026-12-03 | 评审通过；落实 W1~W6；实施并测试 19/19（含四态/getter/优先级/setRect） |
