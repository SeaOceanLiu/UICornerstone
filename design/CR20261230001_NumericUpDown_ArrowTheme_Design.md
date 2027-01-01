# CR20261230001 设计：NumericUpDown 箭头区/分隔线主题颜色显式属性化

> 状态：**设计 v2.5（2026-12-31；按设计器评审意见修订：严格颜色解析支持文档化 `#RGB`、定稿 Builder 方法、补 4 个主题文件集成口径与批次 PropertyNames 805；设计器评审后第 3 轮独立文档检视通过（无问题）；设计器快速确认复核通过（无阻塞）；用户批准实施；2027-01-01 引擎完成实施/测试/文档/schema/发布/子模块同步；独立代码检视第 3 轮通过（无问题）；设计器代码检视发现 CR20261230002 B1（ListView 滚轮范围）已修复并补回归测试（embedded 77/77、menu 38/38），非阻塞建议已处置；第 4 轮独立代码检视通过（无阻塞），2 项文档措辞/编号建议已修正；第 5 轮独立代码检视通过（无问题）；引擎项 closed；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过），设计器项 closed）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261230001（2026-12-30）；用户 2026-12-31 评审意见（箭头背景色/分隔线不得仅靠自动派生，须可显式配置）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261230001
> 类型：bug（主题颜色属性未接入绘制 + 箭头区背景/分隔线缺少显式可配置颜色属性；新增 4 个颜色属性键并同步 PropertyNames/schema/文档，不改 C ABI/Binding 函数形态；本批与 CR20261230002 合并后 PropertyNames 最终 805（本 CR +4、CR30002 -2））
> 约束：修改引擎仓库 `include/PropertyNames.h`（新增 4 个颜色键）、`include/NumericUpDown.h`（新增 4 个私有成员 + `NumericUpDownBuilder::setArrowStyleColors(...)` 公共便捷方法；不改既有公共方法签名）、`src/NumericUpDown.cpp`、`src/LayoutParser.cpp`（解析 7 键；与 CR30003 共享严格颜色解析辅助）、`src/ThemeStyle.cpp`（显式覆盖采集，支持字符串与 `{r,g,b,a}` 对象）、`docs/schema/declarative-ui.schema.json`、测试/布局/截图/文档/release；设计器仓库严格只读（发布交付仅按既有通道同步 `release/` 到设计器 `subModules/UICornerstone/`）；未经明确指示不 `git add/commit/push`。

## 1. 背景与需求要点

### 1.1 设计器现象

设计器明亮主题验收：属性面板/对话框 NumericUpDown 上下箭头仍在深灰默认块中（箭头区背景 `#373737`/像素 `(55,55,55)`，三角 `(180,180,180)`），与亮色输入框不协调。主题规则 `numeric-up-down` 已声明 `background` / `text-color` / `border-color` / `arrow` / `arrow-hover` / `arrow-pressed`（`layouts/designer_theme_light.json:136-143`），但箭头颜色无变化。

### 1.2 CR 需求要点（CR20261230001）

1. `NumericUpDown::draw()` 的上下三角色改取 `m_arrowColor` / `m_arrowHoverColor` / `m_arrowPressColor`（`arrow` / `arrow-hover` / `arrow-pressed` 已存在并已由主题通用颜色通道写入）；
2. 箭头区背景/分隔线支持主题/属性配置；亮色主题下应为浅色底/深色箭头，暗色不回归；
3. 保留按下/悬停状态、禁用态与 1px 分隔线绘制；
4. 单测/像素探针验证 `arrow` / `arrow-hover` / `arrow-pressed` 及暗/亮主题切换实际生效；亮色箭头区不再出现深灰默认块；三后端与既有 NumericUpDown 交互测试通过。

### 1.3 用户 2026-12-31 评审意见（v2.0 修订依据）

用户明确指出：**NUD 的箭头背景色和分隔线使用自动派生色不能确保让开发者满意**。因此 v2.0 **取消 v1.0–v1.5 的自动派生方案**，改为新增显式颜色属性键（与既有 `arrow`/`arrow-hover`/`arrow-pressed` 同风格），由主题/C ABI/Binding/JSON 布局直接设置；默认值为明确的固定常量（等于原硬编码常量，保证无主题/旧布局默认视觉不回归）；开发者与主题可精确控制每个颜色，不依赖任何隐藏派生公式。

