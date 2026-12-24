# CR20261215003 设计：EditBox placeholder 颜色不受 colors.text 控制

> 类型：requirement
> 状态：**已关闭（引擎已实施交付；设计器联调复验通过；引擎项/设计器项均 closed）**
> 基线/交付：DLL `f26e30fc…`、validator `9904bc1b…`、schema `01c47919…`、part-types `822f875a…`、part-types schema `3123d6ef…`、PropertyNames `fef8b853…`
> 关联：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md`
> 评审记录：设计器 `Temp/CR20261215003_Design_Review.md`（2026-12-16，v1.1 复核通过）

## 0. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-15 | 初版：placeholder 复用 `colors.text.normal`，不新增字段；TextArea 补齐多行 placeholder |
| v1.1 | 2026-12-16 | 按评审修订：P0-1 `alphaByte()` 字节域整数舍入与期望表；P0-2 TextArea 绘制契约；P0-3 默认色按值等值边界与主题语义；P0-4 helper 声明/常量落地；补齐 P1 测试、文档与复验约定 |
| v1.2 | 2026-12-16 | 设计复核通过；引擎实施、测试、文档/截图与 Release/子模块交付完成（见 §7） |

## 1. 现状分析

- `EditBox::draw()` 在 `m_text` 为空且 `m_placeholderText` 非空时，固定以
  `SColor(128,128,128,255)` 绘制 placeholder，与 `m_textColor.getNormal()` 无关。
- `EditBox::m_textColor` 为通用 `StateColor`，普通布局 `colors.text`、`EmbeddedConfig::applyColors`、
  `ThemeRuntime` 均写入该字段；`EditBox::setColorProperty`/`ControlImpl` 已支持 `kText` 状态色。
- `TextArea` 继承 `EditBox` 并覆盖 `draw()`，当前 `TextArea::draw()` **完全没有绘制 placeholder**
  （只处理真实文本/光标/滚动条），因此 placeholder 既不受颜色控制，也没有可见文本。
- `ComboBox` / `NumericUpDown` 继承 `EditBox` 并各自覆盖 `draw()`，但两者都先调用
  `EditBox::draw()`（再绘制箭头），因此修复 EditBox 后自动生效；`ComboBox::setPlaceholder()`
  同步基类 `m_placeholderText`，`NumericUpDown::setPlaceholder()` 调用基类 `EditBox::setPlaceholder()`。
- 当前 declarative schema / part-types 已有 `colors`（`colors-input`：background/border 三态、
  text 仅 normal）与 `placeholder` 字符串，没有独立 placeholder 颜色字段。
- `SColor::alpha()` 返回归一化 float（0..1）；`SColor::alphaByte()` 返回 `uint8_t`（0..255）。
  `SColor(int,int,int,int)` 以 `byte / 255.0f` 归一化存储，`alphaByte()` 为
  `static_cast<uint8_t>(m_a * 255)`（截断）。`SColor::redByte()/greenByte()/blueByte()/alphaByte()`
  与 `toRRGGBBAA()`（8 位大写 HEX，无 `#`）可用于字节域精确比较/断言。

## 2. 设计决策

### 2.1 不新增独立 `placeholder-color` 字段（首版）

采用 CR 优先方案：placeholder 颜色跟随 `colors.text.normal`。

- 不新增 `PropertyNames`/schema/parser/EmbeddedConfig/part-types/设计器字段；
- 普通控件、组件模板、`edit-box` / `text-area` / `combo-box` 叶 part、主题 `colors.text` 共用现有链路；
- 若未来需要“placeholder 独立于正文颜色”，再另立 CR 增加 `placeholder-color`。

### 2.2 颜色规则（P0-1 / P0-3）

在 `EditBox`（`TextArea` 继承共用）提供统一解析函数，**声明在 `include/EditBox.h` 的
`protected:` 区**：

```cpp
protected:
    SColor resolvePlaceholderColor() const;   // 无副作用，仅读取 m_textColor
```

该函数为 `const`，只读 `m_textColor.getNormal()`，不修改任何成员、不触发 layout/主题/事件；
不新增 public ABI / CABI；测试通过测试子类 `using EditBox::resolvePlaceholderColor;` 暴露。

具名常量落在 `ConstDef`（禁止魔法数字；默认正文色复用现有 `DEFAULT_TEXT_NORMAL_COLOR`）：

