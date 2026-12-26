# CR20261225001 基准报告：CodeEditor 程序化选区/光标与 Ctrl+A 避免整篇文本测量

- 日期：2026-12-26
- 归档位置：`design/test-reports/CR20261225001_SelectionPerf.md`（原始运行日志留存 `Temp/`，属临时产物不入库）
- CR：`CR20261225001`（按设计 v1.6 评审通过方案 A 实施，现行设计 v1.12：`EditBox::updateTextOffset` 虚化 + `CodeEditor` 空覆写）
- 测试程序：`test/test_cr_code_editor_large_selection.cpp`（三后端 Debug/Release，每配置 74 项 PASS / 0 FAIL）
- 样本：固定合成 **161,097 字节 / 2,524 行**，首行 >200 字符长行 240 字节（首屏可视范围，确认水平滚动条可见且 range>0），其余行按确定性字符填充到精确字节数，字体就绪（loaded_font_px=16）。
- 计时口径：每项操作执行一次冷调用 + 3 次重复（共 4 个样本），打印 cold / median / max；门禁以每项 4 样本的 **max** 判定。计时窗口仅包含被测 C ABI / C++ / `handleEvent` 调用；161KB 文本/选区全量比对、测试向量准备、焦点设置与打印均在计时外。
- 硬门禁：**Release 每项 max ≤100ms；Debug 每项 max ≤500ms**（旧实现整篇 `measureText` 在 161KB/2,524 行上秒级/分钟级，无法通过）。
- 说明：参考机为当前 Windows/MSVC 构建环境；本报告记录本轮验证的实际输出，原始日志见文末。

## 1. 总览

| 后端 | 配置 | 样本 | PASS/FAIL | 操作数 | 最坏 max (ms) | 门禁 (ms) | 结论 |
|---|---|---|---|---|---:|---:|---|
| SDL3 | Release | bytes=161097 lines=2524 long_line_bytes=240 font_ready=1 loaded_font_px=16 build=Release threshold_ms=100.0 | CR20261225001 large selection checks: pass=74 fail=0 | 22 | 0.0036 | 100 | PASS |
| SDL3 | Debug | bytes=161097 lines=2524 long_line_bytes=240 font_ready=1 loaded_font_px=16 build=Debug threshold_ms=500.0 | CR20261225001 large selection checks: pass=74 fail=0 | 22 | 0.0114 | 500 | PASS |
| SFML | Release | bytes=161097 lines=2524 long_line_bytes=240 font_ready=1 loaded_font_px=16 build=Release threshold_ms=100.0 | CR20261225001 large selection checks: pass=74 fail=0 | 22 | 0.0041 | 100 | PASS |
| SFML | Debug | bytes=161097 lines=2524 long_line_bytes=240 font_ready=1 loaded_font_px=16 build=Debug threshold_ms=500.0 | CR20261225001 large selection checks: pass=74 fail=0 | 22 | 0.0205 | 500 | PASS |
| raylib | Release | bytes=161097 lines=2524 long_line_bytes=240 font_ready=1 loaded_font_px=16 build=Release threshold_ms=100.0 | CR20261225001 large selection checks: pass=74 fail=0 | 22 | 0.0149 | 100 | PASS |
| raylib | Debug | bytes=161097 lines=2524 long_line_bytes=240 font_ready=1 loaded_font_px=16 build=Debug threshold_ms=500.0 | CR20261225001 large selection checks: pass=74 fail=0 | 22 | 0.0039 | 500 | PASS |

## 2. 每项操作明细（Cold + 3 次重复，单位 ms）

### SDL3 / Release

