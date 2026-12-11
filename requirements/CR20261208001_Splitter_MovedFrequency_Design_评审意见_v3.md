# CR20261208001 设计 v3 复核意见

> 复核对象：`D:/GitSpace/UIControls/design/CR20261208001_Splitter_MovedFrequency_Design.md` v3（2026-12-08）
> 结论：**通过（附实施注意）**
> 关联：v1/v2 评审意见、CR20261205001/6001/6002

## 1. 阻断项复核

- **B5（setter 重入 baseline）已解决**：统一 `emitMoved(ratio)`，每次同步 `m_splitRatio` 当前读回；只有实际发射时推进 `m_lastDragRatio`。拖拽 helper、Manual setter、endDrag 补发全部走同一路径；F12 的 0.6→setter 0.7→Move 0.7 不重复、回 0.6 可再发成立。
- **B6（F6 candidate）已解决**：`endDrag` candidate 改为 `m_first->getRect().width/height ÷ span`，与 §4.3 一致；F6 外部修改 first/second 可使 candidate 与最后 Move 不同，构造有效。
- v2 的 B1~B4 保持：独立 baseline、setter 先算 actual、半链接显式区分、F6 外部几何；无回退。

## 2. 实施注意（不阻断）

1. **setter 的“实际变化”判定**：`setSplitRatio` 用 `oldRatio` 判断是否调用 `emitMoved`，但 helper 最终按 `m_lastDragRatio` 去重。若 `m_splitRatio`（当前读回）与 baseline 因 Flow/Priority/无效 setter 出现分叉，可能出现“实际变化但值等于 baseline”被 suppress。建议 F7 增加一条“先只读回改变、再切 Manual/合法 setter”的边界，明确预期（推荐：回调值相同则 suppress，保持“最后一次已通知值”语义）。
2. **F1~F3 次数一致**：请按文档固定 span 口径与步长写成具体夹具；断言“每步变化 >1e-4”与期望次数，避免 clamp/舍入导致跨模式次数不稳定。
3. **F6 仅断言回调**：外部只改 first/second 时 splitter `m_rect` 可能仍为旧值；F6 应明确只验证补发/ratio，不要求 splitter rect 重新 apply；若要求最终几何一致，需同时改 splitter 或调用布局。
4. **F11a/F11b**：F11a 是 `handleEvent` 入口拒绝（`ensureControls`），F11b 是 setter；§4.5 防御分支正常不可达，文档已说明，测试不要依赖私有 `updateDrag`。
5. **F12 SetRect 重入**：`SetRect` 不改 ratio 时不产生 moved；下一次 Move 以当前几何重算，需断言 baseline/几何一致，避免旧缓存。
6. **F13**：第二次 compute 失败回退请求值、不 moved；请确保测试构造不会同时触发 `applySplitRatio` 的几何副作用导致断言歧义。
7. **m_lastDragRatio**：保持私有成员、初始化 0.5、startDrag 重置；不进入 ABI/JSON/属性读回。

## 3. 测试与文档

- F1~F13 覆盖完整：频率、Priority 0、同值/松开去重、Manual/Handle/Flow、半链接、setter、导出 C++/C ABI、重入、回退。
- `splitter.html`/`events-focus.html`/`Splitter_Design.md` 更新项正确；文档明确 moved 可能多次、handler 轻量/幂等/节流、ratio 数值按模式定义。
- 实施后建议同时跑 `test_splitter`、`test_cr_splitter_group_boundary`、`test_cr_layout_event_sender` 与全量回归；设计器侧需在新 DLL 后复验 `Splitter testing.csd` 的 split_3/split_7（Manual）与 split_10（Flow）回调频率。

## 4. 结论

v3 通过设计复核，可按 §4/§5 实施。实施时落实上述 1~7 项测试/语义注意，交付新 DLL 后由设计器复验并关闭 CR。
