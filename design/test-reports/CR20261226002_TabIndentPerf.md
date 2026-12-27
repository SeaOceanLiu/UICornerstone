# CR20261226002 基准报告：TextArea/CodeEditor Tab/Shift+Tab 20k 行多行缩进

- 日期：2026-12-26
- 归档位置：`design/test-reports/CR20261226002_TabIndentPerf.md`（原始 stdout 见 `Temp/`，临时产物不入库）
- CR：`CR20261226002`（按设计 v1.8 实施；Release SDL3 参考机 20k 行多行 Tab/Shift+Tab 目标 ≤100ms，条件验收）
- 测试程序：`test/test_cr_text_tab_indent.cpp` T12（三后端 Debug/Release，`auto=5`）
- 样本：`CodeEditorSample::Generate(2 * 1024 * 1024, 20000, 8192)`（2MiB / 20,000 行 / 1 条 8192B 长行）；多行全选覆盖 20,000 行，产生 20,000 个 hunk。
- 计时口径：单次 `handleTabKey(false)` / `handleTabKey(true)` / `undo()`；计时前先做一次短文本 Tab 预热（加载字体与度量缓存），避免把首次字体初始化计入缩进耗时；`resetPerfCountersForTest()` 在计时前调用；Debug 仅功能/计数参考，Release 参考机验收目标 ≤100ms（非 CI 硬门禁）。
- 耗时口径说明：按设计 §3.2.4 为实施阶段条件验收记录与人工复核依据，不作为 CI 硬门禁（测试只打印耗时；`pass/fail` 断言为功能/计数）。
- 计数门禁：多行 Tab/Shift+Tab `layoutRebuildCount == 0`、`textCopyCount == 0`；undo 步数 1、hunk 数 `== 20000`；不调用 `setText`。

## 1. 结果

| 后端 | 配置 | 多行 Tab (ms) | 多行 Shift+Tab (ms) | 多行 undo (ms) | hunk 数 | layoutRebuildCount / textCopyCount | 结论 |
|---|---|---:|---:|---:|---:|---|---|
| SDL3 | Release | 39.06 | 30.68 | 10.64 | 20000 | 0 / 0 | PASS（≤100ms） |
| SDL3 | Debug | 422.05 | 449.85 | 95.06 | 20000 | 0 / 0 | 功能/计数 PASS（Debug 计时仅参考） |
| SFML | Release | 60.64 | 57.09 | 39.31 | 20000 | 0 / 0 | PASS（≤100ms） |
| SFML | Debug | 975.19 | 964.73 | 415.01 | 20000 | 0 / 0 | 功能/计数 PASS（Debug 计时仅参考） |
| raylib | Release | 19.93 | 17.86 | 9.28 | 20000 | 0 / 0 | PASS（≤100ms） |
| raylib | Debug | 463.83 | 413.74 | 97.61 | 20000 | 0 / 0 | 功能/计数 PASS（Debug 计时仅参考） |

## 2. 实现说明

CodeEditor `applyTextHunksToModel` 对多 hunk 且不跨行（Tab/Shift+Tab 纯插入/删除空格或 `\t`）的批处理路径：

1. 单趟构建新文本（`std::string::reserve` + 顺序拼接，1 次有界副本，避免 20k 次 `m_text.replace` 的 O(N×文本长度) 搬移）；
2. 基于旧行索引逆序定位受影响行并收集行长度增量，统一 `ceSetLineLength`（不触发全量行索引重建，`layoutRebuildCount` 保持 0）；
3. 一次清空样式 span/后端文本缓存并刷新 gutter 指标；
4. 单 hunk 或含换行 hunk 保持原 `ceApplyTextReplace` 增量路径；`textCopyCount` 不递增且不调用 `setText`。

### 1.1 改前/改后对照（SDL3 Release 参考机，20k 行同一测试）

| 实现 | 多行 Tab (ms) | 多行 Shift+Tab (ms) | 多行 undo (ms) |
|---|---:|---:|---:|
| 改前：逐 hunk `ceApplyTextReplace`（O(N×文本长度) 搬移） | 1005.47 | 7195.14 | 854.32 |
| 改后：多 hunk 非跨行批处理（单趟构建 + 批量行长更新） | 39.06 | 30.68 | 10.64 |