| 操作 | cold | median | max | samples |
|---|---:|---:|---:|---|
| T2 C ABI EditBoxSetSelection 0 | 0.0007 | 0.0003 | 0.0007 | 0.0007, 0.0003, 0.0002, 0.0002 |
| T2 C ABI EditBoxSetSelection mid | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0002, 0.0002, 0.0002 |
| T2 C ABI EditBoxSetSelection end | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0002, 0.0002, 0.0002 |
| T2 C++ setSelection 0 | 0.0036 | 0.0000 | 0.0036 | 0.0036, 0.0000, 0.0000, 0.0000 |
| T2 C++ setSelection mid | 0.0000 | 0.0000 | 0.0001 | 0.0000, 0.0000, 0.0001, 0.0000 |
| T2 C++ setSelection end | 0.0000 | 0.0000 | 0.0000 | 0.0000, 0.0000, 0.0000, 0.0000 |
| T3 C ABI EditBoxSelectAll | 0.0004 | 0.0003 | 0.0004 | 0.0004, 0.0003, 0.0003, 0.0003 |
| T3 C ABI EditBoxClearSelection | 0.0005 | 0.0003 | 0.0005 | 0.0005, 0.0003, 0.0003, 0.0002 |
| T4 handleEvent Ctrl+A editable | 0.0007 | 0.0001 | 0.0007 | 0.0007, 0.0001, 0.0000, 0.0000 |
| T4 handleEvent Ctrl+A read-only | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0000, 0.0001, 0.0001 |
| T5 C++ setPasswordMode(true) | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C++ setPasswordMode(false) | 0.0000 | 0.0000 | 0.0000 | 0.0000, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetBool(password-mode,1) | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0002 |
| T5 C ABI SetBool(password-mode,0) | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0001, 0.0002, 0.0002 |
| T5 C++ setAlignmentMode(AM_CENTER) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0000, 0.0001, 0.0001 |
| T5 C++ setAlignmentMode(prev) | 0.0000 | 0.0000 | 0.0001 | 0.0000, 0.0000, 0.0001, 0.0000 |
| T5 C ABI SetEnum(align,kAlignLowerCenter) | 0.0005 | 0.0003 | 0.0005 | 0.0005, 0.0003, 0.0002, 0.0002 |
| T5 C ABI SetEnum(align,prev) | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0001 |
| T5 C++ setPlaceholder("large") | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0000, 0.0001, 0.0000 |
| T5 C++ setPlaceholder("") | 0.0000 | 0.0000 | 0.0000 | 0.0000, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetString(placeholder,"large") | 0.0003 | 0.0002 | 0.0003 | 0.0003, 0.0002, 0.0001, 0.0001 |
| T5 C ABI SetString(placeholder,"") | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0002, 0.0002, 0.0001 |

raw summary: `ops=22 worst_max=0.0036 ms limit=100.0 ms build=Release`

### SDL3 / Debug

| 操作 | cold | median | max | samples |
|---|---:|---:|---:|---|
| T2 C ABI EditBoxSetSelection 0 | 0.0114 | 0.0006 | 0.0114 | 0.0114, 0.0007, 0.0005, 0.0005 |
| T2 C ABI EditBoxSetSelection mid | 0.0009 | 0.0005 | 0.0009 | 0.0009, 0.0005, 0.0006, 0.0005 |
| T2 C ABI EditBoxSetSelection end | 0.0010 | 0.0005 | 0.0010 | 0.0010, 0.0005, 0.0005, 0.0006 |
| T2 C++ setSelection 0 | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T2 C++ setSelection mid | 0.0005 | 0.0001 | 0.0005 | 0.0005, 0.0001, 0.0001, 0.0000 |
| T2 C++ setSelection end | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0001 |
| T3 C ABI EditBoxSelectAll | 0.0033 | 0.0011 | 0.0033 | 0.0033, 0.0009, 0.0005, 0.0014 |
| T3 C ABI EditBoxClearSelection | 0.0018 | 0.0006 | 0.0018 | 0.0018, 0.0006, 0.0006, 0.0006 |
| T4 handleEvent Ctrl+A editable | 0.0020 | 0.0004 | 0.0020 | 0.0020, 0.0004, 0.0004, 0.0003 |
| T4 handleEvent Ctrl+A read-only | 0.0016 | 0.0009 | 0.0017 | 0.0016, 0.0003, 0.0002, 0.0017 |
| T5 C++ setPasswordMode(true) | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0000, 0.0000, 0.0001 |
| T5 C++ setPasswordMode(false) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0001 |
| T5 C ABI SetBool(password-mode,1) | 0.0005 | 0.0003 | 0.0005 | 0.0005, 0.0003, 0.0003, 0.0003 |
| T5 C ABI SetBool(password-mode,0) | 0.0004 | 0.0003 | 0.0004 | 0.0004, 0.0003, 0.0003, 0.0003 |
| T5 C++ setAlignmentMode(AM_CENTER) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0000, 0.0000 |
| T5 C++ setAlignmentMode(prev) | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetEnum(align,kAlignLowerCenter) | 0.0009 | 0.0005 | 0.0009 | 0.0009, 0.0005, 0.0005, 0.0004 |
| T5 C ABI SetEnum(align,prev) | 0.0005 | 0.0004 | 0.0005 | 0.0005, 0.0003, 0.0004, 0.0004 |
| T5 C++ setPlaceholder("large") | 0.0009 | 0.0007 | 0.0009 | 0.0009, 0.0007, 0.0007, 0.0007 |
| T5 C++ setPlaceholder("") | 0.0008 | 0.0008 | 0.0008 | 0.0008, 0.0007, 0.0008, 0.0007 |
| T5 C ABI SetString(placeholder,"large") | 0.0013 | 0.0011 | 0.0013 | 0.0013, 0.0011, 0.0011, 0.0011 |
| T5 C ABI SetString(placeholder,"") | 0.0011 | 0.0011 | 0.0011 | 0.0011, 0.0011, 0.0011, 0.0010 |