- `include/ConstDef.h` / `src/ConstDef.cpp`：
  - `static const SColor DEFAULT_PLACEHOLDER_COLOR;` → `SColor(128,128,128,255)`（`#808080FF`）；
  - `static constexpr int PLACEHOLDER_ALPHA_PERCENT = 55;`
  - `static constexpr int PLACEHOLDER_ALPHA_DENOMINATOR = 100;`
- 默认正文色比较复用 `ConstDef::DEFAULT_TEXT_NORMAL_COLOR`（`#DBDBDBFF`）。

实现规则（字节域整数舍入，**不得**使用 `alpha()` 归一化 float 乘以 255）：

```cpp
SColor EditBox::resolvePlaceholderColor() const
{
    const SColor textColor = m_textColor.getNormal();   // StateColor 无 operator==，按字节比较
    const SColor defaultText = ConstDef::DEFAULT_TEXT_NORMAL_COLOR;
    // 与 toRRGGBBAA() 等值比较等价；逐字节比较避免 draw 热路径临时字符串
    if (textColor.redByte() == defaultText.redByte() &&
        textColor.greenByte() == defaultText.greenByte() &&
        textColor.blueByte() == defaultText.blueByte() &&
        textColor.alphaByte() == defaultText.alphaByte()) {
        return ConstDef::DEFAULT_PLACEHOLDER_COLOR;     // #808080FF
    }
    const int alphaByte = static_cast<int>(textColor.alphaByte());
    const int a = (alphaByte * ConstDef::PLACEHOLDER_ALPHA_PERCENT
                   + ConstDef::PLACEHOLDER_ALPHA_DENOMINATOR / 2)
                  / ConstDef::PLACEHOLDER_ALPHA_DENOMINATOR;
    return SColor(static_cast<int>(textColor.redByte()),
                  static_cast<int>(textColor.greenByte()),
                  static_cast<int>(textColor.blueByte()),
                  a);
}
```

规则细则：

1. 取当前生效的 `m_textColor.getNormal()`；
2. 若其字节值与默认正文色 `#DBDBDBFF` 相等 → 返回 `DEFAULT_PLACEHOLDER_COLOR`（`#808080FF`），
   保持无 `colors.text` 时的现有默认观感；
3. 否则保留正文色的 RGB，将 alpha 字节按 **55%** 做整数四舍五入（`round(x*55/100)`，
   等价 `(x*55+50)/100`），构造 `SColor(r, g, b, a)`；
4. 颜色在 draw 时实时读取，运行时切换/清空 `text`、修改 `colors.text` 无需 recreate 即生效；
   主题晚应用、根 recreate、模板/part 重放后都会自然更新；显式 `colors.text`（含组件 part）
   仍由现有 ThemeRuntime explicit 机制保护，不被主题覆盖。

#### 2.2.1 alpha 舍入固定期望表（P0-1）

采用整数公式 `(alphaByte * 55 + 50) / 100`（结果 0..140）：

| 正文 alphaByte | placeholder alphaByte | 示例（正文 → placeholder） |
|---|---|---|
| 0 | 0 | `#FFFFFF00` → `#FFFFFF00`（显式透明，按公式透明，不做最小 alpha clamp） |
| 1 | 1 | `#FFFFFF01` → `#FFFFFF01` |
| 128 | 70 (`0x46`) | `#FF000080` → `#FF000046` |
| 129 | 71 (`0x47`) | `#FF000081` → `#FF000047` |
| 254 | 140 (`0x8C`) | `#DBDBDBFE` → `#DBDBDB8C` |
| 255 | 140 (`0x8C`) | `#FFFFFFFF` → `#FFFFFF8C`；`#000000FF` → `#0000008C` |

- RGB 始终保留正文色 `redByte/greenByte/blueByte`；
- `SColor(int,int,int,int)` 经归一化存储后 `alphaByte()` 回读：设计已核验 IEEE-754 单精度
  下 0..255 共 256 个字节值经 `(n/255.0f)*255` 截断均精确还原为 `n`，不会出现 ±1 偏差；
  测试仍以 `alphaByte()` / `toRRGGBBAA()` 字节断言为准；
- 显式透明正文（alpha 0）placeholder 同样透明，**不设置最小可见 alpha**，不静默 clamp。

#### 2.2.2 默认正文色按值等值边界（P0-3）