## 2. 现状与根因（只读源码核对）

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/NumericUpDown.cpp:52-100` `NumericUpDown::draw()` | 箭头区背景使用 `ConstDef::NUMERICUPDOWN_ARROW_BG/_HOVER/_PRESS` 常量；上/下三角使用 `NUMERICUPDOWN_ARROW_COLOR/_HOVER/_PRESS_COLOR` 常量；竖/横分隔线使用 `NUMERICUPDOWN_SEPARATOR_COLOR` | 完全不读取成员 `m_arrowColor/m_arrowHoverColor/m_arrowPressColor`，主题 `arrow*` 属性无效；箭头区背景/分隔线无任何成员/属性可配 |
| `src/NumericUpDown.cpp:20-25, 283-288, 314-319` | 构造初始化 `m_arrowColor` 等；`setColorProperty`/`getColorProperty` 已支持 `kArrow`/`kArrowHover`/`kArrowPressed`；Builder 也设置成员 | 属性存储/读回通路完整，仅 draw 未消费成员 |
| `src/ConstDef.cpp:186-193` | 默认常量：BG `(45,45,45)`；ARROW_BG `(55,55,55)` / HOVER `(65,65,65)` / PRESS `(75,75,75)`；SEPARATOR `(40,40,40)`；ARROW `(180,180,180)` / HOVER `(255,255,255)` / PRESS `(220,220,220)` | 箭头区背景/分隔线为固定深灰常量，无主题/属性入口 |
| `src/ThemeStyle.cpp:768-770` `ThemeRuntime::applyValue` | 通用颜色兜底：`parseColorValue(value)` 成功 → `ctl->setColorProperty(key, color)`；`NumericUpDown::setColorProperty` 返回 1 | 新增颜色键可复用该通道；但 `captureExplicitFromJson` 的直接颜色采集列表需补 7 个 arrow* 键，否则布局显式值会被主题覆盖 |
| `src/LayoutParser.cpp:3006-3057` `parseNumericUpDown` | 未解析 `arrow`/`arrow-hover`/`arrow-pressed` 及任何箭头区颜色键；`docs/schema/declarative-ui.schema.json` `numeric-up-down` 仅引用 `colors-input`（background/border/text） | JSON 布局无法声明箭头/箭头区颜色；需同步 schema 属性与解析 |
| `docs/controls/numericupdown.html:57-59` | 用户手册列出 `arrow`/`arrow-hover`/`arrow-pressed` 颜色及默认值 | 手册声称的属性未在视觉生效；箭头区颜色未文档化 |
| `src/NumericUpDown.cpp:52-123,183-191` | 箭头区矩形 `{arrowLeft+2, dr.top+3, aw-5, dr.height-6}`，三角/横竖分隔线坐标固定；禁用时 `update()` 提前 return，`handleEvent()` 提前 return；`handleArrowPress()` 只置 `m_btnUpPressed/m_btnDownPressed`，不调用 `applyPressState`/`setState(Pressed)` | 禁用态可能保留旧 hover/press 标志，绘制也未区分禁用标志；按下态需按箭头标志直接切换颜色（不依赖基类 ControlState） |

根因：主题颜色属性系统只写入了 `m_arrowColor*` 成员，`draw()` 仍绑定 `ConstDef` 常量；箭头区底色与分隔线既无成员/属性键，也无法由主题/布局配置。

## 3. 目标与非目标

### 3.1 目标

- NumericUpDown 提供显式、可读回、可由主题/C ABI/Binding/JSON 布局设置的颜色属性：
  - 既有：`arrow` / `arrow-hover` / `arrow-pressed`（三角色）；
  - 新增：`arrow-bg` / `arrow-bg-hover` / `arrow-bg-pressed` / `arrow-separator`（箭头区背景三态色 + 分隔线色）；
- 默认值全部为明确常量（沿用历史硬编码值，无主题/旧布局默认逐像素不回归，且属性读回值确定、不随背景/主题自动变化）；
- 主题规则/布局 JSON/C ABI/Binding/C++ 属性设置后直接生效并精确读回；主题切换无需宿主刷新；布局显式值不被主题覆盖（显式覆盖契约）；
- 保留按下/悬停/禁用态、1px 分隔线几何与交互；
- 新增键同步 `PropertyNames.h`、`declarative-ui.schema.json`、`LayoutParser`、用户手册/属性速查/C ABI/Binding 示例与测试；本 CR 新增 4 键，**与 CR20261230002 同批交付时 CR30002 移除 `kScrollbarThickness`/`kJsonScrollBarThickness` 2 键，批次最终 PropertyNames 为 805**；发布时同步 `release/` 各副本 `PropertyNames.h` 并确认校验输出 `count=805`（本批；`check_release_headers.py` 以核心头为基准比对，不写死期望数量）。

### 3.2 非目标

- **不做任何自动派生/混合/亮度计算**（v1.x 的 blend/shade 公式全部废弃）；
- 不改变 NumericUpDown 布局/按钮宽度/命中区域/步进交互/值格式化/文本编辑行为；不改变箭头区矩形、三角与分隔线几何坐标；
- 不新增 C ABI/Binding 函数签名（通用 `SetColor/GetColor` 按新键名可用）；不改变既有 `arrow*` 键语义；
- 不扩展 ComboBox/ScrollBar 等其它控件的 arrow 行为（ComboBox 已按自身 arrow 属性实现）；
- 禁用态不新增独立 `arrow-disabled`/`arrow-bg-disabled` 键：沿用既有规则——禁用时三角用 `arrow`，箭头区背景用 `arrow-bg`，分隔线用 `arrow-separator`（忽略 hover/press 标志）；若后续评审认为需要禁用专属色，可另增键。

## 4. 方案设计与关键决策

### 4.1 颜色属性与默认值（全部显式常量）

| 属性键（PropertyNames 常量） | 作用 | 默认值（=原常量） | 默认 RGB |
|---|---|---|---|
| `arrow` (`kArrow`，已有) | 三角正常色；禁用态三角色 | `#B4B4B4FF` | `(180,180,180)` |
| `arrow-hover` (`kArrowHover`，已有) | 三角悬停色 | `#FFFFFFFF` | `(255,255,255)` |
| `arrow-pressed` (`kArrowPressed`，已有) | 三角按下色 | `#DCDCDCFF` | `(220,220,220)` |
| `arrow-bg` (`kArrowBg`，**新增**) | 箭头区背景正常色；禁用态箭头区背景 | `#373737FF` | `(55,55,55)` |
| `arrow-bg-hover` (`kArrowBgHover`，**新增**) | 箭头区背景悬停色 | `#414141FF` | `(65,65,65)` |
| `arrow-bg-pressed` (`kArrowBgPressed`，**新增**) | 箭头区背景按下色 | `#4B4B4BFF` | `(75,75,75)` |
| `arrow-separator` (`kArrowSeparator`，**新增**) | 竖/横 1px 分隔线颜色（所有状态/禁用同一色） | `#282828FF` | `(40,40,40)` |

- `PropertyNames.h` 新增 `kArrowBg="arrow-bg"`、`kArrowBgHover="arrow-bg-hover"`、`kArrowBgPressed="arrow-bg-pressed"`、`kArrowSeparator="arrow-separator"`（与现有 arrow 键风格一致；不新增其它别名）。设计器评审已确认不新增禁用专属键（禁用复用 `arrow-bg`/`arrow-separator`/`arrow`）。
- `NumericUpDown` 新增私有/受保护成员：`SColor m_arrowBgColor; SColor m_arrowBgHoverColor; SColor m_arrowBgPressColor; SColor m_arrowSeparatorColor;`；构造时用 `ConstDef::NUMERICUPDOWN_ARROW_BG/_HOVER/_PRESS`、`ConstDef::NUMERICUPDOWN_SEPARATOR_COLOR` 初始化（`ConstDef` 现有常量即默认值来源，无需新增）；`m_arrowColor` 等既有成员保持原初始化值。
- 这些颜色属性**没有隐式派生**：读回永远返回已存储值；主题/C ABI/Binding/JSON/Builder/代码设置精确覆盖；未设置时始终使用表中常量默认值。

### 4.2 绘制与状态规则

- `NumericUpDown::draw()` 全部颜色直接取成员：
  - 禁用（`!getEnable()` 或 `getState()==Disabled`）：
    - 箭头区背景 = `m_arrowBgColor`；
    - 分隔线 = `m_arrowSeparatorColor`；
    - 上/下三角 = `m_arrowColor`（禁用忽略 `m_btnUpPressed/m_btnDownPressed/m_arrowUpHovered/m_arrowDownHovered`）；
  - 正常：
    - 任一箭头按下（`m_btnUpPressed || m_btnDownPressed`）：箭头区背景 = `m_arrowBgPressColor`；
    - 否则任一箭头悬停（`m_arrowUpHovered || m_arrowDownHovered`）：箭头区背景 = `m_arrowBgHoverColor`；
    - 否则箭头区背景 = `m_arrowBgColor`；
    - 上/下三角各自独立：`m_btnUpPressed`→`m_arrowPressColor`、`m_arrowUpHovered`→`m_arrowHoverColor`、否则 `m_arrowColor`；下三角同理由 `m_btnDownPressed`/`m_arrowDownHovered` 决定（保持既有单侧独立状态）；
    - 分隔线（竖线 `arrowLeft, top+3..bottom-3` 与横线 `arrowLeft+4..right-4, cy`）= `m_arrowSeparatorColor`，始终 1px 绘制；
  - 状态优先级与旧版一致：按下覆盖悬停；禁用覆盖一切；箭头区矩形/三角/分隔线坐标与比例保持不变。
