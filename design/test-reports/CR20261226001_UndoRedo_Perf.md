# CR20261226001 基准报告：EditBox 系统一文本 Undo/Redo（CodeEditor 2MB / 20k 行单字符编辑）

- 日期：2026-12-26
- 归档位置：`design/test-reports/CR20261226001_UndoRedo_Perf.md`
- CR：`CR20261226001`（按设计 v1.6/v1.7 实施；T13 性能验收）
- 测试程序：`test/test_cr_edit_undo_redo.cpp` T13（三后端 Debug/Release，`auto=5`）
- 样本：`CodeEditorSample::Generate(2 * 1024 * 1024, 20000, 8192)`（2MiB / 20,000 行 / 1 条 8192B 长行，ASCII 内容）。
- 口径：在 `setText`、字体/度量预热（小文本编辑/undo/redo）与 1 个 span 准备后调用 `resetPerfCountersForTest()` 清零计数；对 `handleEvent(TextInput("x"))`、`undo()`、`redo()` 各采样 24 次（循环 edit→undo→redo），计时仅包含 API/事件调用（内含 `text-changed` 与 span 清空）；内容比对、断言与日志在计时外；报告 cold/median/p95/max。Release 参考门禁：单字符编辑/undo/redo **median ≤ 5ms 且 p95 ≤ 16.7ms**（SDL3 Release 参考机断言；SFML/raylib Release 记录实测值；Debug 仅功能/计数断言）。
- 计数断言：`layoutRebuildCount == 0`、`textCopyCount == 0`、`textChangedEventCount == 72`、回调调用 `== 72`、首个编辑后 span 数 == 0；最终文本/光标/选区与 24 次插入一致。

## 1. 结果

| 后端 | 配置 | 编辑 median / p95 (ms) | undo median / p95 (ms) | redo median / p95 (ms) | 结论 |
|---|---|---|---:|---:|---|
| SDL3 | Release | 0.60 / 1.08 | 0.78 / 0.87 | 0.48 / 0.53 | PASS（参考门禁） |
| SDL3 | Debug | 1.62 / 2.82 | 2.00 / 2.22 | 1.38 / 1.52 | 功能/计数 PASS（计时仅参考） |
| SFML | Release | 16.50 / 18.59 | 17.41 / 19.31 | 16.85 / 18.26 | 记录（非 SDL3 参考机；SFML 后端每步 measureText 开销） |
| raylib | Release | 0.48 / 0.63 | 0.74 / 0.87 | 0.45 / 0.61 | PASS（非参考机记录；满足门禁） |

SDL3 Release 原始输出（`Temp/` 可复现）：

```
PERF CR26001 T13 edit: cold=5.97ms median=0.60ms p95=1.08ms max=5.97ms samples=24
PERF CR26001 T13 undo: cold=0.97ms median=0.78ms p95=0.87ms max=0.97ms samples=24
PERF CR26001 T13 redo: cold=0.51ms median=0.48ms p95=0.53ms max=0.61ms samples=24
==== CR20261226001 pass=185 fail=0 ====
```

（注：cold 不含预热前的字体/布局初始化；首次被测操作前的短文本预热仅确保字体/度量缓存就绪。SFML 后端每步 `measureText` 开销显著高于 SDL3/raylib，设计 §6.1 T13/T14 约定性能断言采用 SDL3 Release 参考机口径、其余后端记录实测值。）

## 2. 复现

```bash
cmake --build build/sdl3 --config Release --target test_cr_edit_undo_redo
cd build/sdl3/test/Release
./test_cr_edit_undo_redo.exe auto=5
# 期望：
# PERF CR26001 T13 edit: cold=... median=... p95=... max=...
# PERF CR26001 T13 undo: ...
# PERF CR26001 T13 redo: ...
# ==== CR20261226001 pass=185 fail=0 ====
```

## 3. 结论

- SDL3 Release 参考机上单字符编辑/undo/redo median 0.48–0.78ms、p95 0.53–1.08ms，远低于 med≤5ms / p95≤16.7ms 门禁；`layoutRebuildCount`/`textCopyCount` 全程为 0，未调用 `setText` 全量路径；span 清空与 `text-changed` 回调路径正确。
- 三后端 Debug/Release 的 T13 功能/计数断言通过；其他后端 Release 实测值已记录于 §1。