raw summary: `ops=22 worst_max=0.0114 ms limit=500.0 ms build=Debug`

### SFML / Release

| 操作 | cold | median | max | samples |
|---|---:|---:|---:|---|
| T2 C ABI EditBoxSetSelection 0 | 0.0007 | 0.0003 | 0.0007 | 0.0007, 0.0003, 0.0002, 0.0003 |
| T2 C ABI EditBoxSetSelection mid | 0.0003 | 0.0003 | 0.0003 | 0.0003, 0.0002, 0.0003, 0.0003 |
| T2 C ABI EditBoxSetSelection end | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0002, 0.0002, 0.0002 |
| T2 C++ setSelection 0 | 0.0041 | 0.0001 | 0.0041 | 0.0041, 0.0000, 0.0000, 0.0001 |
| T2 C++ setSelection mid | 0.0000 | 0.0001 | 0.0001 | 0.0000, 0.0000, 0.0001, 0.0001 |
| T2 C++ setSelection end | 0.0000 | 0.0000 | 0.0000 | 0.0000, 0.0000, 0.0000, 0.0000 |
| T3 C ABI EditBoxSelectAll | 0.0004 | 0.0003 | 0.0004 | 0.0004, 0.0003, 0.0003, 0.0003 |
| T3 C ABI EditBoxClearSelection | 0.0005 | 0.0002 | 0.0005 | 0.0005, 0.0002, 0.0002, 0.0002 |
| T4 handleEvent Ctrl+A editable | 0.0007 | 0.0001 | 0.0007 | 0.0007, 0.0001, 0.0000, 0.0001 |
| T4 handleEvent Ctrl+A read-only | 0.0002 | 0.0006 | 0.0009 | 0.0002, 0.0001, 0.0009, 0.0009 |
| T5 C++ setPasswordMode(true) | 0.0000 | 0.0000 | 0.0001 | 0.0000, 0.0000, 0.0000, 0.0001 |
| T5 C++ setPasswordMode(false) | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetBool(password-mode,1) | 0.0005 | 0.0003 | 0.0005 | 0.0005, 0.0003, 0.0003, 0.0002 |
| T5 C ABI SetBool(password-mode,0) | 0.0003 | 0.0003 | 0.0005 | 0.0003, 0.0003, 0.0002, 0.0005 |
| T5 C++ setAlignmentMode(AM_CENTER) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0000, 0.0001 |
| T5 C++ setAlignmentMode(prev) | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetEnum(align,kAlignLowerCenter) | 0.0009 | 0.0004 | 0.0009 | 0.0009, 0.0004, 0.0004, 0.0004 |
| T5 C ABI SetEnum(align,prev) | 0.0003 | 0.0003 | 0.0003 | 0.0003, 0.0003, 0.0003, 0.0003 |
| T5 C++ setPlaceholder("large") | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0000, 0.0001 |
| T5 C++ setPlaceholder("") | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0001, 0.0000 |
| T5 C ABI SetString(placeholder,"large") | 0.0005 | 0.0003 | 0.0005 | 0.0005, 0.0003, 0.0003, 0.0003 |
| T5 C ABI SetString(placeholder,"") | 0.0004 | 0.0003 | 0.0004 | 0.0004, 0.0003, 0.0003, 0.0004 |