改后相对改前：Tab 约 25.7×、Shift+Tab 约 234.5×、undo 约 80.3× 提速，三后端 Release 均 ≤100ms。改前数据通过临时禁用批处理分支复现（`bool batchable = false`），测得后已恢复批处理实现并重建最终二进制（`Temp/perf_before_batch_sdl3_release.txt`、`Temp/perf_after_batch_sdl3_release.txt`）。

## 3. 复现

```bash
cmake --build build/sdl3 --config Release --target test_cr_text_tab_indent
cd build/sdl3/test/Release
./test_cr_text_tab_indent.exe auto=5
# 期望输出：
# PERF 20k-lines multi-line Tab: ... ms (hunks=20000 lines=20000)
# PERF 20k-lines multi-line Shift+Tab: ... ms (hunks=20000 lines=20000)
# PERF 20k-lines multi-line undo: ... ms (ok=1)
# ==== CR20261226002 pass=123 fail=0 ====
```

## 4. 结论

- 三后端 Release 20k 行多行 Tab/Shift+Tab/undo 均 ≤100ms：SDL3 39.06/30.68/10.64ms、SFML 60.64/57.09/39.31ms、raylib 19.93/17.86/9.28ms；Debug 仅功能/计数参考；三后端 Debug/Release 功能与计数断言通过（`pass=123 fail=0`，详见 §1 与各后端运行日志）。

## 5. CR20261227001 宽字符等宽显示列修订后复测（2026-12-27）

- 背景：CR20261227001 将 `taColumnAt` 改为 Unicode 15.0.0 确定性等宽显示列（`src/UnicodeWidthTable.h` O(1) 分页表）；本次在同一 `test/test_cr_text_tab_indent.cpp`（**304/304**）复测 T12（20k 行多行 Tab/Shift+Tab/undo）及新增 T12b（10,000 个 `中` = 30,000B 单行、20,000 显示列、补 4 空格；计时含 CodeEditor 单行增量/可见性路径，不设硬门禁）。
- 计时口径与 §1 相同（Release 参考门禁 ≤100ms 为条件验收，非 CI 硬门禁）；本次 Release 样本结果仍全部 ≤100ms；Debug 仅参考。
- 原始日志：`Temp/cr27001_tab_{sdl3,sfml,raylib}_{debug,release}.log`（不入库）。

| 后端 | 配置 | 多行 Tab (ms) | 多行 Shift+Tab (ms) | 多行 undo (ms) | 10k CJK 单行 (ms) | hunk 数 / 计数 | 结论 |
|---|---|---:|---:|---:|---:|---|---|
| SDL3 | Release | 64.63 | 67.55 | 22.35 | 12.04 | 20000 / 0·0 | PASS（≤100ms） |
| SDL3 | Debug | 832.89 | 912.73 | 203.78 | 10.30 | 20000 / 0·0 | 功能/计数 PASS（Debug 仅参考） |
| SFML | Release | 67.58 | 60.20 | 36.74 | 20.57 | 20000 / 0·0 | PASS（≤100ms） |
| SFML | Debug | 1328.07 | 1341.58 | 585.15 | 175.87 | 20000 / 0·0 | 功能/计数 PASS（Debug 仅参考） |
| raylib | Release | 17.07 | 17.72 | 7.47 | 1.08 | 20000 / 0·0 | PASS（≤100ms） |
| raylib | Debug | 916.13 | 926.89 | 252.01 | 22.49 | 20000 / 0·0 | 功能/计数 PASS（Debug 仅参考） |

注：§3 复现命令下的 `pass=123` 为 CR20261226002 v1.9 历史期望；CR20261227001 后当前期望为 `pass=304`（见本节与 `test/test_cr_text_tab_indent.cpp`）。

结论：三后端 Release 20k 行多行 Tab/Shift+Tab/undo 与宽字符单行测量均通过（Release 20k 门禁 ≤100ms）；`layoutRebuildCount==0`/`textCopyCount==0`/hunk=20000 计数保持；多行前导 ASCII 路径不访问宽表，宽字符单行查表 O(1) 未见异常开销。