首版**按字节值比较**判定“未定制正文色”，不引入内部显式标志；`StateColor` 无 `operator==`，
比较使用 `toRRGGBBAA()` 字符串（亦等价于逐字节比较），不依赖浮点比较。

固化语义：

- 无 `colors.text` 配置 → `m_textColor.getNormal()` 为 `#DBDBDBFF` → placeholder `#808080FF`；
- 显式 `colors.text.normal = #DBDBDBFF`（普通布局/属性/API/组件 part/模板）→ 按值相等 → placeholder
  仍为 `#808080FF`（已知折中，本 CR 接受并测试锁定）；
- 主题或 ThemeRuntime 样式规则把正文色设为 `#DBDBDBFF` → 同样按值回落 `#808080FF`；
- 显式 `#DBDBDBFE` → alpha 254 不等值 → 按公式 RGB `#DBDBDB` + alpha 140 → `#DBDBDB8C`；
- **主题设置非默认正文色**：`ThemeRuntime` 晚应用/主题样式规则把 `edit-box` / `text-area` /
  `combo-box` / 对应叶 part 正文色设为非 `#DBDBDBFF` 时，placeholder 按该正文色
  RGB + alpha×55% 跟随；主题移除该正文色或改回 `#DBDBDBFF` 后回落 `#808080FF`；
- **显式 `colors.text` 保护**：普通控件/模板/组件 part 显式设置 `colors.text` 后晚应用主题，
  现有 ThemeRuntime explicit 机制保护正文色不被主题覆盖，placeholder 随之保留显式色；
- 如需区分“显式设为默认正文色”的边界，后续另立 CR 引入显式标志或独立 `placeholder-color` 字段。

### 2.3 TextArea placeholder 绘制契约（P0-2）

`TextArea::draw()` 在现有流程内补齐多行 placeholder，**不修改 EditBox 的 placeholder 契约**：

1. **绘制条件**
   - `m_text.empty() && !m_placeholderText.empty() && getTextRenderer() && getFont()`；
   - 使用 `m_text.empty()` 判定，**禁止**使用 `m_lines.empty()`（构造/rebuild 后恒有一空行）；
   - 焦点状态不影响 placeholder 是否显示（与 EditBox 一致）；真实 `text` 非空（含 `"\n"` 等）
     时不绘制 placeholder。
2. **拆分规则**
   - 按 `'\n'` 拆分 `m_placeholderText`；
   - 每行末尾若为 `'\r'` 去掉一个 `'\r'`（支持 `"\r\n"`）；孤立 `'\r'`（不在行尾）按普通字符保留；
   - 空行与末尾换行保留：`"a\n"` → `["a", ""]`，空行不绘制文本但仍占一行高度；
   - **首版 placeholder 不应用 word-wrap**（仅真实文本应用 word-wrap）；超宽行由 `clipRect` 裁剪。
     该已知限制写入手册。
3. **坐标与缩放**（与 TextArea 真实文本一致）
   - `drawRect = getDrawRect()`，`scaleX = getScaleXX()`，`scaleY = getScaleYY()`，`margin = getMargin()`；
   - 第 `i` 行文本起点：
     `x = drawRect.left + margin.left * scaleX - static_cast<float>(m_scrollX)`；
     `y = drawRect.top + (i * m_lineHeight) * scaleY - m_scrollY * scaleY + margin.top * scaleY`；
   - 复用 `TextArea::draw()` 现有 `clipRect`（`drawRect.left + marginX / top + marginY`，宽高扣除
     margin 及可见滚动条占用），在 `pushClipRect(clipRect)` 之后、`popClipRect()` 之前绘制；
   - 颜色由 `resolvePlaceholderColor()` 解析；空文本时 `m_scrollX/m_scrollY` 通常为 0，若被外部设为
     非 0，仍按上述公式偏移并由 `clipRect` 裁剪；
   - 行高复用 `m_lineHeight`；字体/字号/缩放与真实文本同源。
4. **绘制顺序与副作用**
   - 在 `pushClipRect(clipRect)` 之后，**选区绘制、真实文本循环、光标绘制之前**绘制 placeholder；
     选中/真实文本循环因 `m_text.empty()` 本身无内容，但顺序仍固定以保证光标可叠加在 placeholder 上；
   - 不修改 `m_lines` / `m_lineStartPositions`，不调用 `rebuildLines()`，不把 placeholder 行计入
     `getTotalLines()`；
   - 不参与 `updateHScrollBar()` / `updateVScrollBar()` 测量（滚动条范围仍只统计真实文本）；
   - 不改变鼠标命中、选区、光标位置、焦点、只读、输入/删除行为；焦点光标仍可显示在 placeholder 上
     （与 EditBox 一致，光标不被 placeholder 隐藏或替代）；
   - placeholder 仅绘制，不写入 `m_text`，不触发 `onTextChanged`。
