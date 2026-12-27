# 测试报告归档目录

本目录用于存放随仓库正式归档的测试、性能与基准报告。原始运行日志、构建日志、临时探针输出仍保存在 `Temp/`，不入库。

## 当前归档清单

| 报告 | 说明 |
|---|---|
| `CR20261224001_CodeEditor_Perf.md` | CR20261224001 CodeEditor 性能基准报告（2MiB / 20,000 行 / 8KB 长行 / 50,000 span；Release 参考机；原位于 Temp，2026-12-26 迁入） |
| `CR20261225001_SelectionPerf.md` | CR20261225001 CodeEditor 大文件选区/光标性能基准报告（161,097B / 2,524 行；三后端 Debug/Release；原位于 Temp，2026-12-26 迁入） |
| `CR20261226002_TabIndentPerf.md` | CR20261226002 TextArea/CodeEditor Tab/Shift+Tab 20k 行多行缩进性能报告（2MiB / 20,000 行；三后端 Debug/Release；Release ≤100ms 条件验收）；§5 含 CR20261227001 宽字符等宽显示列修订后复测及 10k CJK 单行测量 |
| `CR20261226001_UndoRedo_Perf.md` | CR20261226001 EditBox 统一 Undo/Redo（CodeEditor 2MiB/20k 行单字符编辑/undo/redo，24 样本；SDL3 Release 参考门禁 med≤5ms/p95≤16.7ms；其余后端记录） |

## 命名与归档约定

- 文件名：建议采用 `<CR编号>_<主题>Perf.md`（如 `CR20261225001_SelectionPerf.md`）或 `<CR编号>_<主题>_Perf.md` / `<CR编号>_<主题>_TestReport.md`；既有报告名保留不改。
- 报告正文应包含：测试样本、构建/运行环境、计时口径与验收门禁、完整结果、日志或可复现命令、结论。
- 报告本体入库归档；原始日志保存在 `Temp/` 或由复现命令重新生成，不作为仓库内容依赖。
- 新增或刷新报告时，同步更新相关设计文档、`requirements/` 镜像与 `design/guidelines/history.md` 中的引用。