- `NumericUpDown::update()`：禁用时在提前 return 前清空 `m_btnUpPressed/m_btnDownPressed/m_arrowUpHovered/m_arrowDownHovered`，避免禁用期间保留 hover/press 色及重新启用后残影；`handleEvent` 既有禁用/只读守卫保持。
- 无任何 `blend`/`shade`/背景派生计算；删除 v1.x 设计中的匿名混合函数方案；所有字面量常量来自 `ConstDef` 或命名常量（如箭头区 inset/线段坐标沿用既有常量/表达式）。

### 4.3 属性系统与主题/JSON 接入

- `NumericUpDown::setColorProperty` 新增 4 键（直接写对应成员，返回 1）；`getColorProperty` 新增 4 键（返回成员当前值，返回 1）；非法颜色解析由上游通用通道处理；不改变既有 `arrow*` 键分支。
- **主题**：`ThemeRuntime::applyValue` 通用颜色兜底（`parseColorValue` → `ctl->setColorProperty`）天然支持 4 个新键；主题规则直接声明顶层键即可，例如：
  ```json
  { "selector": "numeric-up-down", "declarations": {
      "background": "var(--ds-field)", "text-color": "var(--ds-text)",
      "border-color": "var(--ds-line)", "border-visible": true, "border-radius": 5,
      "arrow": "var(--ds-muted)", "arrow-hover": "var(--ds-accent)", "arrow-pressed": "var(--ds-accent-pressed)",
      "arrow-bg": "var(--ds-panel-alt)", "arrow-bg-hover": "var(--ds-tab-hover)",
      "arrow-bg-pressed": "var(--ds-tab-selected)", "arrow-separator": "var(--ds-line)" } }
  ```
  - **注意**：新键与既有 `arrow`/`arrow-hover`/`arrow-pressed` 一样，必须在普通 `numeric-up-down` 规则中声明；`ThemeRuntime` 状态规则（`:hover`/`:pressed`/`:disabled`）目前只自动为 `background`/`border`/`text`/`text-shadow`（及 box-shadow 系列）映射状态后缀，若把 `arrow-bg` 等放进 `:disabled`/`:hover` 选择器会按同名键无条件应用造成覆盖；本 CR 明确新键为“常规定义 + 三态键分离”（`arrow-bg-hover`/`arrow-bg-pressed` 表示状态），不改变 ThemeRuntime 状态映射规则；文档写明该约束。
  - 主题切换后下一帧直接按新成员绘制，无需缓存/刷新。
  - 设计器亮/暗主题需在集成时补充新键声明（设计器仓库只读，由设计器会话更新）：亮色主题必须显式声明 `arrow-bg` 等为浅色系，否则新键默认仍为原深灰 `#373737`（不再自动随背景变化）。这是显式属性方案的预期前提（见 §9 依赖项）。
- **JSON 布局**：
  - `docs/schema/declarative-ui.schema.json` `numeric-up-down.properties` 新增 7 个颜色属性（顶层、`$ref: "#/$defs/color"`）：`arrow`、`arrow-hover`、`arrow-pressed`、`arrow-bg`、`arrow-bg-hover`、`arrow-bg-pressed`、`arrow-separator`，均带 `x-default`（表中 hex）与说明；保留原有 `colors`/`border-visible`/`font` 等字段；
  - `LayoutParser::parseNumericUpDown` 解析上述 7 个顶层键（字符串 `#RGB` / `#RRGGBB` / `#RRGGBBAA` 或 `{r,g,b,a}` 对象），使用返回成功/失败的严格颜色解析辅助函数（拟新增/暂名 `parseOptionalColor`；与 CR20261230003 的 `popup-bg` 共享同一严格解析辅助，仓库当前无该函数），仅在解析成功时调用 `setColorProperty`；非法/缺省记录 warn 并跳过，保持默认。**格式细则**：字符串须先校验以 `#` 开头且纯十六进制，长度仅允许 3 位（`#RGB`，逐位双写扩展为 `RRGGBB`，alpha=255）、6 位（`#RRGGBB`，alpha=255）或 8 位（`#RRGGBBAA`）；4 位 `#RGBA` 不在用户手册/声明式契约中，明确拒绝；校验通过后再按规则解析/调用 `SColor::fromHex`（`SColor::fromHex` 本身忽略 `#`、任意长度补零/截断，不能单独作为严格校验，且不处理 `#RGB` 双写）；对象须含整数 `r`/`g`/`b` 且各在 0..255，`a` 可缺省为 255（如出现须为 0..255 整数），非整数/越界/缺分量按非法跳过；不得直接使用失败时返回白色的 `parseColor` 写值；
  - `ThemeRuntime::captureExplicitFromJson` 将上述 7 个键加入显式颜色采集，并扩展采集逻辑使其同时支持字符串颜色与 `{r,g,b,a}` 对象（当前 `direct[]` 仅扫描 string，不能遗漏对象色），使布局显式声明的 arrow* 颜色（含对象形式）在主题应用/`replayExplicit` 后仍保留（符合项目“布局显式 > 主题”契约）；C ABI `SetColor` 已有 `recordExplicitColor`，Binding 复用 C ABI。
- **Builder/C++**：通用 `setColorProperty`/`setColor` 可用；**定稿新增** `NumericUpDownBuilder& setArrowStyleColors(SColor bg, SColor bgHover, SColor bgPress, SColor separator)` 公共便捷方法（仅设置 4 个新成员，不改既有 `setArrowColor`/公共方法签名；同步 `include/NumericUpDown.h`、释放头、`design/API_Mapping_Table.md` 与受保护/测试断言；Builder 是 C++ 头便捷封装，不改 C ABI/Binding 函数形态）；既有 `setArrowColor` 保持。
- **兼容性**：无主题/旧布局仅设置/不设置旧 `arrow*` 键时，默认颜色与原常量一致，像素不回归；新增键默认值固定，不会因主题 background 改变而自动变化；设计器亮色主题需新增声明（见 §9）。

### 4.4 关键边界行为表