5. **超出/裁切处理**
   - 行数超出内容区高度或单行超宽时，由 `clipRect` 裁剪；不崩溃、不扩展滚动条范围、
     不因 placeholder 出现/改变而显示滚动条。

### 2.4 EditBox / ComboBox / NumericUpDown

- EditBox：仅将 `EditBox::draw()` placeholder 分支中的硬编码 `SColor(128,128,128,255)` 替换为
  `resolvePlaceholderColor()`；绘制位置、clip、光标叠加逻辑不变。
- ComboBox：`ComboBox::draw()` 先调用 `EditBox::draw()` 再绘箭头，无需新增 placeholder 绘制代码；
  确认 `setPlaceholder()` 同时写 `m_placeholder` 与基类 `m_placeholderText`（现状已成立）。
- NumericUpDown：`NumericUpDown::draw()` 先调用 `EditBox::draw()` 再绘箭头/分隔线，自动生效；
  本 CR 补显式回归（空文本/placeholder 触发方式与颜色跟随）。
- 三者共用基类 `m_textColor` 与 `resolvePlaceholderColor()`，颜色链路一致。

## 3. 引擎实现点

- `include/ConstDef.h` / `src/ConstDef.cpp`：新增具名常量
  `DEFAULT_PLACEHOLDER_COLOR`（`#808080FF`）、`PLACEHOLDER_ALPHA_PERCENT = 55`、
  `PLACEHOLDER_ALPHA_DENOMINATOR = 100`。
- `include/EditBox.h` / `src/EditBox.cpp`：
  - 在 `protected:` 声明 `SColor resolvePlaceholderColor() const;`（`TextArea` 继承可直接调用；
    无副作用、不修改状态；测试子类 `using EditBox::resolvePlaceholderColor;` 暴露，不新增
    CABI/public ABI）；
  - `EditBox::draw()` placeholder 分支使用该 helper，删除硬编码颜色与魔法数字。
- `src/TextArea.cpp`：`draw()` 在 `pushClipRect(clipRect)` 之后、选区/真实文本循环/光标之前，
  按 §2.3 契约增加空文本多行 placeholder 绘制（独立按 `\n` 拆分，不复用/修改 `m_lines`），
  颜色复用 `resolvePlaceholderColor()`；不改真实文本布局/滚动条/交互逻辑。
- ComboBox/NumericUpDown 不新增绘制代码；检查其 `placeholder` 与基类同步、`draw()` 调用基类。
- 不修改 `PropertyNames.h`、declarative schema、part-types、validator 字段契约。

## 4. 测试计划（P1-1）

新增测试 `test_cr_placeholder_color`（加入 `test/CMakeLists.txt` 与 ctest，同步 README 测试条目），
内部使用测试子类暴露 `resolvePlaceholderColor()` 做精确字节断言，并用 `readPixels` 做像素回归。

### 4.1 颜色 helper 与默认色边界

- **alpha 舍入表**：正文 alphaByte `0/1/128/129/254/255` → placeholder alphaByte
  `0/1/70/71/140/140`；RGB 保持不变；`#000000FF` → `#0000008C`；`#FF000080` → `#FF000046`；
  `#FFFFFF00` → `#FFFFFF00`（显式透明不 clamp）；
- **默认色边界**：
  - 无 `colors.text` → `#808080FF`；
  - 显式 `colors.text.normal = #DBDBDBFF`（普通/叶 part）→ `#808080FF`；
  - 显式 `#DBDBDBFE` → `#DBDBDB8C`（按公式 254→140）；
- **非默认色**：显式 `#FFFFFFFF` → `#FFFFFF8C`；`#FF0000FF` → `#FF00008C`。

### 4.2 运行时与主题

- **运行时切换**：空文本显示 placeholder → 输入文本后 placeholder 隐藏且正文色正确 →
  清空文本再次显示 placeholder；运行时通过 API/属性修改 `colors.text` 后 placeholder 实时变化
  （无需 recreate）；显式清空/恢复默认色后回落 `#808080FF`；