raw summary: `ops=22 worst_max=0.0041 ms limit=100.0 ms build=Release`

### SFML / Debug

| 操作 | cold | median | max | samples |
|---|---:|---:|---:|---|
| T2 C ABI EditBoxSetSelection 0 | 0.0205 | 0.0023 | 0.0205 | 0.0205, 0.0025, 0.0013, 0.0020 |
| T2 C ABI EditBoxSetSelection mid | 0.0042 | 0.0029 | 0.0064 | 0.0042, 0.0017, 0.0064, 0.0013 |
| T2 C ABI EditBoxSetSelection end | 0.0024 | 0.0014 | 0.0024 | 0.0024, 0.0013, 0.0013, 0.0015 |
| T2 C++ setSelection 0 | 0.0005 | 0.0002 | 0.0005 | 0.0005, 0.0002, 0.0001, 0.0001 |
| T2 C++ setSelection mid | 0.0004 | 0.0001 | 0.0004 | 0.0004, 0.0001, 0.0001, 0.0001 |
| T2 C++ setSelection end | 0.0005 | 0.0002 | 0.0005 | 0.0005, 0.0001, 0.0002, 0.0001 |
| T3 C ABI EditBoxSelectAll | 0.0038 | 0.0023 | 0.0038 | 0.0038, 0.0024, 0.0022, 0.0020 |
| T3 C ABI EditBoxClearSelection | 0.0038 | 0.0015 | 0.0038 | 0.0038, 0.0016, 0.0013, 0.0014 |
| T4 handleEvent Ctrl+A editable | 0.0032 | 0.0026 | 0.0050 | 0.0032, 0.0019, 0.0017, 0.0050 |
| T4 handleEvent Ctrl+A read-only | 0.0040 | 0.0037 | 0.0047 | 0.0040, 0.0047, 0.0035, 0.0022 |
| T5 C++ setPasswordMode(true) | 0.0002 | 0.0000 | 0.0002 | 0.0002, 0.0000, 0.0000, 0.0000 |
| T5 C++ setPasswordMode(false) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0001, 0.0001 |
| T5 C ABI SetBool(password-mode,1) | 0.0011 | 0.0008 | 0.0011 | 0.0011, 0.0008, 0.0008, 0.0007 |
| T5 C ABI SetBool(password-mode,0) | 0.0008 | 0.0008 | 0.0008 | 0.0008, 0.0007, 0.0008, 0.0008 |
| T5 C++ setAlignmentMode(AM_CENTER) | 0.0004 | 0.0001 | 0.0004 | 0.0004, 0.0001, 0.0000, 0.0001 |
| T5 C++ setAlignmentMode(prev) | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0001 |
| T5 C ABI SetEnum(align,kAlignLowerCenter) | 0.0015 | 0.0011 | 0.0015 | 0.0015, 0.0011, 0.0010, 0.0010 |
| T5 C ABI SetEnum(align,prev) | 0.0011 | 0.0009 | 0.0011 | 0.0011, 0.0009, 0.0008, 0.0009 |
| T5 C++ setPlaceholder("large") | 0.0018 | 0.0017 | 0.0018 | 0.0018, 0.0017, 0.0016, 0.0017 |
| T5 C++ setPlaceholder("") | 0.0017 | 0.0016 | 0.0017 | 0.0017, 0.0016, 0.0017, 0.0016 |
| T5 C ABI SetString(placeholder,"large") | 0.0029 | 0.0027 | 0.0029 | 0.0029, 0.0028, 0.0027, 0.0027 |
| T5 C ABI SetString(placeholder,"") | 0.0030 | 0.0029 | 0.0031 | 0.0030, 0.0031, 0.0028, 0.0028 |

raw summary: `ops=22 worst_max=0.0205 ms limit=500.0 ms build=Debug`

### raylib / Release