| 场景 | 预期 |
|---|---|
| 无主题/默认值正常 | 箭头区背景 `(55,55,55)`、三角 `(180,180,180)`、分隔线 `(40,40,40)`（与旧版一致，alpha 255） |
| 无主题/默认值悬停/按下 | 悬停背景 `(65,65,65)` + 三角 `(255,255,255)`；按下背景 `(75,75,75)` + 三角 `(220,220,220)`；分隔线 `(40,40,40)` |
| 主题显式声明 7 键（亮色） | 箭头区背景/悬停/按下/分隔线/三角严格等于主题声明值（无混合/派生偏差）；亮色主题不再出现旧深灰（由主题声明浅色值保证） |
| 只改 `arrow-bg*` 不改 `arrow*` | 箭头区背景/分隔线按新键；三角仍默认/旧主题 arrow 色 |
| 只改 `arrow-bg` 不改 hover/pressed | normal/禁用背景=`arrow-bg`；悬停/按下仍用各自默认或已设的 `arrow-bg-hover`/`arrow-bg-pressed`（不回退派生） |
| 禁用态（含主题 `numeric-up-down:disabled` 只改 background/text/border） | 忽略 hover/press 标志；箭头区背景=`arrow-bg` 当前值、三角=`arrow` 当前值、分隔线=`arrow-separator` 当前值；不自动取 disabled background 派生 |
| 运行期主题切换 / SetColor | 下一帧严格按当前 7 个成员绘制，无缓存旧色 |
| 布局 JSON 显式声明 + 主题同时声明 | 布局显式值经 `captureExplicitFromJson`/`replayExplicit` 优先保留；未声明键由主题规则或默认值决定 |
| 悬停单侧/按下单侧 | 对应侧三角取悬停/按色；另一侧按自身 hover/正常；箭头区背景按整体按下>悬停>正常优先 |
| 非法颜色解析/透明色 | alpha 原样使用（填充分隔线/矩形按成员 alpha，不再沿用背景 alpha）；不崩溃/不除零 |
| 缩放/不同 button-width/几何 | 箭头区矩形/三角/线坐标公式不变；像素采样按缩放换算 |

## 5. 影响范围与代码改动清单（实施阶段）

| 文件 | 改动 |
|---|---|
| `include/PropertyNames.h` | 新增 `kArrowBg`/`kArrowBgHover`/`kArrowBgPressed`/`kArrowSeparator` 4 个颜色键（本批合并 CR30002 移除 2 键后最终 805；CR30001 +4、CR30002 -2） |
| `include/NumericUpDown.h` | 新增 4 个 SColor 私有成员；`NumericUpDownBuilder::setArrowStyleColors(SColor, SColor, SColor, SColor)` 公共方法声明；不改既有公共方法签名 |
| `src/NumericUpDown.cpp` | 构造初始化 4 新成员；`draw()` 全部直接使用 7 个成员色（无派生公式）；`setColorProperty/getColorProperty` 支持 4 新键；`update()` 禁用清瞬时标志；`NumericUpDownBuilder::setArrowStyleColors` 实现；箭头几何/交互不变 |
| `src/LayoutParser.cpp` | `parseNumericUpDown` 解析 7 个顶层颜色键（`arrow`/`arrow-hover`/`arrow-pressed`/`arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator`；严格解析支持 `#RGB`/`#RRGGBB`/`#RRGGBBAA` 与 `{r,g,b,a}` 对象，失败跳过保留默认；与 CR30003 共享辅助）→ `setColorProperty` |
| `src/ThemeStyle.cpp` | `captureExplicitFromJson` 采集列表加入上述 7 键并支持字符串与 `{r,g,b,a}` 对象（保障布局显式不被主题覆盖）；主题通用颜色兜底自动支持新键，无需改状态映射 |
| `docs/schema/declarative-ui.schema.json` | `numeric-up-down.properties` 新增 7 个颜色字段、`$ref: color`、`x-default` 与说明 |
| `test/CMakeLists.txt` / `test/test_cr_numericupdown_arrow_theme.cpp`（新） | 注册新像素探针，覆盖 §6.2（按新显式属性方案重写） |
| `test/test_numericupdown.cpp`、`test/test_property_cabi.cpp`、`test/test_cr_placeholder_color.cpp`、`test/test_release_binding_probe.cpp` | 扩展默认值/7 键回环/JSON 显式+主题优先级/像素断言；Builder `setArrowStyleColors` 断言；检查 PropertyNames 计数相关断言（批次 803→805） |
| `docs/controls/numericupdown.html`、`docs/appendix/{properties,declarative-syntax,binding,capi}.html` | 属性表补 4 新键与默认值，7 键支持主题/JSON/CABI/Binding 说明；状态规则注意；示例与截图 |
| `layouts/` + `testing_scripts/shot_layouts/` + `docs/assets/controls/` | 新增亮/暗主题布局（显式声明 7 键）与对比截图（§7） |
| `design/NumericUpDown_Design.md`、`design/API_Mapping_Table.md`、`README.md` | 同步颜色属性/默认值/测试计数（实施后） |
| `tools/` / `release/` / 设计器 `subModules/UICornerstone/` | 重新构建 validator/schema/release；用 `check_release_headers.py --fix` 同步 release 各副本 `PropertyNames.h` 并确认本批输出 `count=805` / PASS（脚本以核心头为基准比对，无硬编码期望数量；本批 805）；按既有通道同步子模块（保留 `.git`/`LICENSE`/`README.md`） |

不修改：`include/UICornerstoneAPI.h`、`binding/include/UICornerstone.h`（无新增函数/签名）；`include/ConstDef.h`（复用既有默认常量）。

## 6. 自动化测试与验收计划

### 6.1 属性/主题/JSON 断言

1. **默认值**：新表 7 键初始 `getColorProperty` 分别返回 `(180,180,180,255)`/`(255,255,255,255)`/`(220,220,220,255)`/`(55,55,55,255)`/`(65,65,65,255)`/`(75,75,75,255)`/`(40,40,40,255)`；`setColorProperty`/`getColorProperty` 逐键回环（C++/C ABI `SetColor/GetColor`/Binding `SetColor/GetColor` 三入口）；Builder `setArrowStyleColors` 设置 4 新键后读回正确且不影响 3 个 arrow 键；
2. **主题规则**：加载含 `numeric-up-down` 顶层 7 键声明的亮/暗主题，`ApplyTheme`/`SetThemeVariant` 后读回 7 值一一等于声明值；切换另一组主题后更新；`numeric-up-down` 只声明部分新键时其余保持默认或上次主题值（ThemeRuntime 既有未声明不重置语义，测试记录）；
3. **显式优先**：布局 JSON 顶层设置 7 键（字符串 `#RGB`/`#RRGGBB`/`#RRGGBBAA` 与 `{r,g,b,a}` 对象形式分别覆盖）+ 主题 `numeric-up-down` 声明不同值 → 读回/像素为布局显式值（`captureExplicitFromJson`/`replayExplicit` 对字符串与对象形式均生效；与 CR30003 共用同一显式采集辅助）；C ABI/API 设置显式值 + 主题切换 → 显式值保留；
4. **JSON 解析与 schema**：布局 JSON 含 7 个顶层颜色键（字符串 `#RGB`（如 `#F00` → `#FF0000FF`）、`#RRGGBB`、`#RRGGBBAA` 与 `{r,g,b,a}` 对象至少各一例）创建 NumericUpDown 后读回正确；明确测试 4 位 `#RGBA`（如 `#0F08`）与非法字符串（如 `#ZZZZZZ`）/缺分量对象/越界分量在运行期解析失败记录 warn 并跳过、保持默认而非改白；`validate_layout --strict` 校验新布局通过；非法类型/未知字段 strict 拒绝；嵌套 `colors` 未扩展、不冲突；
5. **状态/禁用**：`enabled=false` 后模拟既有 hover/press 标志或事件确认绘制使用 `arrow-bg`/`arrow-separator`/`arrow` 且不越权高亮；恢复 enabled 后无残影；`update()` 清标志断言；
6. **既有回归**：`test_numericupdown` 交互/值/键盘/步进/C 回调全部通过；placeholder/undo/undo-cabi/fromsource 涉及 NUD 的测试通过。