- **主题**：
  - 主题样式规则把 `edit-box` / `text-area` / `combo-box` 正文色设为非默认值时，placeholder
    跟随该 RGB + alpha×55%；
  - 组件 part 显式 `colors.text` 后晚应用主题，显式色及 placeholder 保留（不被覆盖）；
  - 主题移除非默认色/改回 `#DBDBDBFF` 后回落 `#808080FF`；
- 根 recreate / detach-reattach 后规则继续生效。

### 4.3 控件与部件链路

- **EditBox**：默认灰、显式 `colors.text`、非空 text 不绘制 placeholder；
- **TextArea**：
  - 空 text + 多行 placeholder 实际绘制且颜色规则一致；非空 text 不绘制；
  - 拆分细节：`\n`、`\r\n`、多空行、末尾换行；首版不 word-wrap、长行裁剪；
  - scale≠1、margin、clipRect 裁切边界；滚动条不因 placeholder 出现/改变；光标、选区、
    焦点、只读不回归；
  - 空 text 聚焦时光标仍可叠加显示在 placeholder 上；
- **ComboBox**：placeholder 颜色与 `colors.text` 一致；`setPlaceholder` 同步基类；
- **NumericUpDown**：显式回归一条——`setText("")` 后 placeholder 显示并按 `colors.text`
  RGB+55% 着色（空文本触发方式明确），箭头绘制不回归；
- **叶 part 链路**：`edit-box`、`text-area`（必测）、`combo-box`（可选）叶 part 的
  `placeholder` + `colors.text`（含 `colors-input` text normal）经模板/实例覆盖后 placeholder
  生效，覆盖 TextArea 新绘制路径。

### 4.4 像素回归与全量回归

- **像素回归**：`readPixels` 期望值按“placeholder（RGB/alpha）与已知不透明/已知背景 alpha 混合”
  计算并留容差（如每通道 ±2~3，覆盖混合取整），不得直接把原始 `#RRGGBB8C` 与混合像素比较；
  helper 测试保留精确字节断言；可覆盖透明/纯色背景以及 placeholder 出现/隐藏差异；
- 既有 EditBox/TextArea/ComboBox/NumericUpDown/头部/全量回归不降级；
- Debug/Release 构建零警告；validator ctest、`validate_layout --strict` 保持通过。

## 5. 用户手册 / 文档（P1-2）

- `docs/controls/editbox.html` / `docs/controls/textarea.html` / `docs/controls/combobox.html`：
  - 默认 placeholder 灰 `#808080FF`；
  - 设置 `colors.text.normal` 后 placeholder 使用其 RGB + alpha×55%
    （不透明正文 alpha 255 → 140 / `0x8C`；含舍入说明与关键示例）；
  - 默认正文色 `#DBDBDBFF` 按值等值回落默认灰（显式设为 `#DBDBDBFF` 亦同；`#DBDBDBFE` 不回落）；
  - 显式透明正文（alpha 0）placeholder 透明；
  - TextArea 支持多行 placeholder（按 `\n` 分行、`\r\n` 去 `\r`、保留空行；首版不 word-wrap、
    超宽裁剪）；
  - 不新增 `placeholder-color` 字段；
- `docs/advanced/components.html`：`edit-box` / `text-area` / `combo-box` 叶 part 的 `colors.text`
  与 `placeholder` 规则同步上述内容；
- `docs/appendix/properties.html`、`docs/appendix/declarative-syntax.html` 增加交叉引用/速查说明；
- 按截图要求补可复现“默认 placeholder（默认灰）vs 显式 `colors.text` 修改后 placeholder”的
  对比截图，放入 `docs/assets/controls/`，示例布局/主题 JSON 与生成说明一并入库；
- README 功能/测试条目同步。

## 6. 评审结论与后续复验

### 6.1 评审意见闭环