| 操作 | cold | median | max | samples |
|---|---:|---:|---:|---|
| T2 C ABI EditBoxSetSelection 0 | 0.0010 | 0.0008 | 0.0010 | 0.0010, 0.0008, 0.0007, 0.0004 |
| T2 C ABI EditBoxSetSelection mid | 0.0008 | 0.0006 | 0.0008 | 0.0008, 0.0007, 0.0004, 0.0004 |
| T2 C ABI EditBoxSetSelection end | 0.0004 | 0.0004 | 0.0007 | 0.0004, 0.0004, 0.0004, 0.0007 |
| T2 C++ setSelection 0 | 0.0149 | 0.0001 | 0.0149 | 0.0149, 0.0001, 0.0001, 0.0001 |
| T2 C++ setSelection mid | 0.0000 | 0.0000 | 0.0001 | 0.0000, 0.0001, 0.0000, 0.0000 |
| T2 C++ setSelection end | 0.0001 | 0.0001 | 0.0003 | 0.0001, 0.0000, 0.0003, 0.0001 |
| T3 C ABI EditBoxSelectAll | 0.0036 | 0.0009 | 0.0036 | 0.0036, 0.0011, 0.0006, 0.0005 |
| T3 C ABI EditBoxClearSelection | 0.0008 | 0.0003 | 0.0008 | 0.0008, 0.0003, 0.0003, 0.0003 |
| T4 handleEvent Ctrl+A editable | 0.0009 | 0.0001 | 0.0009 | 0.0009, 0.0001, 0.0000, 0.0001 |
| T4 handleEvent Ctrl+A read-only | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0000 |
| T5 C++ setPasswordMode(true) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0001 |
| T5 C++ setPasswordMode(false) | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetBool(password-mode,1) | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0001 |
| T5 C ABI SetBool(password-mode,0) | 0.0001 | 0.0002 | 0.0002 | 0.0001, 0.0002, 0.0002, 0.0001 |
| T5 C++ setAlignmentMode(AM_CENTER) | 0.0000 | 0.0000 | 0.0001 | 0.0000, 0.0000, 0.0001, 0.0000 |
| T5 C++ setAlignmentMode(prev) | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetEnum(align,kAlignLowerCenter) | 0.0004 | 0.0002 | 0.0004 | 0.0004, 0.0002, 0.0002, 0.0002 |
| T5 C ABI SetEnum(align,prev) | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0001 |
| T5 C++ setPlaceholder("large") | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0000, 0.0001, 0.0001 |
| T5 C++ setPlaceholder("") | 0.0001 | 0.0000 | 0.0001 | 0.0001, 0.0000, 0.0000, 0.0000 |
| T5 C ABI SetString(placeholder,"large") | 0.0004 | 0.0002 | 0.0004 | 0.0004, 0.0002, 0.0001, 0.0002 |
| T5 C ABI SetString(placeholder,"") | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0002, 0.0001, 0.0002 |

raw summary: `ops=22 worst_max=0.0149 ms limit=100.0 ms build=Release`

### raylib / Debug