### 6.2 像素探针（`test/test_cr_numericupdown_arrow_theme.cpp`，按 v2.0 重写）

- 统一窗口尺寸/背景/字体/缩放；构造 NumericUpDown（bench/C ABI），`CaptureControl`/`CaptureRect` 读像素；采样箭头区背景中心（避开三角/分隔线）、上/下三角内部、竖/横分隔线、输入区；断言精确 RGB（±1 容差）；`auto=5` + shell `timeout`；运行矩阵 SDL3/SFML/raylib Debug/Release 六组合 + `test_release_binding_probe` SDL3 Debug/Release + 全量 SDL3 Debug 回归。
- 用例至少覆盖：
  1. **默认暗色基线**：无主题/默认值；normal 背景 `(55,55,55)`/三角 `(180,180,180)`/分隔线 `(40,40,40)`；悬停上/下箭头分别验证三角 `(255,255,255)` 与背景 `(65,65,65)`；按下验证三角 `(220,220,220)` 与背景 `(75,75,75)`；通过事件注入或观测状态；分隔线 1px 位置/坐标与旧版一致；
  2. **显式主题 7 键**：主题为每键指定高区分度纯色（如 `arrow=#FF0000FF`、`arrow-hover=#00FF00FF`、`arrow-pressed=#0000FFFF`、`arrow-bg=#F0F4F8FF`、`arrow-bg-hover=#E0E8F0FF`、`arrow-bg-pressed=#D0DCE8FF`、`arrow-separator=#123456FF`）；分别断言 normal/hover/pressed 下背景/三角/分隔线精确等于声明值（验证不混合/不派生、未悬停侧不串色）；
  3. **部分键覆盖**：仅声明 `arrow-bg`、不改 `arrow-bg-hover`/`arrow-bg-pressed`，断言 normal/禁用用新 `arrow-bg` 而 hover/pressed 仍为默认 `(65,65,65)`/`(75,75,75)`（无派生）；仅改 `arrow-separator` 时线段为精确值；
  4. **亮/暗主题切换**：同一实例亮↔暗（`ApplyTheme`）逐次断言 7 色同步更新、无缓存旧色；显式布局 JSON 值 + 主题竞争时像素为显式值；
  5. **禁用态**：`enabled=false` + 自定义 `arrow-bg`/`arrow-separator`/`arrow`，断言箭头区背景=arrow-bg、分隔线=arrow-separator、三角=arrow（非 hover/press 色），悬停/按下事件不改变像素；恢复 enabled 后 hover 正常；
  6. **几何/缩放/三入口**：不同 `button-width`、缩放 ×1/×1.5 下采样坐标换算正确且颜色精确；C++ 属性、C ABI `SetColor`、C ABI `ApplyTheme`、JSON 布局、Binding 往返覆盖；alpha 边界（如半透明 `#RRGGBB80`）按成员 alpha 绘制不崩溃；
  7. **设计器主题**：在测试内用自定义亮/暗主题显式声明 7 键（覆盖 `layouts/designer_theme*.json` 对应规则在集成后应补充的新键值）验证 7 色精确生效；不假设任何自动派生值（设计器主题规则更新由设计器侧联调完成，见 §9）。

### 6.3 回归与发布

- `test_numericupdown`/`test_cr_placeholder_color`/`test_cr_edit_undo_redo*`/`test_cr_code_editor_large_selection`/`test_fromsource_cabi` 等涉及 NumericUpDown 的测试回归通过；tools `ctest` 79/79 + 新增布局 strict 通过（ctest 项数按实际新增布局调整说明）；三后端六组合通过；
- `make_release.bat` 更新 `release/`；本批最终 `PropertyNames` 805（CR30001 新增 4 键；CR30002 同批移除 2 键），同步所有导出头/副本（`check_release_headers.py --fix` 后核对输出 `count=805` 且 PASS；脚本以 `include/PropertyNames.h` 为基准比对，不硬编码期望数量）；仅经既有通道同步设计器 `subModules/UICornerstone/` 并记录差异/哈希；requirements 登记引擎 closed。

## 7. 用户手册、示例与截图计划

- `docs/controls/numericupdown.html`：
  - 属性表新增 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator`（Color，默认值表 §4.1），既有 `arrow*` 说明补“绘制生效且支持 JSON/主题/C ABI/Binding”；
  - 说明所有箭头/箭头区/分隔线颜色均为显式属性（无自动派生）；三态优先级（按下>悬停>正常；左右箭头独立）；禁用态使用 `arrow`/`arrow-bg`/`arrow-separator` 并忽略悬停/按下；主题中直接声明顶层键，避免把新键放进 `:hover/:pressed/:disabled` 状态规则（状态由 `arrow-bg-hover`/`arrow-bg-pressed` 表达）；布局 JSON/主题/CABI/Binding 示例；
  - 说明设计器亮色主题需要在 `numeric-up-down` 主题规则中补充 4 个新键（否则默认仍为深灰常量）。
- 截图（实际引擎渲染，统一窗口/背景/字体/缩放；可复现布局入库）：
  - 保留 `numericupdown-overview.png`；新增 `numericupdown-arrow-light.png` / `numericupdown-arrow-dark.png` 对比（同布局仅主题 JSON 差异：亮/暗主题均显式声明 7 键，如亮 `background=#FFFFFF`、`arrow=#5B6478`、`arrow-bg=#F2F5F9`、`arrow-bg-hover=#E5EBF2`、`arrow-bg-pressed=#D7E0EB`、`arrow-separator=#C9D2DD`；暗色对应既有暗色系），以及可选 `numericupdown-arrow-states.png`（normal/hover/pressed 对比）；
  - 可复现布局 `layouts/cr_numericupdown_arrow_light.json` / `layouts/cr_numericupdown_arrow_dark.json`（显式设置 7 键的内嵌主题/布局）与生成命令写入 `docs/assets/controls/README.md`、`testing_scripts/shot_layouts/README.md`；`manual_shots` 生成转 PNG；`validate_layout --strict` 通过。
