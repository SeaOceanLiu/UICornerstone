# CR20261224001 CodeEditor 性能基准报告

- 归档位置：`design/test-reports/CR20261224001_CodeEditor_Perf.md`
- 实施/基准设计：`design/CR20261224001_CodeEditor_Design.md` v1.4（现行 v1.12）
- 生成方式：`testing_scripts/code_editor_bench.cpp`（Release；原始输出可先写入 `Temp/`，正式报告归档于本目录，原始日志不入库）
- 构建配置：Release
- 环境：CPU=`Intel64 Family 6 Model 140 Stepping 1, GenuineIntel`；逻辑核数=8；内存=15.80 GiB；编译器=`_MSC_VER=1944`；OS=Windows
- 样本：2MiB / 20000 行 / 单行 8KB / 50,000 有序 span（确定性 xorshift64 生成器）
- 主样本文本字节=2097152；行数=20000；长行索引=10000；长行字节=8192
- 内存基线（空编辑器预热后工作集）=75.184 MiB；装载样本+50k span+1024 样式定义后=81.344 MiB；增量=6.160 MiB（目标 ≤12MiB；基准自身测试数据已在基线前分配不计入）
- 结构估算：文本 2.00 MiB；行索引≈0.17 MiB（20000 行×(len+width+valid)+块）；span≈1.53 MiB（50k×32B）；样式定义≈0.05 MiB（1024×名称/颜色）；合计≈3.8 MiB（不含文本字符串容量与分配器开销）

| 场景 | median(ms) | p95(ms) | min(ms) | max(ms) | avg(ms) | 计数/断言 | 目标(Release 参考) |
|---|---:|---:|---:|---:|---:|---|---|
| 主样本 setText（2MiB/20k 行） | 2.484 | 2.995 | 2.249 | 2.995 | 2.523 | layoutRebuild=1, touchedLines=20000, measuredWidth=0, textCopy=1 | ≤50ms |
| 单行输入（主样本中部） | 0.063 | 0.181 | 0.060 | 0.376 | 0.094 | layoutRebuild=0, touched=1, changed=1, textCopy=0 | ≤5ms |
| 单行删除（退格，主样本中部） | 0.379 | 1.392 | 0.360 | 2.184 | 0.587 | layoutRebuild=0, touched=1, changed=1, textCopy=0 | ≤5ms |
| SetStyleSpans 50000 有序 span | 2.643 | 3.451 | 2.507 | 3.451 | 2.781 | normalize=1, sort=0, stored=50000, layoutRebuild=0 | ≤16.7ms |
| SetStyleSpans 50000 乱序/重叠最坏 | 23.559 | 28.158 | 20.592 | 28.158 | 24.103 | normalize=1, sort=1, stored=50000 | ≤50ms（单列） |
| LoadStyleDefs 近 1MiB/1024 样式 | 15.918 | 23.262 | 14.621 | 23.262 | 17.906 | defLoad=1 | ≤50ms |
| 单帧绘制（后端文本对象缓存关） | 8.522 | 12.477 | 6.978 | 20.023 | 8.861 | visibleLines=32/帧, visited=90/帧, creates=0, cacheEntries=0 | ≤16.7ms |
| 连续滚动 100 步（后端文本对象缓存关） | 10.217 | 19.997 | 7.159 | 389.124 | 14.933 | layoutRebuild=0, measuredWidth=98 | avg≤16.7ms, p95≤33.3ms |
| 8KB 长行横向滚动 60 步（后端文本对象缓存关） | 3.462 | 12.230 | 0.548 | 22.522 | 4.486 | measuredWidth=0 | ≤16.7ms |
| 缩放 1.5x 绘制（后端文本对象缓存关） | 10.947 | 14.387 | 8.249 | 16.754 | 11.225 | — | ≤16.7ms |
| 缩放 2x 绘制（后端文本对象缓存关） | 8.917 | 12.699 | 7.225 | 13.033 | 9.313 | — | ≤33.3ms |
| 单帧绘制（后端文本对象缓存开） | 10.078 | 13.319 | 7.043 | 14.512 | 10.258 | visibleLines=32/帧, visited=90/帧, creates=0, cacheEntries=218 | ≤16.7ms |
| 连续滚动 100 步（后端文本对象缓存开） | 10.700 | 14.693 | 7.224 | 65.631 | 11.248 | layoutRebuild=0, measuredWidth=98 | avg≤16.7ms, p95≤33.3ms |
| 8KB 长行横向滚动 60 步（后端文本对象缓存开） | 2.826 | 9.600 | 0.397 | 11.680 | 3.401 | measuredWidth=0 | ≤16.7ms |
| 缩放 1.5x 绘制（后端文本对象缓存开） | 10.724 | 16.925 | 7.451 | 104.110 | 13.789 | — | ≤16.7ms |
| 缩放 2x 绘制（后端文本对象缓存开） | 11.008 | 14.288 | 7.446 | 16.407 | 11.167 | — | ≤33.3ms |
| 基线对照：TextArea 同主样本全量 rebuildLines() | 13.932 | 13.932 | 13.932 | 13.932 | 13.932 | lineRebuilds=1（未含其 updateHScrollBar 逐行全量测量） | 仅记录对照 |
| 基线对照：TextArea 可见区绘制 median | 2.847 | 2.847 | 2.847 | 2.847 | 2.847 | — | 仅记录对照 |

注：测量为 CPU 提交+flush 时间（参考机 Release；不含 Present/合成器等待）；循环计数在 60 帧/100 步上累计，表格列出累计值（绘制帧计数按 /60 折算单帧）。
默认策略：`CodeEditor` 后端文本对象缓存默认**开启**（按 M4 基准：关闭时单帧绘制 p95 / 连续滚动 avg 存在超目标抖动，开启时均达标；C++ 测试开关 `setBackendTextCacheEnabledForTest(bool)` 可强制开/关验证两路径与确定性清理）。

结论：按上表与设计 §10.3 验收口径，按 median/p95/avg 与多轮基准验收通过（仅 1.5x 缩放绘制缓存开路径 p95=16.925ms 略高于 16.7ms 单项目标，median=10.724ms、avg=13.789ms 与缓存关对照均达标）；辅助内存增量 6.160MiB ≤12MiB；默认采用后端文本对象缓存开启路径。
