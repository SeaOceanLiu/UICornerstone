# CR20261203002 设计：TextArea 回车后新行/光标不跟随滚动

> 状态：**v2.1 定稿：复核通过并实施（2026-12-03）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261203002（设计器 open / 引擎 open）
> 类型：bug（光标行判定不一致）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

TextArea（`word-wrap=1`）在某行末按 Enter：文本已插入 `\n`，但视觉上仍像没有换行，新空行/光标不进入视口；重新点击/滚动后可见。

源码核实：

1. `TextArea::handleEvent` Return 分支（`src/TextArea.cpp:663-693`）插入 `\n`、`rebuildLines()`、`updateVScrollBar/ensureCursorVisible`；
2. `TextArea::draw()` 的光标行判定（`src/TextArea.cpp:566-603`）在 `cursorByteIndex == lineEnd` 时**判断前一字节是否为 `\n`**，并取下一行（正确）；
3. `TextArea::ensureCursorVisible()`（`:1320-1388`）与 `ensureCursorHorizontalVisible()`（`:1242-1318`）在同样的 `cursorByteIndex == lineEnd` 分支中**无条件取当前行**：
   ```cpp
   if (cursorByteIndex == lineEnd) { cursorLine = i; break; }
   ```
   回车后 `m_cursorPosition` 指向新行行首（`lineStart` 等于旧行 `lineEnd`），但滚动按旧行计算；新行在视口外时不会滚动，且水平方向也可能按旧行计算；
4. 光标绘制（draw）与滚动（ensure）使用了**两套不一致的行判定**，导致“文本已换行但视图不动”。

## 2. 目标与非目标

**目标**

1. 统一 draw / ensureCursorVisible / ensureCursorHorizontalVisible 的光标行判定逻辑；
2. 中间行末、最后行末、空行末按 Enter 后，新增行/光标进入视口并正确绘制；
3. 滚动到底部时自动跟随；word-wrap 开/关一致；
4. 不改变普通输入/点击/滚动条/无回车行为；不新增 ABI/JSON/schema。

**非目标**

- 不改变 `rebuildLines` 的换行算法；
- 不改变 `auto-scroll` 语义（仍可选强制到底部）；
- 不改变 TextArea 的绘制样式/滚动条厚度等。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 提取统一 `getCursorLayoutLine()`，draw 与两个 ensure 共用 | 消除双轨判定，长期防回归 | **采用** |
| B. 只修 ensureCursorVisible/ensureCursorHorizontalVisible | 改动最小，但逻辑仍三处重复 | 次选（可接受，但不如 A） |
| C. Return 分支强制 scrollToBottom | 只修尾部回车；中间行末/光标定位仍错 | 不采用 |
| D. 光标行由 rebuildLines 缓存 | 需维护更多状态 | 不采用 |

## 4. 详细设计

### 4.1 统一辅助函数

`include/TextArea.h` 增加私有：

```cpp
// CR20261203002：按文本字节位置计算光标所在“布局行”（与 draw 一致）
// 处理 cursorByteIndex == lineEnd 且前一字节为 '\n' 的情况 → 下一行行首
// 公开只读：测试/宿主可断言行/列（无 ABI 影响）
int getCursorLayoutLine(int cursorByteIndex, int* byteIndexInLine = nullptr) const;
```

实现（`src/TextArea.cpp`）：

```cpp
int TextArea::getCursorLayoutLine(int cursorByteIndex, int* byteIndexInLine) const {
    const int totalLines = getTotalLines();
    int line = 0, col = 0;
    if (totalLines > 0 && !m_lineStartPositions.empty()) {
        for (int i = 0; i < totalLines && i < (int)m_lineStartPositions.size(); ++i) {
            const int lineStart = m_lineStartPositions[i];
            const int lineEnd = (i + 1 < totalLines) ? m_lineStartPositions[i + 1]
                                                     : (int)m_text.length();
            if (cursorByteIndex >= lineStart && cursorByteIndex < lineEnd) {
                line = i; col = cursorByteIndex - lineStart; break;
            }
            if (cursorByteIndex == lineEnd) {
                if (cursorByteIndex > 0 && m_text[cursorByteIndex - 1] == '\n' &&
                    i + 1 < totalLines) {
                    line = i + 1; col = 0;            // 回车后：光标在新行行首
                } else {
                    line = i;
                    col = (i < (int)m_lines.size()) ? (int)m_lines[i].length() : 0;
                }
                break;
            }
        }
        if (cursorByteIndex > (int)m_text.length()) { line = totalLines - 1; col = 0; }
    }
    if (byteIndexInLine) *byteIndexInLine = col;
    return line;
}
```

### 4.2 三处接入