- `docs/appendix/properties.html`/`declarative-syntax.html`/`binding.html`/`capi.html` 同步 7 键属性/JSON 示例/通用 SetColor 示例；`design/NumericUpDown_Design.md` 同步属性表与状态规则；`design/API_Mapping_Table.md` 登记新增 4 键（无新 ABI 函数）与 PropertyNames 805；`README.md` 测试计数；示例 DLL/布局可运行性：手册 JSON 与 `layouts/cr_numericupdown_arrow_*.json` 逐键一致，`validate_layout --strict` 通过。

## 8. 验收对照

| CR 验收点 / 用户意见 | 设计对应 | 验证 |
|---|---|---|
| 三角取 `m_arrowColor/m_arrowHoverColor/m_arrowPressColor` | §4.1/4.2 | §6.1/6.2 三态属性与像素 |
| 箭头区背景/分隔线主题生效且**可由开发者显式配置**（不依赖自动派生） | §4.1 4 个新显式键 + 默认常量 + §4.2 直接取成员 | §6.1 7 键回环/主题/JSON、§6.2 精确像素与部分覆盖 |
| 亮色不再深灰默认块、暗色不回归 | 亮/暗主题显式声明新键；无主题默认=旧常量 | §6.2 主题 7 键精确值 + 默认暗色基线；设计器主题集成补充新键（§9） |
| 保留悬停/按下/禁用态/1px 分隔线 | §4.2 状态优先级/禁用规则、几何不变 | §6.2 状态/禁用/几何用例 |
| 主题切换、JSON/CABI/Binding 生效；布局显式优先 | §4.3 通用通道 + captureExplicitFromJson 7 键 | §6.1/6.2 切换/显式覆盖/三入口 |
| 同步 PropertyNames/schema/文档；无新增 ABI/Binding 函数签名 | §5 清单、PropertyNames 805、schema 7 属性 | `check_release_headers.py` 以核心头为基准比对/同步 PASS（count=805）；`validate_layout --strict` PASS |
| 三后端与既有交互不回归 | §6.3 | 六组合 + 全量回归 + tools |

## 9. 设计器评审确认与剩余风险

1. **新键命名与数量（已确认）**：设计器确认新增 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator` 4 键、`arrow-separator` 复用于竖/横线、不新增禁用专属键（禁用复用 `arrow-bg`/`arrow-separator`/`arrow`）；本批最终 PropertyNames 805（CR30001 +4、CR30002 -2）。
2. **设计器主题需同步补新键（已确认集成范围）**：引擎不再自动派生，设计器集成时需在**四个主题文件**（`layouts/designer_theme_light.json`、`layouts/designer_theme.json`、`themes/theme_light.json`、`themes/theme_dark.json`）的 `numeric-up-down` 规则显式补充 `arrow-bg*`/`arrow-separator`（亮/暗按目标配色），并刷新相关手册/截图与 `auto=2` 主题契约断言；若希望不改主题仍自动适配，只能由设计器主题显式声明变量默认值/补齐新键，或在未来另行评审新需求；本 CR 不提供自动派生回退。
3. **状态规则限制（保持不变）**：新键为普通顶层主题键，不通过 `:hover/:pressed/:disabled` 状态选择器映射（由 `arrow-bg-hover`/`arrow-bg-pressed` 表达悬停/按下，禁用复用 `arrow-bg`/`arrow-separator`）；若设计器需要 `numeric-up-down:disabled { arrow-bg: ... }` 语义，需另行扩展 ThemeRuntime 状态映射（本 CR 不做，避免改变通用主题语义）。
4. **默认值与严格颜色解析（已确认）**：默认值严格采用旧常量 `(55,55,55)/(65,65,65)/(75,75,75)/(40,40,40)` 及三角 `(180,180,180)/(255,255,255)/(220,220,220)`；严格解析支持用户手册声明的 `#RGB`/`#RRGGBB`/`#RRGGBBAA` 与 `{r,g,b,a}` 对象（`#RGB` 逐位双写；4 位 `#RGBA` 不在契约内、按非法跳过）；与 CR30003 复用同一严格颜色解析/显式采集辅助。
5. **Builder 方法与历史检视**：`NumericUpDownBuilder::setArrowStyleColors(...)` 已定稿加入（公共 C++ 便捷方法，不改 C ABI/Binding）；`v2.0–v2.4` 检视记录保留在 §11；v2.5 按设计器评审意见修订，设计器快速确认复核通过（无阻塞）；待用户评审；未实施。

