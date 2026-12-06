# CR20261203003 WinFrame 标题字体/字号/文字色设计评审（v1）

> 评审方：CornerstoneDesigner
> 日期：2026-12-03
> 对象（引擎仓库，只读）：`D:/GitSpace/UIControls/design/CR20261203003_WinFrame_Title_Style_Design.md`（v1）
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203003
> 结论：**通过（附实施确认），无需重新设计。**

## 1. 根因核对

设计与源码一致：

| 设计描述 | 源码核实 |
|---|---|
| `parseWinFrame` 未走 `parseCommonProperties` | `src/LayoutParser.cpp:1943-2013` |
| `applyFontDecl` 只在 common 路径调用 | `:3356`、`:3527` |
| `colors.text` 未映射到 title-label | `parseWinFrame` colors 段只处理 background/border/title-bar/title-text |
| `WinFrame` 缺 normal `kText` 转发 | `src/WinFrame.cpp:456-479` 只处理 hover/pressed/disabled 与阴影 |
| 默认值漂移 | `m_titleFontSize=14`、`m_titleTextColor` 白；title-label 实际 26/#DBDBDB |

探针实测与设计一致：布局 `muyao/33/#000000` → 运行态 `harmonyos/26/#DBDBDB`。

## 2. 方案评价

- 方案 A（`applyFontDecl` + `colors.text` 映射 + `kText` normal 转发 + 读回校准）正确；不扩大到 `parseCommonProperties` 的边界合理。
- `colors.text` 优先于 `colors.title-text` 正确；旧布局兼容。
- 不新增 schema/ABI 正确。
- `title-label` 内嵌组留给 CR005 M2，分层正确。

## 3. 实施确认

### W1. `kText` setter 必须同步缓存字段

`WinFrame::setColorProperty(kText)` 增加 label normal 转发时，除写 `m_titleLabel->setTextNormalStateColor` 外，还要同步 `m_titleTextColor`；否则 `getColorProperty(kTitleText)` 与 `getColorProperty(kText)` 可能读回不一致。`colors.title-text` 后续被 `colors.text` 覆盖时也要保持同步。

### W2. 读回校准的时机

`m_titleTextColor` 建议在 title-label 构造完成后立即取 `m_titleLabel->getTextStateColor().getNormal()`；不要等到首次 `create()` 才同步，否则属性面板在“构造后、create 前”的读回仍可能看到白色。`m_titleFontSize` 同理，构造时直接用 `(int)ConstDef::WINDOW_TITLE_HEIGHT - 4`。

### W3. `applyFontDecl` 的 create 时序

`applyFontDecl` 在 `adoptContext` 之后调用时，`Label::setFont/setFontSize` 可能触发 title-label 提前 `recreate/create`。设计已说明“create 补建后按字段渲染”，但建议 T1/T6 明确覆盖：

- `parseWinFrame` 路径（title-label 在 WinFrame::create 前已创建/未创建两种情况）；
- `setRect`/recreate 后字体、字号、四态文字色仍保持。

### W4. 测试补充

- T1 增加“`font` 与 `font-size` 同时存在”的优先级断言（顶层 `font-size` 应覆盖 `font.size`，与 `applyFontDecl` 一致）；
- T2/T3 增加 `GetColor("text")` / `GetColor("text.hover")` 等读回断言，不只验证内部 Label；
- T4 增加 getter 侧一致性：`colors.text` 与 `colors.title-text` 并存时，`GetColor("text")` 也应是 text 的值；
- T6 增加关闭按钮点击、拖动、缩放回归；T7 使用实际回归脚本/测试入口名称。

### W5. 非阻塞：`getEnumProperty(kFont)` 回退

`title-label` 未创建时回退 `m_fontName`；已创建时优先 `m_titleLabel->getFontName()`。`getIntProperty(kFontSize)` 同理用 `Label::getFontSize()`。设计已提及，实施时保持一致。

### W6. `colors.title-text` 兼容路径也要同步缓存

当前 `parseWinFrame` 对 `colors.title-text` 是直接写 `m_titleLabel`，没有走 `setTitleTextColor`。设计 §4.2 说“仍走 kTitleText（既有 setTitleTextColor 同步 normal）”，但现行代码并非如此。请二选一：

- 让 `colors.title-text` 改走 `winFrame->setColorProperty(kTitleText, ...)`，同步 `m_titleTextColor`；
- 或解析时显式同步 `m_titleTextColor`。

否则仅使用 `colors.title-text` 的旧布局，`GetColor("title-text")` 可能仍读到默认白色，与标题实际色不一致。T4 补旧布局 getter 断言。

## 4. 结论

设计通过，可按方案 A 实施。实施时落实 W1/W2 的缓存同步与读回时机，补 W3/W4 的时序和读回测试；无需二次设计评审。