| 操作 | cold | median | max | samples |
|---|---:|---:|---:|---|
| T2 C ABI EditBoxSetSelection 0 | 0.0031 | 0.0011 | 0.0031 | 0.0031, 0.0012, 0.0011, 0.0011 |
| T2 C ABI EditBoxSetSelection mid | 0.0019 | 0.0011 | 0.0019 | 0.0019, 0.0011, 0.0011, 0.0011 |
| T2 C ABI EditBoxSetSelection end | 0.0018 | 0.0012 | 0.0018 | 0.0018, 0.0011, 0.0012, 0.0012 |
| T2 C++ setSelection 0 | 0.0002 | 0.0001 | 0.0002 | 0.0002, 0.0001, 0.0001, 0.0001 |
| T2 C++ setSelection mid | 0.0002 | 0.0002 | 0.0002 | 0.0002, 0.0002, 0.0001, 0.0001 |
| T2 C++ setSelection end | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0001, 0.0001 |
| T3 C ABI EditBoxSelectAll | 0.0039 | 0.0016 | 0.0039 | 0.0039, 0.0022, 0.0009, 0.0006 |
| T3 C ABI EditBoxClearSelection | 0.0026 | 0.0006 | 0.0026 | 0.0026, 0.0006, 0.0006, 0.0006 |
| T4 handleEvent Ctrl+A editable | 0.0018 | 0.0019 | 0.0026 | 0.0018, 0.0026, 0.0018, 0.0021 |
| T4 handleEvent Ctrl+A read-only | 0.0023 | 0.0014 | 0.0025 | 0.0023, 0.0025, 0.0006, 0.0006 |
| T5 C++ setPasswordMode(true) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0000, 0.0001 |
| T5 C++ setPasswordMode(false) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0001, 0.0001, 0.0000 |
| T5 C ABI SetBool(password-mode,1) | 0.0006 | 0.0003 | 0.0006 | 0.0006, 0.0003, 0.0003, 0.0004 |
| T5 C ABI SetBool(password-mode,0) | 0.0004 | 0.0004 | 0.0004 | 0.0004, 0.0004, 0.0004, 0.0003 |
| T5 C++ setAlignmentMode(AM_CENTER) | 0.0001 | 0.0001 | 0.0001 | 0.0001, 0.0000, 0.0001, 0.0001 |
| T5 C++ setAlignmentMode(prev) | 0.0000 | 0.0000 | 0.0001 | 0.0000, 0.0000, 0.0001, 0.0000 |
| T5 C ABI SetEnum(align,kAlignLowerCenter) | 0.0008 | 0.0006 | 0.0008 | 0.0008, 0.0006, 0.0005, 0.0006 |
| T5 C ABI SetEnum(align,prev) | 0.0005 | 0.0005 | 0.0005 | 0.0005, 0.0004, 0.0005, 0.0005 |
| T5 C++ setPlaceholder("large") | 0.0017 | 0.0016 | 0.0017 | 0.0017, 0.0008, 0.0015, 0.0016 |
| T5 C++ setPlaceholder("") | 0.0010 | 0.0009 | 0.0010 | 0.0010, 0.0009, 0.0009, 0.0008 |
| T5 C ABI SetString(placeholder,"large") | 0.0016 | 0.0014 | 0.0016 | 0.0016, 0.0014, 0.0013, 0.0013 |
| T5 C ABI SetString(placeholder,"") | 0.0015 | 0.0014 | 0.0015 | 0.0015, 0.0014, 0.0014, 0.0014 |

raw summary: `ops=22 worst_max=0.0039 ms limit=500.0 ms build=Debug`

## 3. 操作覆盖说明

- T2：C ABI `UICornerstone_EditBoxSetSelection` 与 C++ `CodeEditor::setSelection` 设置 0 / 中间（第 1262 行附近 8 字节选区，例如 `[mid, mid+8)`）/ 末尾，校验返回 1、C ABI 光标与选区状态、C++ 选中文本、全文/滚动/焦点/span/计数不变。
- T3：C ABI `EditBoxSelectAll` / `EditBoxClearSelection`，全选后检查光标与完整选中文本；清选区保持光标；不改变全文/滚动/span/焦点/`text-changed`/行索引重建计数。
- T4：`CodeEditor::handleEvent` Ctrl+A 可编辑与只读两路（前置 `setVisible(true)`/`setEnable(true)`/`setFocused(true)`，可编辑态后切换只读；只读后 TextInput 返回 false 且不改文本/选区）；只读连续清选区→Ctrl+A 覆盖在 4 次迭代中。
- T5：C++/C ABI 运行时继承入口 `password-mode`/`align`/`placeholder`（`setPasswordMode`/`setAlignmentMode`/`setPlaceholder`、`SetBool`/`SetEnum`/`SetString`）；每项包含恢复前中间态断言（`true`/`AM_CENTER`/`"large"`）与恢复后断言（`false`/`prev`/空），C ABI 返回 1，每次调用前后校验文本/选区/光标/滚动/焦点/span/计数保持不变。
- T6：小文本直接 C++ 选区/全选/清选区、Ctrl+A 可编辑/只读、只读 TextInput 与固定颜色/固定可视行像素断言（计时外）；`layoutRebuildCount`/`text-changed` 不因选区变化增加。
- T7：`EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 默认选区/全选/清选区路径功能回归（无严格耗时门禁）；源码核对以上派生类无新增 `updateTextOffset` 覆写。
- T8：每项操作独立判定硬门禁并打印样本参数、字体状态与明细；完整日志如下。

## 4. 原始日志

- SDL3 / Release：`Temp/cr25001_large_sdl3_release.log`
- SDL3 / Debug：`Temp/cr25001_large_sdl3_debug.log`
- SFML / Release：`Temp/cr25001_large_sfml_release.log`
- SFML / Debug：`Temp/cr25001_large_sfml_debug.log`
- raylib / Release：`Temp/cr25001_large_raylib_release.log`
- raylib / Debug：`Temp/cr25001_large_raylib_debug.log`