## 10. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0–v1.5 | 2026-12-31 | v1.x 自动派生方案设计、独立文档检视第 1–5 轮整改与通过记录（见 §11）；v1.5 后用户评审提出显式配置要求；未实施。 |
| v2.0 | 2026-12-31 | 按用户 2026-12-31 意见全面修订：取消自动派生，新增 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator` 显式颜色属性（默认=旧常量）；draw 直接取成员；主题/JSON/CABI/Binding 支持；同步 PropertyNames(805，本批合并)/schema/解析/显式覆盖/文档/测试/发布计划；重新提交独立文档检视与设计器/用户评审；未实施。 |
| v2.1 | 2026-12-31 | 吸收第 6 轮独立文档检视整改（v2.0 检视结论：CR30001 无阻塞，但须修正事实/示例/边界表述）：①主题示例 `--ds-field-alt` 改为既有变量 `--ds-panel-alt`；②`LayoutParser::parseNumericUpDown` 改为严格颜色解析（`SColor::fromHex`/对象字段校验，失败跳过保留默认，不直接使用失败返回白色的 `parseColor`）；③`captureExplicitFromJson` 7 键同时支持字符串与 `{r,g,b,a}` 对象，并补显式优先/非法颜色测试断言；④删除 §9“退回自动派生”表述，明确显式主题声明是唯一配套；⑤`check_release_headers.py` 改为以核心头为基准同步/确认 count=805（本批合并），不写成脚本硬编码期望值；⑥修正 `NumericUpDown.cpp`/`LayoutParser.cpp` 行号；待第 7 轮全新独立文档检视与设计器/用户评审；未实施。 |
| v2.2 | 2026-12-31 | 第 7 轮独立文档检视结论通过（无阻塞）；吸收非阻塞事实性订正（不改变技术方案）：①`LayoutParser.cpp` `parseNumericUpDown` 行号改 `3006-3057`；②严格颜色解析细则明确字符串须 `#`+6/8 位十六进制（先校验再 `fromHex`，不单独依赖 `fromHex`），对象 `r/g/b` 整数 0..255、`a` 缺省 255，非法/越界跳过保留默认；③第 6 轮记录项数措辞改“若干项”；待第 8 轮独立文档检视复核与设计器/用户评审；未实施。 |
| v2.3 | 2026-12-31 | 第 8 轮独立文档检视结论通过（无阻塞）；吸收 3 项非阻塞记录/措辞订正（不改变技术方案）：①`parseOptionalColor` 明确为拟新增/暂名严格颜色解析辅助函数（仓库当前无此名）；②第 6 轮记录项数措辞“若干项”同步 requirements/history；③设计文档/镜像检视记录其余文字与本轮结果对齐；待第 9 轮独立文档检视复核与设计器/用户评审；未实施。 |
| v2.4 | 2026-12-31 | 第 9 轮独立文档检视结论通过（无阻塞）；吸收 2 项非阻塞版本记录一致性措辞订正（不改变技术方案）：①§9 第 2 条改“v2.0–v2.4（v2.x）”不提供自动派生回退；②§9 第 5 条补记 v2.3/v2.4 版本链并指向第 10 轮复核；待第 10 轮独立文档检视复核与设计器/用户评审；未实施。 |
| v2.5 | 2026-12-31 | 按设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md`）修订：①严格颜色解析支持文档化的 `#RGB`（逐位双写）并保留 `#RRGGBB`/`#RRGGBBAA`/`{r,g,b,a}`，明确拒绝 4 位 `#RGBA`，与 CR30003 共用解析/显式采集辅助；②定稿 `NumericUpDownBuilder::setArrowStyleColors(...)` 公共方法并同步头文件/API 映射/测试；③§9 记录设计器确认（不新增禁用键/四主题文件集成/批次 805）；④全文档 PropertyNames 计数统一为批次最终 805（CR30001 +4、CR30002 -2）；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。 |

## 11. 独立文档检视记录

