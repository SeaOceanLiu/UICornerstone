# CR20261203002 TextArea CursorLine AfterNewline 设计评审（v1）

> 评审方：CornerstoneDesigner
> 日期：2026-12-03
> 对象（引擎仓库，只读）：`D:/GitSpace/UIControls/design/CR20261203002_TextArea_CursorLine_AfterNewline_Design.md`（v1）
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203002
> 结论：**通过（方案 A），实施前补 2 项测试/接口说明，无需重新设计。**

## 1. 根因核对

设计与源码一致：

| 设计描述 | 源码核实 |
|---|---|
| Enter 插入 `\n`、`rebuildLines`、`ensureCursorVisible` | `src/TextArea.cpp:663-693` |
| `draw()` 在行边界判断前一字节 `\n` 并取下一行 | `src/TextArea.cpp:566-603` |
| `ensureCursorVisible` 行边界无条件取当前行 | `src/TextArea.cpp:1320+` |
| `ensureCursorHorizontalVisible` 同样无条件取当前行 | `src/TextArea.cpp:1242+` |

`ensureCursorVisible` 在回车后按旧行计算滚动，而 `draw()` 已按新行绘制光标，确实会表现为“文本已换行但视图/光标不跟随”。

## 2. 方案评价

- 方案 A（统一 `getCursorLayoutLine`，draw + 两个 ensure 共用）正确，能消除三处双轨判定。
- 方案 C（Return 强制 scrollToBottom）只覆盖尾部，不采用正确。
- 建议保留 helper 返回 `byteIndexInLine`，horizontal ensure 直接复用，避免再次自行相减。

## 3. 实施前确认/修正

### T1. helper 的测试可见性

设计把 `getCursorLayoutLine` 放在 `TextArea` 私有区，但 T1/T2 需要断言“光标在新行行首/正确行”。建议提供以下任一测试入口：

- `_DEBUG` 下的 `DebugGetCursorLayoutLine(...)`；
- 或公开只读 `getCursorLayoutLine`（若不想暴露，可在测试中用 `getScrollY()` + `getCursorPosition()` + 渲染坐标断言，但不如直接断言行号）。

否则测试只能间接判断，无法精确覆盖 line/col。

### T2. horizontal ensure 的覆盖

本 CR 同时改了 `ensureCursorHorizontalVisible`，但测试表只写了 word-wrap 开/关，没有明确覆盖水平滚动。请补：

- `word-wrap=0` + 长行 + 光标在行末按 Enter；
- 水平滚动条已滚动时回车，新行光标水平位置正确（新行 col=0，scrollX 归位/不残留旧列）；
- 中间行末、空行末各一例。

### T3. 末尾无换行/空文本边界

helper 的 `lineEnd` 对最后一行用 `m_text.length()`；请补断言：
- 文本末尾无 `\n`，光标在最后行行尾时仍取当前行（col=line length）；
- 空文本、单个 `\n`、连续空行；
- `cursorByteIndex == m_text.length()` 且前一字节不是 `\n` 的分支。

## 4. 测试补充

- T1/T2 断言 `getScrollY()` 使新行进入视口，并断言光标行/列；
- T3 word-wrap=0 与水平滚动；
- T4 auto-scroll 开/关各一例（关：仍应把新行滚入视口；开：保持底部）；
- T5 普通输入/方向键/鼠标点击/滚动条不回归；
- T6 三后端 + 全量回归。
- 像素级光标断言可作可选加强，行/列 + scroll 断言作为硬断言。

## 5. 其他检查

- helper 中 `m_text[cursorByteIndex-1]` 的访问有 `cursorByteIndex > 0` 保护；`lineEnd` 最多为 `m_text.length()`，当前分支不会越界，但仍建议加 `cursorByteIndex <= m_text.length()` 的显式边界注释/断言。
- word-wrap 的软换行段边界不是真实 `\n`，helper 取当前段行尾与现有 draw 一致；本 CR 不改变该语义。
- 不涉及 ABI/JSON/schema，正确。

## 6. 结论

设计通过，可按方案 A 实施。实施前补 helper 测试入口、horizontal ensure 覆盖和末尾/空文本边界断言；无需二次设计评审。