| 位置 | 改动 |
|---|---|
| `TextArea::draw()`（光标绘制） | 用 `getCursorLayoutLine(cursorByteIndex, &byteIndexInLine)` 替换手写循环，保留原有 cursorX/Y 计算 |
| `ensureCursorVisible()` | `cursorLine = getCursorLayoutLine(cursorByteIndex)`；其余滚动逻辑不变 |
| `ensureCursorHorizontalVisible()` | 同上 + 用返回的 `byteIndexInLine` 计算行内文本宽度 |

- 不改变 `m_lineStartPositions`/`m_lines` 的生成；
- word-wrap 行的 `lineEnd` 为下一段起始（不含换行符），仅真实 `\n` 触发“下一行”；
- 末尾无换行时 `cursorByteIndex == lineEnd` 仍取当前行行尾（列 = 行长度）。

### 4.2.1 配套修复：word-wrap 空行未入布局（实施中发现）

实施 T1 时发现：`rebuildLines()` 的 word-wrap 分支对空行（`line.empty()`）直接跳过 `while (!remaining.empty())`，空行不进入 `m_lines/m_lineStartPositions`；同时末尾换行补空行使用 `length()-1` 作为起点。这会让“回车产生的中间空行”在布局中不存在，单纯修 ensure 仍无法显示新行。

配套修正（本 CR 内）：

- word-wrap 分支：`line.empty()` 时 `m_lines.push_back("")` + `m_lineStartPositions.push_back(lineStartInText)`；
- 末尾换行补空行：起点改为 `fullText.length()`（原 `length()-1` 指向换行符本身）；
- 回归影响：空行现在参与行高/滚动/光标/绘制；普通无空行文本行为不变。

### 4.3 交互路径

- Enter（Return/KPEnter）：插入 `\n` → rebuild → ensure 使用新判定 → 新行滚入视口；
- 普通输入/方向键：判定一致，行为不变；
- 鼠标点击/滚动条：ensure 仅在需要时滚动；
- `auto-scroll=true`：仍强制到底部（优先级不变）。

## 5. 测试计划

新增 `test_cr_textarea_cursor_newline.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | word-wrap=1，中间行末按 Enter | 光标在新行行首；`m_scrollY` 使新行可见；光标绘制在正确行 |
| T2 | 最后行末/空行末按 Enter | 新增空行进入视口并绘制光标 |
| T3 | word-wrap=0 | 同上 |
| T4 | 滚动到底部后 Enter（auto-scroll 开/关各一例） | 开：保持底部；关：新行进入视口 |
| T5 | 普通输入/方向键/点击/滚动条 | 行为不回归；无多余滚动 |
| T6 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |
| T7 | word-wrap=0 长行，已水平滚动后行末 Enter | 水平滚动使光标列可见（覆盖 ensureCursorHorizontalVisible） |
| T8 | 边界：末尾无换行/空文本/单个与连续 `\n`/`cursorByteIndex==m_text.length()` 且前一字节非 `\n` | 行/列与 draw 一致；不越界、不崩溃 |

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| 统一后与 draw 旧逻辑细微差异 | 以 draw 现逻辑为唯一基准；T1~T3 像素/行断言 |
| 空文本/末尾无换行边界 | 保持“当前行行尾”分支；T2/T5 覆盖 |
| word-wrap 段边界误判换行 | 仅检查真实 `\n`（`m_text[byte-1]`），不使用段起点判断 |
| auto-scroll 覆盖 | 保持 `m_autoScroll` 优先，T4 覆盖 |

## 7. 交付计划

1. `TextArea` 增加 `getCursorLayoutLine` 并替换三处判定；
2. 新增测试并接入 CMake；
3. 回归 / strict / release + subModules 同步；
4. 无手册/ABI/schema 变更（行为修复）。

## 8. 评审关注点

1. 采用统一辅助函数（方案 A）是否接受，还是仅修两个 ensure（方案 B）；
2. `draw()` 也改用 helper 是否接受（减少双轨，但触及绘制路径）；
3. 测试是否需要像素级光标断言（可选中行坐标 + 视口范围断言）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-03 | 初版：确认 ensure 与 draw 的光标行判定不一致（lineEnd 无条件取当前行）；方案 A 统一 helper；测试 T1~T6；待评审 |
| v2 | 2026-12-03 | 评审通过；helper 改为公开只读（测试可断言行列）；补 T7 水平滚动、T8 边界、T4 auto-scroll 开关；待实施 |
| v2.1 | 2026-12-03 | 实施：`getCursorLayoutLine` 统一 draw/两个 ensure；配套修复 word-wrap 空行未入布局与末尾空行起点；测试 11/11；全量回归通过 |