- **第 1–5 轮独立文档检视（2026-12-31，v1.x 自动派生方案）**：第 1 轮有阻塞（暗色主题基线矛盾、按下态背景映射）、第 2 轮有阻塞（设计器暗色真实值用例缺失）、第 3 轮有阻塞（全局过期占位行）、第 4 轮有阻塞（CR31001 记录/CR30004 chrome）、第 5 轮 **通过（无阻塞）**；详细整改见历史版本记录（本文件历史修订记录 v1.0–v1.5 与 requirements/history）。v2.0 因用户评审意见更换技术方案，上述通过结论不适用于 v2.x。
- **第 6 轮独立文档检视（2026-12-31，全新只读会话，v2.0）**：结论 **无阻塞**（另若干项必须整改的事实/示例/边界问题）：①主题示例 `--ds-field-alt` 未在设计器主题定义；②`parseColor` 非法输入返回白色，与“非法不改默认”口径不符；③`captureExplicitFromJson` 仅扫描字符串，未覆盖 `{r,g,b,a}` 对象显式色；④§9 仍保留“退回自动派生”旧选项，另 `check_release_headers.py` 机制描述与行号需校正。已全部在 v2.1 整改（见修订记录）；待第 7 轮全新独立只读文档检视与设计器/用户评审；未实施。
- **第 7 轮独立文档检视（2026-12-31，全新只读会话，v2.1）**：结论 **通过（无阻塞）**；非阻塞事实性建议：`LayoutParser.cpp` 行号 `3006-3057`、严格颜色解析需明确 `#RRGGBB[AA]` 格式预校验（`SColor::fromHex` 自身不严格）及对象分量范围、第 6 轮记录项数措辞；已全部在 v2.2 订正；待第 8 轮全新独立只读文档检视复核与设计器/用户评审；未实施。
- **第 8 轮独立文档检视（2026-12-31，全新只读会话，v2.2）**：结论 **通过（无阻塞）**；仅 3 处非阻塞记录/措辞一致性建议：`parseOptionalColor` 明确为拟新增/暂名函数、第 6 轮“若干项”措辞同步 requirements/history、CR30002 第 7 轮记录使用无关决策点编号/省略编号的措辞；已在 v2.3 订正；待第 9 轮全新独立只读文档检视复核与设计器/用户评审；未实施。
- **第 9 轮独立文档检视（2026-12-31，全新只读会话，v2.3）**：结论 **通过（无阻塞）**；仅 2 处非阻塞版本记录一致性措辞：§9 第 5 条漏列 v2.3/第 8 轮订正、§9 第 2 条“v2.0/v2.1”范围过期；已在 v2.4 订正；待第 10 轮全新独立只读文档检视复核与设计器/用户评审；未实施。
- **第 10 轮独立文档检视（2026-12-31，全新只读会话，v2.4）**：结论 **通过（无问题）**；无阻塞、无遗留问题或明显错别字；可提交设计器与用户评审；未实施。
- **设计器评审（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md`）**：需修订（1 阻塞：严格颜色解析拒绝契约化的 `#RGB`；非阻塞：4 个主题文件集成口径、定稿 Builder `setArrowStyleColors`、跨文档 PropertyNames 批次 805）。已按上述意见修订为 v2.5（见修订记录）；待设计器快速确认复核；未实施。
- **设计器评审后第 1 轮独立文档检视（2026-12-31，全新只读会话，v2.5）**：结论 **通过（无阻塞）**；未发现阻塞级事实/内部矛盾，5 份文档评审意见均已落实；另指出 5 项非阻塞事实/笔误（跨 CR30002/CR31001 主题 class `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`、CR30002 `现实无`→`现状无`、CR31001 `角落属性`→`圆角属性`、CR30003 设计器主题行号 144-146/205-207、CR30003 §6.2 补对象形式像素说明），已在本轮同版本修正；待第 2 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 2 轮独立文档检视（2026-12-31，全新只读会话，v2.5）**：结论 **通过（无阻塞）**；设计器评审全部要求已落实，未发现阻塞级事实/内部矛盾；另指出 CR30002 两处编辑残留（`SetFloat("thickness"/"thickness")` 重复键、`见 v2.4 审计` 过期引用），已在同版本修正；待第 3 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 3 轮独立文档检视（2026-12-31，全新只读会话，v2.5）**：结论 **通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实，无阻塞级事实错误、内部矛盾或版本/状态/记录不一致；可提交设计器快速确认与用户评审；未实施。
- **设计器快速确认复核（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md` §十）**：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见，可提交用户评审后启动实施；本 CR 设计内容无变更；待用户评审；未实施。

## 实施与验证记录（2027-01-01）

- 用户批准实施；按 v2.5 完成：新增 `include/StrictColor.h`（严格解析 `#RGB` 逐位双写 / `#RRGGBB` / `#RRGGBBAA` / `{r,g,b,a}` 对象，拒绝 4 位 `#RGBA` 与非法/越界值）；`include/PropertyNames.h` 新增 `kArrowBg`/`kArrowBgHover`/`kArrowBgPressed`/`kArrowSeparator`（批次最终 805）；`NumericUpDown` 新增 4 个显式颜色成员、7 键 `set/getColorProperty`、`draw()` 直接取成员（禁用忽略瞬时态）、`update()` 禁用清标志、`NumericUpDownBuilder::setArrowStyleColors(bg,bgHover,bgPress,separator)`；`LayoutParser::parseNumericUpDown` 严格解析 7 键（失败 warn 跳过保留默认）；`ThemeRuntime::captureExplicitFromJson` 7 键支持字符串与对象形式（共享 StrictColor，避免非法 `#RGBA` 被误采集）；`docs/schema/declarative-ui.schema.json` `numeric-up-down` 新增 7 个颜色字段（`$ref:#/$defs/color` + `x-default`）；LayoutValidator/ComponentValidation 颜色值接受 `#RGB`。
- 测试：新增 `test/test_cr_numericupdown_arrow_theme.cpp`（14/14，覆盖 7 键严格解析默认/对象/非法拒绝、Builder、主题、布局显式优先、C ABI SetColor 显式保持、悬停/禁用箭头区像素状态）；新增布局 `layouts/cr_numericupdown_arrow_theme.json`（validated strict PASS）；既有 `test_numericupdown`、`test_cr_placeholder_color`、`test_cr_edit_undo_redo` 等回归通过。
- 文档/截图：`docs/controls/numericupdown.html`、`docs/appendix/properties.html`/`declarative-syntax.html`/`binding.html`/`capi.html`、`design/API_Mapping_Table.md`、`design/CABI_Property_Design.md` 同步；实际引擎截图 `docs/assets/controls/numericupdown-arrow-theme.png` 及可复现布局/README 已入库。
- 验证：SDL3 Debug 全量回归 105 OK / 0 FAILED；tools ctest Debug/Release 84/84；`make_release` 三后端 Release DLL + `release/` 同步设计器 `subModules/UICornerstone`（保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py --submodule-root` core/release/submodule 全部 `count=805` PASS；release `UICornerstone.dll` md5 `cef1629f1103ba507aa7b43dd38c1463` 与子模块一致。
- 独立代码检视：第 1 轮（2027-01-01，全新独立只读会话）结论 **通过（无阻塞）**，提出非阻塞项 F1–F7；本 CR 相关整改：
  - F1 `SColor::fromHex` `#RGB` 双写、`StrictColor::component` 无符号分量健壮性、`LayoutParser::parseColor` 统一严格解析、validator 颜色对象 `a` 校验。
  - F5 `test_cr_numericupdown_arrow_theme` 增至 14/14（新增悬停箭头区背景 `#141E28`/禁用回退 `#111213` 像素状态）；F6 手册 3+4 键与 schema `#RGB` 描述、内部设计文档实施同步说明。
  - F1 严格颜色解析/校验统一：`SColor::fromHex` 3 位 `#RGB` 改逐位双写；`EmbeddedConfig`/`ThemeStyle` 颜色值与 `LayoutParser` `box-shadow`/`parseColor` 统一走 `StrictColor`（拒绝 `#RGBA`/非法分量）；`LayoutValidator`/`ComponentValidation` 颜色对象校验 `r/g/b`/可选 `a` 为 0..255 整数并拒绝越界。
  - F5/F6 测试与文档：测试计数/覆盖、README/设计实施记录与手册/schema 描述已按实际覆盖订正（`numericupdown.html` 箭头 3+4 键、schema `#RGB`、内部设计文档实施同步说明）；validator 负例夹具补充 `#RGBA` 与对象 `a` 类型/越界。
  - F7 残余：ComboBox 重建保留滚动偏移已修；TreeView `scaleX` 横条占位既有问题、UIContext 过期弱引用清理、LayoutParser warning 按次去重登记为后续低优先级，不在本批改动范围。
  - 修复后复测：`test_cr_numericupdown_arrow_theme` 14/14；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端并同步 `release/`/子模块，`check_release_headers.py --submodule-root` PASS 805，release/子模块 `UICornerstone.dll` md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
  - 独立代码检视第 2 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；核验 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）均符合事实；非阻塞建议 4 项已处置：requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>`（Release 重建并重同步验证）、`make_release` 既有批处理回显噪声记录。
  - 独立代码检视第 3 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留。
- 设计器代码检视整改记录（2027-01-01）：
  - 设计器检视确认本 CR 通过（严格颜色解析/7 色键/Builder/schema/测试均通过）；无源码变更。
  - 设计器代码检视（2027-01-01，`D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 **1 项阻塞（CR20261230002 B1）**，其余 CR 通过；非阻塞建议若干。共性处置：
    - ThemeStyle `applySubtree` 保存/恢复 `m_cssFontName/m_cssFontSize/m_cssTextNormal` 增加 try/catch 异常安全恢复（`src/ThemeStyle.cpp`）；
    - 全量 Debug 回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`），tools ctest Debug/Release 84/84；`make_release` 重建三后端并同步 `release/`/设计器子模块，最终哈希 `UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`），headers 805 PASS；
  - 独立代码检视第 4 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；确认 B1 修复与 6 组滚轮回归断言有效（旧实现会失败）、非阻塞处置落实、测试计数 77/77 与 38/38、release 哈希/同步/headers/docs 一致；2 项非阻塞文档事实/措辞建议已修正：ListView 行子控件措辞精确化（越出数据视口或与滚动条带相交整体隐藏、对滚动条带非裁剪、跨表头边界由数据区裁剪显示）与 CR30002 非阻塞编号 `#4 ComboBox`；同步 `release/docs` 与设计器 submodule docs（199 文件零差异）。
  - 设计器交付复检/集成复验（2027-01-01，设计器 Temp 清单记录）：**通过（无阻塞）**；四主题文件补 7 个箭头颜色键并 auto=2 视觉/运行时读回 7 色验证；设计器同步新交付物后 Debug/Release 重建零警告，auto=2 **1736/0**、auto=1/auto=3 通过，发布包重打包通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`）；设计器项 closed。
  - 独立代码检视第 5 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、`docs/`/`release/docs/`（199 文件）与 `release/`/设计器 submodule（除边界 3 项外 306 文件）零差异、`docs/schema`/`release/tools/schema` 一致、headers 805 PASS、最终 Release 哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 测试表全角括号顺手补齐。
  - 状态：引擎项 closed（实施/验证/文档/schema/发布/子模块同步、设计器 B1 修复与第 1~5 轮独立代码检视闭环；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过）；设计器项 closed，引擎项 closed。