| 评审项 | 结论/修订位置 |
|---|---|
| P0-1 alpha 计算与舍入表 | 改用 `alphaByte()` 字节域整数公式 `(x*55+50)/100`；§2.2.1 期望表与透明约定 |
| P0-2 TextArea 绘制契约 | §2.3：`m_text.empty()`、拆分规则、坐标/缩放、clip、顺序/副作用、超界处理 |
| P0-3 默认色等值边界/主题语义 | §2.2.2：字节比较、显式 `#DBDBDBFF` 回落、`#DBDBDBFE` 边界、主题非默认色跟随与显式保护 |
| P0-4 helper 可见性与常量 | §2.2/§3：`EditBox.h` protected `const` helper；`ConstDef` 具名常量；无副作用 |
| P1-1 测试补强 | §4：alpha 表、运行时切换、主题、TextArea 细节、text-area 叶 part、像素混合容差、NumericUpDown 显式回归 |
| P1-2 文档同步 | §5：三控件 docs、components、properties/declarative-syntax、可复现对比截图、README |
| P1-3 设计器复验约定 | 见 §6.2 |

### 6.2 设计器侧交付后复验约定（P1-3）

- 引擎交付后同步新 DLL（schema/part-types 哈希如无变化保持基线）并通知设计器；
- 设计器 Debug/Release 重建零警告；
- `Temp/Comp_Part testing.csd` 的 `CMB/edit_8`（`text:""`、`placeholder:"test"`、
  `colors.text=#FFFFFFFF`）在 `edit-box` 叶 part 中 placeholder 随字体颜色变化；
  普通 EditBox/TextArea/ComboBox 抽测；
- auto=2/auto=3 回归与导出 strict PASS；
- `control-testing.md` 中 placeholder 固定灰限制更新为“跟随 colors.text（默认灰回落）”，
  移除旧限制说明并补视觉验收项。

### 6.3 已确认决策（评审答复）

1. 接受“跟随 `colors.text.normal`，默认正文色未定制时保持 `#808080FF` 灰”的规则；
   显式设为默认正文色的等值边界由测试/文档固化，首版不引入内部显式标志或独立字段。
2. 本 CR 一并补齐 TextArea 多行 placeholder 绘制（按 §2.3 契约与测试/文档闭环）。
3. alpha × 0.55 已确认；实现使用 `alphaByte()` 字节域整数舍入，不透明正文 → alpha 140（`0x8C`）。
4. 不改 `PropertyNames` / declarative schema / part-types / validator 字段契约。

## 7. 实施记录（2026-12-16）

### 7.1 设计复核

- 设计器 v1.1 复核通过（`Temp/CR20261215003_Design_Review.md` §6），可进入引擎实施；设计器 CR 状态保持 open（待联调复验）。
- 非阻塞提醒落实：保留 `TextArea::draw()` 入口既有 `rebuildLines()` 守卫（placeholder 分支自身不调用）；主题测试使用实际通道 CSS 类型选择器 `edit-box` / `text-area` / `combo-box`；`resolvePlaceholderColor()` 采用逐字节比较避免 draw 热路径临时字符串分配（与 `toRRGGBBAA()` 等值比较等价）。

### 7.2 代码

- `include/ConstDef.h` / `src/ConstDef.cpp`：新增 `DEFAULT_PLACEHOLDER_COLOR`（`#808080FF`）、`PLACEHOLDER_ALPHA_PERCENT = 55`、`PLACEHOLDER_ALPHA_DENOMINATOR = 100`。
- `include/EditBox.h` / `src/EditBox.cpp`：`protected: SColor resolvePlaceholderColor() const`；默认正文色 `#DBDBDBFF` 字节等值回落默认灰，其余使用 `(alphaByte * 55 + 50) / 100`；`EditBox::draw()` placeholder 分支改用 helper。
- `src/TextArea.cpp`：保留入口既有 `rebuildLines()` 守卫；`pushClipRect(clipRect)` 之后、选区/真实文本/光标绘制之前按 §2.3 绘制空文本多行 placeholder（`m_text.empty()`、`\n` 拆分、行尾去 `\r`、保留空行、首版不 word-wrap、复用坐标/margin/scale/clip）；不修改 `m_lines`/滚动条/交互。
- `ComboBox` / `NumericUpDown`：各自 `draw()` 已先调用 `EditBox::draw()`，继承生效，无额外绘制改动。

### 7.3 验证

