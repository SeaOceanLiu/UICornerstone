# CR20261206001 设计 v1 评审意见

> 评审对象：`D:/GitSpace/UIControls/design/CR20261206001_Splitter_HandleMoved_InvalidOrientation_Design.md` v1（2026-12-06）
> 关联：CR20261205001 v2（已 closed）
> 结论：**通过（附实施注意 + 补测）**

## 1. 核对通过项

- **手柄模式 moved 恢复**：`Manual && !m_first && !m_second` 时只更新 ratio 读回；实际变化触发 `onSplitterMoved` + CCallback 一次；不 apply/不改 rect。与 v7 行为、`Splitter_Design §8.9` 手柄契约一致。
- **有 linked Manual**：合法 groupEdge 保持 v2 apply + 实际 ratio 变化 moved；无效/span=0 不 moved；Flow/Priority 保持只读回不 moved。
- **orientation 早退**：linked Manual 先 `computeAvailableSpan`（新方向），无效不 `normalizeOrientationUnion`、不 apply，方向/厚度读回变化但 rect 不变。
- **consumePendingOrientation**：无效 groupEdge 清 pending 并返回 true，调用方不再 apply；非同一父保留 pending 待 setParent；合法时 union+apply。
- H1~H11 覆盖手柄/合法 linked/无效/Flow/Priority/orientation/pending/设计器 property splitter/回归，方向正确。

## 2. 实施注意（非阻塞）

1. **手柄分支应显式 `!m_first && !m_second`**
   - 设计伪代码用 `if (m_first && m_second) ... else { 手柄 }`，`else` 也包含“只有一侧 linked”的半链接状态。
   - 单侧链接既不是完整 linked，也不等同于无链接手柄；请明确单侧链接的 `setSplitRatio` 语义（建议：不 apply、不 moved，或按手柄但需测试），不要让 `else` 隐式决定。H1/H2 补单侧链接用例。

2. **无效 orientation → 恢复 valid 的状态**
   - `setOrientation` 在 `groupEdge<thickness` 时清 pending、不 union。之后 second 被移动/缩放使 groupEdge 变 valid，但不会自动重新 union；下一次 `setSplitRatio` 会按旧 m_rect 跨轴 apply。
   - 请明确：无效布局恢复后是否需要重新归一跨轴；如需，保留一个 orientation-dirty（不要简单清 pending），或在 `applySplitRatio`/`setRect` 前检测；否则文档声明宿主必须重新 SetRect/重设方向。补 H7b“invalid→valid 后恢复”用例。

3. **consumePendingOrientation 的三类状态**
   - 设计需明确区分：
     - 链接未齐（`!m_first || !m_second`）：保留 pending，返回 false；
     - 同父但 groupEdge 无效：清 pending，返回 true；
     - 非同一父：保留 pending，返回 false（setParent 后重试）。
   - H8 分别覆盖“只 attach 一侧 → 不消费”“两侧 attach 但无效 → 清 pending”“非同一父 → 保留 pending”。

4. **H7 rect 断言范围**
   - `setOrientation` 会改 `m_orientation/m_thickness`；`GetRect` 的 rect 不变，但绘制/命中厚度会变。H7 应明确只断言 rect 不变，不断言视觉/hit 不变；如要求视觉也保持，需额外规则。

5. **H10 设计器 property splitter**
   - 恢复 moved 后，property splitter 的 moved 回调读取 boundary；首次 SetFloat(0.62) 会 moved 但 boundary 未变，回调应忽略；SetRect(+40)+SetFloat(0.58) 才更新 label-width。请确认设计器测试按这个顺序，避免把第一次 moved 误判为失败。
   - 手柄模式同时触发 onSplitterMoved 与 CCallback，设计器只依赖其中一个；H10 断言 label-width 即可。

6. **H6 的 no-link Flow/Priority**
   - H6 目前写“Flow/Priority：ratio 变化”，请明确是否包含**无 linked**手柄 splitter 放在 flow/anchor 容器内的场景；设计语义是 Flow/Priority 不 moved，即使无 links。补一个 no-link 子用例。

## 3. 结论

v1 设计通过：恢复 v7 手柄 moved、orientation 无效早退、pending 收口方向正确。实施前请明确 2.1（单侧链接）、2.2（无效→valid 恢复）、2.3（pending 三类状态），并补 H1/H7b/H8/H6 的细分断言。其余为测试/文档注意项。
