# CR20261208001 设计 v2 复核意见

> 复核对象：`D:/GitSpace/UIControls/design/CR20261208001_Splitter_MovedFrequency_Design.md` v2（2026-12-08）
> 结论：**未通过（需 v3/补充修订后复核）**
> v1 评审：`Temp/CR20261208001_Splitter_MovedFrequency_Design_评审意见.md`

## 1. v2 已修正项（核对通过）

- **B1 已修正**：新增独立 `m_lastDragRatio` baseline；`m_splitRatio` 保持当前读回；`startDrag` 重置 baseline；`emitDragMoved` 先更新 baseline/current 再回调。方向正确。
- **B2 已修正**：`setSplitRatio` 不再先写 `m_splitRatio`，改为先 apply/算 actual，再与 `oldRatio` 比较并更新；min clamp 回原值的误发场景有说明。
- **B3 已修正**：Manual 显式区分 both / neither / 单侧；半链接不 apply/不改几何/不 moved；F11 已补。
- **B4 部分修正**：F6 已改为“外部几何变更”，不再依赖 MouseUp 坐标；但 candidate 来源仍有问题（见 B6）。
- 非阻断建议大部分纳入：F1~F3 固定夹具/步长、F9 `GetMovedPosition`、F12 重入、文档 ratio 数值说明。

## 2. 剩余阻断项

### B5. `fireMovedOnce` 在拖动中重入时必须更新 baseline，否则 F12 仍会重复/漏发

v2 §4.2 明确 `fireMovedOnce()` **不更新** `m_lastDragRatio`；§5 又写“F12 回调内重入不更新 m_lastDragRatio（只有拖拽 helper 更新）”。但 `setSplitRatio` 在 Manual linked/handle 的拖动中由 handler 调用时，会真实发射一次 moved（`fireMovedOnce`）。此时：

- 拖拽 helper 已发射 R1，baseline=R1；
- handler 调 `SetFloat(R2)` → setter 发射 R2（fireMovedOnce），baseline 仍是 R1；
- 下一次 MouseMove 的 helper 可能再次看到 R2（或由 drag 几何回到 R1），并与过期 baseline 比较，导致：
  - 重复发射 R2（handler 已收到 R2，违反“同值不重复”）；或
  - 漏发 R1（handler 最后看到 R2，拖拽回到 R1 却不发）。

因此，**只要在一次拖拽中出现 `fireMovedOnce`，它也必须更新 `m_lastDragRatio`**（或明确禁止拖动中重入 setter，F12 不应要求“不重复同值”）。建议统一为：

- 所有“本次拖拽内实际发射”的路径（helper + fireMovedOnce）都更新 baseline；
- setter 在非拖拽时更新 baseline 也无害（`startDrag` 会重置）；
- 或者 `fireMovedOnce` 仅当 `m_dragging` 时更新 baseline。

F12 需按此语义重写预期。

### B6. F6 的 candidate 仍来自 `m_rect`，只改 first/second 不会改变最终 candidate

v2 §4.6 仍写：

```cpp
const float firstSize = m_orientation ? (m_rect.left - origin)
                                      : (m_rect.top - origin);
const float candidate = clamp(firstSize / span, ...);
```

而 F6 的构造是“拖动中直接修改 first/second rect”。`endDrag` 不读 first/second rect，只读 splitter 的 `m_rect`；仅改 first/second 不会让 candidate 与最后 Move 不同，F6 仍然无法触发补发。

两种修正任选其一：

1. **推荐**：`endDrag` candidate 改用 `m_first->getRect().width/height ÷ span`，与 §4.3 拖拽口径一致；这样外部修改 first/second 能反映，且避免 splitter rect 与 first 几何不一致。
2. 保留 `m_rect`，但 F6 必须同时修改 splitter 的 live rect（或通过宿主 SetRect 触发布局），并在文档中明确“只改 first/second 不够”。

## 3. 其它注意（非阻断）

1. **F11 半链接分支可达性**：当前 `handleEvent` 对 Manual 且有 linked 会在 `ensureControls()` 失败时提前返回；半链接可能根本不会进入 `updateDrag`。F11 仍可断言“无 moved/无几何”，但最好说明它验证的是入口拦截还是 §4.5 分支，必要时增加直接测试入口。
2. **F1~F3 次数一致**：固定 parent/初始 ratio/步长后仍需明确三种模式的 span 口径（Manual 减 thickness，Flow/Handle 中线分母）；每步 >1e-4 的断言建议写具体夹具与期望次数，避免 clamp/舍入。
3. **`setSplitRatio` 第二次 compute 失败**：Manual linked apply 后若第二次 `computeAvailableSpan` 失败（极端外部几何变化），当前伪代码不更新 `m_splitRatio`；建议明确读回/回退值。
4. **F12 `SetRect` 重入**：`emitDragMoved` 更新 baseline 后，handler `SetRect` 可能改几何但不改 ratio；下一次 Move 的 helper 应以当前几何重算，不要依赖旧 baseline 之外的缓存。补断言最终几何/ratio。
5. **m_lastDragRatio 初始化/reset**：构造函数/`startDrag` 的初值应明确；`startDrag` 重置后首次 Move 的基准是当前读回，不是上次拖拽的最后值。

## 4. 结论

v2 已解决 v1 的 B1~B3，B4 只解决“构造方式”但 candidate 来源仍不一致；新增 B5 是拖动中 setter 重入的 baseline 不变量缺口。建议 v3 修 B5/B6、明确 F11/F12 预期后再复核；通过前不实施。