- `test_cr_placeholder_color`（加入 `test/CMakeLists.txt` 与 README 测试列表）：Debug/Release **89/89**；覆盖 helper 字节表/无副作用、默认色 `#DBDBDBFF` 回落与 `#DBDBDBFE` 边界、显式色像素混合、运行时切换/清空、CSS 类型选择器主题跟随/改回默认/显式保护、TextArea 多行/CRLF/空行/末尾换行/word-wrap 不换行/clip/margin/scale/光标叠加/非空隐藏/滚动条、ComboBox/NumericUpDown、edit-box/text-area/combo-box 叶 part 渲染与根 recreate 重放。
- 全量回归：`bash testing_scripts/run_regression.sh` → **110 OK / 0 FAILED**。
- validator ctest：**65/65**；Release strict PASS（`layouts/*.json` 19/19 及 `docs/assets/controls/layouts/placeholder-color.json`）。
- 既有专项抽测通过：`test_editbox`、`test_editbox_offset`、`test_cr_textarea_cursor_newline`、`test_combobox`、`test_numericupdown`、`test_cr_combobox_fontsize`、`test_cr_part_type_expansion`、`test_cr_theme`。
- 构建：Debug/Release 零编译错误/警告（仅既有 MSBuild MSB8028 共享中间目录提示）。
- 测试注记：root `setContext` 递归 recreate 子滚动条属既有行为，RC6 像素带右侧留出滚动条宽度；placeholder 不产生滚动条由独立控件用例（H15/P13b）覆盖。

### 7.4 文档与截图

- 用户手册：`docs/controls/editbox.html` / `textarea.html` / `combobox.html`（规则、alpha 舍入表、等值边界、TextArea 多行契约与对比图）、`docs/advanced/components.html`（叶 part 规则）、`docs/appendix/properties.html` / `declarative-syntax.html`（速查注/交叉引用）、`docs/assets/controls/README.md`、`README.md`、`design/API_Mapping_Table.md`。
- 截图：`docs/assets/controls/placeholder-color.png`，布局 `docs/assets/controls/layouts/placeholder-color.json`，由 `testing_scripts/manual_shots.cpp` 实际引擎渲染生成；展示 EditBox/TextArea/ComboBox 默认灰 vs 显式 `colors.text` 的 RGB + alpha 55% 对比与 TextArea 多行 placeholder。

### 7.5 交付

- `release/` 与设计器 `subModules/UICornerstone/` 已通过 robocopy 交付通道同步（含 docs 截图/布局；保留子模块 `.git`/LICENSE/README）。
- 交付哈希：DLL `f26e30fc7e4f51913937733d7c97adc658e0edf02fc729b8128739c8342cb66a`；validator `9904bc1b223e526186e397035366975393bbe0fc9eb42178959ef243f359d6a1`；schema `01c47919d90030c67d54ba316260b9e80c430e9b68114c10a905f467de57bafd`；part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`；part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`；PropertyNames `fef8b853e481045a786a57e9377e02abcdf10630ab49e173cffbdabdbc35067c`。
- 状态：引擎 **closed**（已实施交付）；未提交/推送（等待用户明确指示）。

### 7.6 设计器联调复验（2026-12-16）

- 结论：**设计器侧联调复验通过，设计器项 closed**；引擎项 closed，归档门禁满足。
- 交付一致性：DLL `f26e30fc…` 在 `release/`、`subModules/UICornerstone/`、设计器 `build/sdl3/Debug` 与 `Release` 一致；validator `9904bc1b…` 一致；schema/part-types/part-types schema/PropertyNames 哈希未变。
- 代码检视通过：`resolvePlaceholderColor()` 逐字节比较与 `(alphaByte*55+50)/100`、`EditBox::draw()` helper 替换、`TextArea::draw()` 空文本多行 placeholder（保留入口 `rebuildLines()` 守卫）均符合设计 v1.1；未改字段契约。
- 设计器验证：Debug/Release 重建零警告；auto=2 Debug/Release **857/0**；auto=3 Debug/Release `preview new part types OK` + `REPORT-OK`；`validate_layout --strict` 对 `layouts/main_layout.json`、`build/sdl3/Release/Temp/selftest_cr15001_parts_export.json` PASS；`Temp/Comp_Part testing.csd` 提取副本 `comp_13/edit_8`（text 清空、placeholder `test`、colors.text `#FFFF00FF`）抓取像素 `yellow=65 gray=2`，确认 edit-box 叶 part placeholder 随字体颜色变化。
- 设计器文档：`design/guidelines/control-testing.md` 已移除 placeholder 固定灰限制并更新为跟随 `colors.text`（含默认色回落/alpha 55%/TextArea 多行/视觉验收）；复验记录见 `Temp/CR20261215003_Design_Review.md` §7。
