# CR20261226001 设计：EditBox 系输入控件统一文本 Undo/Redo（含 TextArea/CodeEditor 与派生控件）

> 状态：**设计 v1.8（2026-12-30 镜像同步设计器闭环；2026-12-26 实施/自检/发布同步与独立代码检视闭环完成：第 4 轮全新独立只读检视通过（无阻塞）；三层次测试/三后端/全量 SDL3 Debug 回归 124 OK 0 FAILED；引擎项 closed，设计器项 closed）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261226001（设计器 closed（2026-12-27 联调闭环，见设计器清单）/ 引擎 closed（实施/自检/发布同步/独立代码检视第4轮通过））
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261226001（本 CR 引擎分析/设计记录）
> 类型：requirement（EditBox 系统一文本撤销/重做、多标签历史状态与焦点路由）
> 来源：设计器月度清单 CR20261226001（2026-12-26 初次提交；用户确认口径：引擎侧统一实现）
> 关联：`design/CR20261224001_CodeEditor_Design.md`（v1.12）、`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md`（Tab/Shift+Tab 缩进共用本设计的多 hunk 事务入口，v1.9 已实施完成）、`include/EditBox.h`、`src/EditBox.cpp`、`include/TextArea.h`、`src/TextArea.cpp`、`include/CodeEditor.h`、`src/CodeEditor.cpp`、`src/Bench.cpp`
> 约束：本 CR 已通过设计器评审（2026-12-26，无阻塞项）并完成引擎实施；不新增/改名核心 C++ 既有公开语义，不破坏 `onTextChanged`/`onEnter`/`onSelectionChanged`/数值提交回调契约；引擎不修改设计器仓库（设计器仓只读，仅 `release/` → `subModules/UICornerstone/` 交付同步通道）。

## 1. 背景与问题现状

- 设计器提出：`EditBox`/`TextArea`/`CodeEditor`（及可编辑派生控件）目前没有文本撤销/重做，`Ctrl+Z`/`Ctrl+Y` 未处理；设计器当前只在画布页全局轮询这两个快捷键处理画布 `commitUndo` 栈，代码编辑器页与输入控件内没有文本撤销；输入框内按 `Ctrl+Z` 容易同时触发宿主/画布撤销。
- 源码核实（2026-12-26 当前源码行号，实施前）：
  - `EditBox` 没有历史字段或 undo/redo API；`EditBox::handleEvent`（`src/EditBox.cpp:429` 起）的 `KeyDown` 只处理 `Ctrl+A/C/V/X`（`:513-524`）与 `Backspace/Del/方向/Home/End/Return`（`:526-575` 等），没有 `Ctrl+Z/Y`；`TextArea::handleEvent`（`src/TextArea.cpp:656` 起）只处理 `Ctrl+C/V/X`（`:856-879`），`Tab` 最终落到 `EditBox::handleEvent` 返回 false；`CodeEditor::handleEvent`（`src/CodeEditor.cpp:1825` 起）的 `Ctrl` 分支（`:1955-1980`）也没有 `Z/Y`。
  - 文本修改路径分散，不能只在 `handleEvent` 做历史：
    - `EditBox`：`TextInput` → `insertText`（`src/EditBox.cpp:301-319`，`insertText` 为 **protected virtual**（`include/EditBox.h:73`）；内部调用虚 `deleteSelectedText` 后再插入并触发一次 `text-changed`，但 `deleteSelectedText` 本身不触发回调）；`Backspace/Del` 直接擦除 `m_text` 并各自触发回调（`:526-566`）；`deleteSelectedText`（`:321-330`）不发回调；`cut`（`:766-772`）→ `deleteSelectedText`；`paste`（`:774-782`）→ `insertText`；`insertTextAtCursor` 仅 `TextArea` 有无回调的插入路径（`src/TextArea.cpp:1407-1413`）。
    - `TextArea`：`handleEvent` 的 `Return`（`src/TextArea.cpp:683-713`）直接改 `m_text`、`rebuildLines()` 并触发回调；`deleteSelectedText`（`:1213-1231`）改文本+重建行+回调；`insertText`（`:1415-1422`）调 `EditBox::insertText` 后再重建行；`setText`（`:1437-1442`）调 `EditBox::setText` 后重建行；`update()`（`:458-461`）检测到 `m_text != m_lastTextForRebuild` 时补重建行。
    - `CodeEditor`：`ceApplyTextReplace`（`src/CodeEditor.cpp:450-461`）增量更新行索引并调用 `ceClearStyleSpansForTextChange`（`:438-441`，清空全部 span + 后端文本缓存、更新 gutter），`ceNotifyTextChanged`（`:444-448`）触发回调；`setText`（`:483-496`）全量重建行索引/清 span、不触发 `text-changed`；`insertText`（`:498-514`）/`deleteSelectedText`（`:516-528`）/`paste`（`:530-548`）与 `handleEvent` 内的 `commitEdit`（`:1944-1952`，`Return/Backspace/Del` 使用）走 `ceApplyTextReplace` 后回调；`cut` 走继承的 `EditBox::cut` → 虚 `deleteSelectedText`。
    - 派生：`ComboBox::handleEvent`（`src/ComboBox.cpp:164-245`）可编辑模式把 `TextInput` 转给 `EditBox::handleEvent`，选项选择走 `selectItem/cycleSelection/setSelectedIndex` 等直接写 `m_text`（`:531-593,716-739`）；`NumericUpDown::handleEvent`（`src/NumericUpDown.cpp:102-156`）方向键/Page/Home/End/Return 调 `setValueInternal`/`commitEditBoxText`（`:206-232`），`setValueInternal` 内 `EditBox::setText(formatValue(...))` 还会清空历史（若按统一约定），`NumericUpDown` 自己另有一个隐藏的 `m_readOnly` 字段；`InlineEditBox`（`src/InlineEditBox.cpp:7-31`）复用 `EditBox` 编辑与 `finish(commit)` 回调。
  - 设计器多标签通过 `SetString("text")` / `setText` 切换文档（注：设计器原文常称 `text-content`，实为 `PropertyNames::kTextContent` 常量名，引擎实际键为 `"text"`）；`EditBox::setText`（`:698-705`）、`TextArea::setText`、`CodeEditor::setText` 都不保存旧历史，切页签会丢栈。
  - `Bench::handleEvent`（`src/Bench.cpp:91-112`）在子控件派发前拦截所有 `Tab`/`Ctrl+Tab`：`Ctrl+Tab` 作用于焦点作用域，无 Ctrl 时先 `commitEditOnTab()`（`include/ControlBase.h:512`，InlineEditBox 用于提交）再 `focusNext/focusPrev`；该入口与 CR20261226002 的 Tab 缩进交互见该设计，本文不改既有焦点遍历语义。
- 根因/缺口：缺少共享的增量编辑历史模型与统一编辑事务入口；各控件文本修改绕过统一收口，且 `setText`/派生程序化回填没有历史边界；宿主没有焦点路由查询；多标签共享控件没有历史快照/恢复机制。

## 2. 目标与非目标

### 2.1 目标

1. **共享增量历史放在 EditBox 层**（不只 `EditBox::handleEvent`）：`EditBox` 持有可复用文本历史，`EditBox`/`TextArea`/`CodeEditor` 及可编辑派生控件（可编辑 `ComboBox`、`NumericUpDown`、`InlineEditBox`）统一支持；以增量为单位，禁止每键整篇快照。
2. **统一公开 API + C ABI/Binding/DynamicApi/发布头**：
   - C++ 核心：`canUndo()/canRedo()/undo()/redo()/clearUndoHistory()`，以及不透明历史快照 `saveHistoryState()/restoreHistoryState()`；
   - C ABI：对应 `UICornerstone_EditBox*` 函数、快照句柄保存/恢复/销毁、焦点路由查询 `UICornerstone_GetFocusedEditInfo`；
   - C++ Binding：对应封装（新函数带旧 DLL 缺符号安全空指针守卫）、快照 RAII 句柄、焦点信息结构；`DynamicApi` 解析新符号；`release/binding/include` 与发布头同步。
3. **全部文本编辑路径统一入历史**：键入/IME 提交（一次提交事件算一步）、Backspace/Del、粘贴/剪切、Return、选区替换、程序化 `insertText`/`deleteSelectedText`（及 `TextArea::insertTextAtCursor`）等；连续单 Unicode 码点输入/Backspace 合并为一步；粘贴/删除/回车/Tab 等单步；每步保存替换区间、删除与插入片段、前后光标/选区；撤销/重做后恢复光标/选区并确保可见。
4. **上限与性能**：步数与总字节数具名常量上限（适配 2MB 文件）：`EditBox::kUndoMaxSteps = 256`、`EditBox::kUndoMaxBytes = 8 * 1024 * 1024`；`CodeEditor` 2MB/20,000 行样本单字符输入、撤销、重做不触发整篇 `setText`/全量行索引重建，Release 参考门禁见 §6.1 T13。
5. **快捷键与宿主路由**：聚焦的可编辑文本控件内部处理并消费 `Ctrl+Z`（undo）、`Ctrl+Y`/`Ctrl+Shift+Z`（redo）；提供宿主查询“当前聚焦是否 EditBox 系文本控件/是否可编辑/是否可撤销/可重做”的 `GetFocusedEditInfo`；避免输入框内 `Ctrl+Z` 触发宿主画布撤销。只读/不可编辑控件与历史空/无可撤销的情况按 §4.5 矩阵明确返回，不产生任何文本/历史修改。
6. **多标签历史保真**：提供 `saveHistoryState()`/`restoreHistoryState()`（C ABI/Binding 等价能力），快照包含 undo/redo 栈、当前选区/光标与文本指纹；`setText`/外部重载/清空文档为历史边界（清空历史、不作为可撤销步骤），保存不清历史；设计器可在切页签前保存、`setText` 切换后恢复。
7. **派生语义**：`NumericUpDown` 数值提交/格式化回写、`ComboBox` 选项选择与程序化文本回填不作为撤销步骤，提交/回填后历史按边界重置；可编辑 `ComboBox` 用户键入可撤销；`onTextChanged`/`onEnter`/`onSelectionChanged`/`onValueChanged` 既有契约保持。
8. **回归与交付**：三后端 Debug/Release 专项、`test_release_binding_probe`（新 API 成功路径与旧 DLL 缺符号安全）、全量回归、文档/用户手册/release 同步、独立代码检视闭环。

### 2.2 非目标

- 不实现富文本/剪贴板历史、跨进程持久化、崩溃恢复、撤销树分支/时间合并（coalescing by time）、跨控件共享栈；不新增命名备选方案 C 的集中式全局历史。
- 不改变既有默认编辑语义（除 §4.2 统一保证每次文本变化只触发一次 `text-changed` 的归一化修正外）：仍为 `TextInput` 插入、`Backspace/Del` 删除、`Return` 插入换行/触发 Enter 回调等；不实现自动缩进/括号匹配/多光标/查找替换。
- 不改 `setText` 的程序化契约（不触发 `text-changed`；光标置文末、清选区；CodeEditor 清 span 但保留样式定义；额外仅清空 undo/redo 历史并作为历史边界）。
- 不改变 CodeEditor 的 span 失效契约：任何文本变化（含 undo/redo）仍清空旧 span、通过一次 `text-changed` 让宿主重算并重提 span，不承诺自动保留旧字节区间 span。
- 不新增声明式 schema 属性（undo/redo 为运行时 API/快捷键，不是 JSON 属性）；不改布局/主题/截图默认外观；不修改设计器代码。
- 不改 `Bench::handleEvent` 的焦点遍历规则（`Ctrl+Tab`/`Tab` 焦点行为由 CR20261226002 单独设计；本 CR 只在既有按键事件中处理 `Ctrl+Z/Y`）。
- 不引入新的 `EventType` 或公开回调事件；复用 `text-changed`。

## 3. 方案选型

| 方案 | 描述 | 评估 |
|---|---|---|
| **A（采用）EditBox 统一增量历史 + 虚多 hunk 事务入口** | 历史状态/API/快照全部在 `EditBox`；所有派生通过受保护虚 `applyTextHunksToModel`/`isUndoRedoAllowedByMode`/`notifyTextChangedOnce` 接入；每步保存 `vector<TextEditHunk>` + 前后选区；统一 `text-changed` 通知 | 覆盖所有继承/派生入口与 CR26002 多行缩进；无需每个控件重复逻辑；改动集中在 EditBox 及少量派生接入点；可保证 CodeEditor 走 `ceApplyTextReplace`、TextArea 重建行；**采用** |
| B 每个控件各自实现历史 | TextArea/CodeEditor 各存栈 | 代码重复，派生 ComboBox/NUD/Inline 难统一，快照/焦点路由分裂；不采用 |
| C 整篇文本快照 per edit | 每步保存全文 | 2MB 文件内存/耗时不可接受；违背需求；不采用 |
| D 仅拦截 `handleEvent` 记录 | 在按键层记录编辑 | 遗漏程序化 `insertText/deleteSelectedText`、派生控件与 `TextArea` 直接改 `m_text` 路径；不采用 |

## 4. 方案设计

### 4.1 公开 API

#### 4.1.1 C++ 核心（`include/EditBox.h`，派生继承）

```cpp
class EditBox : public ControlImpl {
public:
    // CR20261226001：增量文本编辑历史（公开；派生控件继承）
    static constexpr int    kUndoMaxSteps = 256;                 // undo+redo 栈总步数上限
    static constexpr size_t kUndoMaxBytes = 8u * 1024u * 1024u;  // 历史片段+元数据预算总上限（8 MiB）
    static constexpr size_t kUndoHunkMetadataBytes = 64;         // 每个 hunk 元数据预算估计（计入 m_undoBytes）
    static constexpr size_t kUndoEntryMetadataBytes = 64;        // 每条目固定元数据预算估计（计入 m_undoBytes）

    bool canUndo() const;                 // 可执行 undo 且栈非空
    bool canRedo() const;                 // 可执行 redo 且栈非空
    bool undo();                          // 1=执行一次撤销；0=不可编辑/栈空/失败
    bool redo();                          // 1=执行一次重做；0=不可编辑/栈空/失败
    void clearUndoHistory();              // 清空 undo/redo 栈与合并组，不触发 text-changed
    bool isUndoRedoAllowed() const;       // 公开：enable && visible && isUndoRedoAllowedByMode()

    struct HistoryState;                  // 不透明历史快照（不可变）
    using HistoryStatePtr = std::shared_ptr<const HistoryState>;
    HistoryStatePtr saveHistoryState() const;                       // 有效控件总是返回非空快照（可空历史）
    bool restoreHistoryState(const HistoryStatePtr& state);         // 文本指纹匹配才恢复；不改文本/不回调

    // 测试钩子（不进 C ABI/Binding/发布头）
    int getUndoDepthForTest() const;
    int getRedoDepthForTest() const;
    size_t getUndoHistoryBytesForTest() const;
    friend struct EditBoxTestAccess;   // 白盒测试读取栈条目/hunk 偏移（定义于测试文件；不暴露 C ABI/Binding）
};
```

- `isUndoRedoAllowed()` 为公开查询：基类 `protected virtual bool isUndoRedoAllowedByMode() const { return !m_readOnly; }`，`ComboBox` 覆写为 `!m_readOnly && m_editable`，`NumericUpDown` 覆写为自身 `!m_readOnly`（不能读隐藏的基类 `m_readOnly`）；`isUndoRedoAllowed()` 再叠加 `m_enable && m_visible`。`canUndo()/canRedo()` 要求 `isUndoRedoAllowed()` 且对应栈非空；`undo()/redo()` 在非 allowed 时返回 false；C ABI `GetFocusedEditInfo.editable` 与 C++ 宿主均用此公开查询（避免受保护访问与只读 NUD/非可编辑 ComboBox 误判）。
- **`undo()/redo()` 栈迁移与回调顺序（防重入）**：
  0. 条件检查：`isUndoRedoAllowed()`、`!m_inUndoRedo`（内部重入守卫）、对应栈非空；任一不满足返回 false（不修改任何状态）。检查通过后置 `m_inUndoRedo=true`（RAII 守卫保证所有返回路径复位）。
  1. 应用前校验栈顶条目 hunk 偏移与期望片段（§4.6）；不一致则清空两栈/字节/合并组并返回 false，不修改文本/选区、不回调。
  2. **先摘出并完成全部栈状态迁移**：`entry = std::move(stack.back()); stack.pop_back();`；按逆/正向应用文本/缓存并写入 `entry.before`/`entry.after` 三选区字段、调用 `ensureSelectionVisible()`；把 `entry` 推入对侧栈（undo→redo、redo→undo）、更新 `m_undoBytes`、`m_mergeOpen=false`。这些步骤全部在通知回调之前完成。
  3. 最后调用 `notifyTextChangedOnce()`（`m_onTextChanged` 一次 + C 回调一次；CodeEditor 虚 hook 计数 +1）；回调返回后**不再读写/修正任何栈、字节或条目**，复位 `m_inUndoRedo` 返回 true。因此回调内重入 `setText`/`clearUndoHistory`/`setEditable` 清空的历史即最终状态（旧条目不会复活/写回）；回调内查询 `canUndo/canRedo` 看到迁移后的栈；回调内重入 `undo()/redo()` 因 `m_inUndoRedo=true` 直接返回 false（无副作用）。
- `clearUndoHistory()` 释放两个栈及其片段内存（可用 swap 清空），重置两栈预算统计 `m_undoBytes=0`/`m_mergeOpen=false`；不修改文本/选区/滚动/焦点，不触发回调，不改变 `readOnly`；可在 `text-changed` 回调中安全重入。
- 快照不透明且不可变，保存时拷贝栈条目、当前光标/选区与文本指纹（长度 + 64-bit FNV-1a）；`restoreHistoryState` 不修改当前文本，仅校验当前 `m_text` 指纹一致后替换 undo/redo 栈、按 §4.2.1 公式重算/恢复 `m_undoBytes`（与快照两栈预算一致）、重置 `m_mergeOpen=false` 并恢复快照中的光标/选区（必要时 `ensureCursorVisible`/`ensureCursorHorizontalVisible`），不触发 `text-changed`；不匹配返回 false 且文本/历史/选区/预算及 `m_mergeOpen`/合并组均不变。保存/恢复不要求可编辑：只读/不可编辑/禁用/隐藏控件均允许 save/restore（仅操作栈与选区/光标，不改文本、不回调），undo/redo 仍受 §4.5 `isUndoRedoAllowed()` 限制。
- 不提供公开的 `beginTransaction` 外部 API；CR20261226002 与内部多行缩进使用受保护事务入口（§4.2.2）。

#### 4.1.2 C ABI（`include/UICornerstoneAPI.h`，导出到发布 binding 头）

```c
/* CR20261226001：EditBox 系文本撤销/重做与历史状态 */
typedef struct UIEditHistoryState* UIEditHistoryStateHandle;

UICORNERSTONE_API int UICornerstone_EditBoxCanUndo(UIInstance instance, UIControlHandle ctl);
UICORNERSTONE_API int UICornerstone_EditBoxCanRedo(UIInstance instance, UIControlHandle ctl);
UICORNERSTONE_API int UICornerstone_EditBoxUndo(UIInstance instance, UIControlHandle ctl);
UICORNERSTONE_API int UICornerstone_EditBoxRedo(UIInstance instance, UIControlHandle ctl);
UICORNERSTONE_API int UICornerstone_EditBoxClearUndoHistory(UIInstance instance, UIControlHandle ctl);
UICORNERSTONE_API UIEditHistoryStateHandle UICornerstone_EditBoxSaveHistoryState(UIInstance instance, UIControlHandle ctl);
UICORNERSTONE_API int UICornerstone_EditBoxRestoreHistoryState(UIInstance instance, UIControlHandle ctl, UIEditHistoryStateHandle state);
UICORNERSTONE_API void UICornerstone_EditBoxDestroyHistoryState(UIEditHistoryStateHandle state);

/* 当前聚焦 EditBox 系控件路由信息（供宿主菜单/全局快捷键） */
typedef struct {
    UIControlHandle control;   /* 当前聚焦且属于 EditBox 系的控件句柄；否则 NULL */
    UIInstance instance;       /* control 的实际属主实例：焦点在 owner 时为 owner，焦点在子视口时为该子视口；无控件时 NULL */
    int editable;              /* 1=当前可编辑（可执行 undo/redo） */
    int canUndo;               /* 1=可撤销 */
    int canRedo;               /* 1=可重做 */
} UIEditFocusInfo;
UICORNERSTONE_API int UICornerstone_GetFocusedEditInfo(UIInstance instance, UIEditFocusInfo* outInfo);
```

- 对非 `EditBox`/失效/无关跨实例/空句柄：`CanUndo/CanRedo/Undo/Redo/ClearUndoHistory` 返回 0；`SaveHistoryState` 返回 NULL；`RestoreHistoryState` 返回 0；不崩溃、**不触发断言**。实现不得复用 `validateControl`/`editBoxOf`（Debug 下跨实例会 `assert(false)`；见 `src/UICornerstoneAPI.cpp:161-169,3773-3778`），须使用无断言 helper `findEditBoxNoAssert(instance, ctl)`：先 `instance && ctl && instance->ownsControl(ctl)` 命中本实例，否则遍历 `instance->children`（子视口）逐项 `child->ownsControl(ctl)`，命中后 `dynamic_cast<EditBox*>`；不遍历 owner/无关实例。全部新 EditBox 系 API（CanUndo/CanRedo/Undo/Redo/Clear/Save/Restore）以及既有 `UICornerstone_EditBoxCut/Paste/DeleteSelectedText`（从 `editBoxOf→validateControl` 迁移到该 helper，避免 Debug 跨实例断言）统一走该 helper；**仅本次语义变更的 Cut/Paste/Delete 迁移**，既有只读/选区访问器 `EditBoxCopy/SelectAll/SetSelection/ClearSelection/HasSelection/GetCursorPosition` 等保持既有 `editBoxOf` 路径（不在本 CR 行为改动范围，若需统一无断言另立 CR）。T9 在 Debug 下覆盖跨实例/非法句柄。
- **多视口焦点解析与实例口径**：`UICornerstone_GetFocusedEditInfo(instance, outInfo)` 的焦点头解析与 `keyboardTarget`（`src/UICornerstoneAPI.cpp:431-438`）一致：先看 `instance->focusManager->getCurrentFocused()`；若为空且 `instance->activeViewport != nullptr` 且其 `focusManager->getCurrentFocused() != nullptr`，取其作为焦点控件；再 `dynamic_cast<EditBox*>` 判定并填充。`instance` 为子视口时查看其自身焦点（其 `activeViewport` 为空）。**焦点在子视口时** `outInfo.control` 是子视口控件句柄，`outInfo.instance` 填该子视口实例（焦点在 owner 时 `outInfo.instance=instance`，无文本焦点时为 NULL）；`UIContext::ownsControl` 只查当前 context（`src/UIContext.cpp:44-65`），因此 `findEditBoxNoAssert` 允许 owner 实例查询其直接子视口句柄：宿主用 `GetFocusedEditInfo(owner, &info)` 后可直接将同一 `owner` 实例传给 `UICornerstone_EditBoxCanUndo/Undo/Redo/...`；用子视口实例查询/操作自身控件同样有效；owner 与子视口同时有焦点时 `GetFocusedEditInfo` 按上述顺序优先 owner（与键盘路由一致）；无关实例句柄仍拒绝。Binding `UICornerstone::GetFocusedEditInfo()`（见 §4.1.3）必须用 `outInfo.instance` 构造 `ControlState.instance`，使返回的 `Control` 通用方法与普通 `Control` 一致：`control.GetString/GetType/SetBool` 等经实际属主实例（owner 或子视口）通过既有 `validateControl`；owner wrapper 的 `EditBoxUndo/CanUndo/...` 仍可用 owner 实例+`findEditBoxNoAssert` 查子视口句柄。T9/T10/T12 增加多视口用例。
- 对合法 `EditBox` 系：`CanUndo/CanRedo` 返回 0/1；`Undo/Redo` 执行成功返回 1，否则（只读/不可编辑/栈空）返回 0；`ClearUndoHistory` 对合法控件返回 1（即使栈已空）；`SaveHistoryState` 返回有效非空句柄（空历史也可保存，用于快照覆盖清空语义）；`RestoreHistoryState` 成功 1，否则 0（指纹不匹配/非法句柄/不兼容）。
- `UICornerstone_EditBoxDestroyHistoryState(NULL)` 安全空操作；快照句柄不依赖控件实例存活，但同一句柄的保存/恢复/销毁按 UI 线程串行使用（与引擎单线程 UI 契约一致）。
- `UICornerstone_GetFocusedEditInfo(instance, outInfo)`：先做空安全——`outInfo!=NULL` 时先清零（`control=NULL, instance=NULL, editable=canUndo=canRedo=0`）；若 `outInfo==NULL`、`instance==NULL` 或 `instance->destroying` 返回 0。`instance` 有效时按上条多视口口径解析焦点（owner 自身焦点优先，否则 `activeViewport` 焦点；`instance` 为子视口取自身），并填 `outInfo.instance` 为焦点控件的实际属主实例（owner 或活动子视口）；当前焦点为 `EditBox`/`TextArea`/`CodeEditor`/`ComboBox`/`NumericUpDown`/`InlineEditBox`（即 `EditBox` 派生，涵盖 `dynamic_cast<EditBox*>`）时返回 1 且 `control` 为该控件句柄（即使只读/不可编辑/禁用/隐藏也返回句柄）、`editable` 取公开 `editBox->isUndoRedoAllowed()`（禁用/隐藏/只读/不可编辑时为 0）、`canUndo/canRedo` 取对应公开查询；焦点为空或非文本控件时保持清零并返回 0。**焦点为禁用/隐藏但仍被 FocusManager 持有的 EditBox 系控件**：返回 1 + 非空 `control` + `editable=0`；宿主按“control!=NULL 不触发画布撤销”规则会使该快捷键无操作（不编辑文本也不误撤销画布），与矩阵“控件自身禁用/隐藏返回 false”一致，T12 断言此语义。宿主可据此决定是否把全局 `Ctrl+Z` 路由给文本控件、是否让画布响应，以及菜单“撤销/重做”启用态。**推荐宿主全局快捷键只要 `GetFocusedEditInfo` 返回 1 或 `outInfo.control != NULL`（焦点在任意 EditBox 系控件内，含只读/历史空）就不触发画布撤销**；菜单启用态再用 `editable && canUndo/canRedo`；只读文本控件的引擎快捷键返回 false（见 §4.5），宿主按此规则不会误撤销画布。

#### 4.1.3 C++ Binding（`binding/include/UICornerstone.h` / `DynamicApi` / 实现）

- 新增 `Control` 之外的会话级方法（与 C ABI 一一对应）：
  ```cpp
  class EditHistoryState;   // RAII 包装：可默认构造（空/无效）、不可拷贝、noexcept 移动（源置空）、析构自动 Destroy；IsValid()/Handle()/Reset()（Reset 可重复/空安全）
  struct FocusedEditInfo {
      Control control;      // 无效若无 EditBox 系焦点
      bool editable = false;
      bool canUndo = false;
      bool canRedo = false;
      bool IsEditControl() const { return control.IsValid(); }
  };

  bool EditBoxCanUndo(Control& ctl);
  bool EditBoxCanRedo(Control& ctl);
  bool EditBoxUndo(Control& ctl);
  bool EditBoxRedo(Control& ctl);
  bool EditBoxClearUndoHistory(Control& ctl);
  EditHistoryState EditBoxSaveHistoryState(Control& ctl);
  bool EditBoxRestoreHistoryState(Control& ctl, const EditHistoryState& state);
  FocusedEditInfo GetFocusedEditInfo();
  ```
- `DynamicApi.h/cpp` 增加新函数指针与 `RESOLVE(...)`；Binding 实现必须对所有新函数指针判空：旧 DLL 缺符号时查询返回 false/NULL/空状态、`Undo/Redo/Clear/Restore` 返回 false、`Save` 返回无效 RAII 句柄、`GetFocusedEditInfo` 返回全零；释放函数（Destroy）在缺符号时勿调用空指针（raii 析构判空）。这与既有 EditBox 选区封装（无守卫）不同，新封装必须安全。
- `EditHistoryState` 生命周期由 Binding 管理；`restore` 不消耗句柄（可多次恢复）；跨实例传递按 C ABI 相同（仅依赖文本指纹匹配），建议同控件使用。**设计器集成契约（2026-12-26 评审非阻塞提醒）**：`EditHistoryState` 可默认构造、不可拷贝、`noexcept` 移动（移动后源无效）、提供 `IsValid()/Handle()/Reset()`（旧 DLL 缺符号时 `IsValid()==false`，恢复路径安全跳过），便于设计器 `CodeEditor::Buffer` 按页签直接持有 RAII 快照；多标签切换建议顺序 `SaveActiveCursor + SaveHistoryState → setText(目标文档) → ApplySyntaxHighlight/SetEditorCursor → restoreHistoryState → 恢复 scrollX/Y`（restore 位于 SetEditorCursor 之后保留原始选区；指纹不匹配返回 false 保留空历史不污染当前文本；程序化 SetText/外部重载/回滚/关闭页签清除对应 Buffer 快照，切回复原后可释放即时快照避免活动栈与快照双份占用）。`text-changed` 归一化对设计器 `OnTextChanged`/auto=2 断言影响、T13 不含回调重提 span（设计器联调另测完整帧耗时）均属联调协作，不改变引擎接口/门禁。
- `FocusedEditInfo.control` 的属性绑定：Binding 内部新增 `MakeControlWithInstance(UIInstance actual, UIControlHandle h)`（或等价重载），以 C ABI `UIEditFocusInfo.instance` 填入 `ControlState.instance`（焦点在子视口时为子视口实例，而非调用 wrapper 的 owner 实例）、`handle=outInfo.control`、`ownerImpl` 仍指向当前 wrapper 的 Impl（owner 生命周期覆盖其子视口实例）。**缓存键/复用约束**：现有 `MakeControl` 按 handle 缓存 `liveControls` 并复用已有 `ControlState`（`binding/src/UICornerstone.cpp:384-397`）；`MakeControlWithInstance(actual,h)` 不得复用 `state->instance != actual` 的旧缓存（`liveControls` 改按 `(UIInstance, UIControlHandle)` 建键，或按 handle 检查 instance 不一致时替换/新建对应状态），避免 owner wrapper 先 `FromHandle(childHandle)` 缓存 owner 实例后再查询焦点仍拿到错误 instance。这样返回的 `Control` 符合普通 `Control` 语义：`GetString/GetType/SetBool/SetInt` 等走 `actual` 实例经既有 C ABI `validateControl` 成功；owner wrapper 的 `EditBoxUndo/CanUndo/...` 使用 owner 实例+`findEditBoxNoAssert` 同样成功；子视口 wrapper 方法亦成功。缺符号/失败时 `FocusedEditInfo` 全空（`control` 无效）。T10 覆盖 owner `GetFocusedEditInfo` 返回子视口控件后对其调用通用 `GetString/GetType` 与对 owner wrapper `EditBoxUndo`。

### 4.2 增量历史数据模型

#### 4.2.1 数据结构（内部，`include/EditBox.h` protected/私有实现）

```cpp
struct TextEditHunk {
    int startBefore = 0;   // 编辑前文本中的字节起点（升序规范）
    int startAfter = 0;    // 编辑后文本中的字节起点（由前缀 delta 计算，撤销时使用）
    std::string removed;   // 被删除的旧字节（UTF-8 片段；可空）
    std::string inserted;  // 新写入字节（可空）
};
struct EditSelectionState { int cursor = 0; int selectionStart = 0; int selectionEnd = 0; };
enum class TextEditMergeKind : uint8_t { None, TypingInsert, TypingBackspace };
struct TextEditEntry {
    std::vector<TextEditHunk> hunks; // 升序、不重叠；单字符输入/退格为 1 个 hunk；多行缩进为多 hunk
    EditSelectionState before;
    EditSelectionState after;
    TextEditMergeKind mergeKind = TextEditMergeKind::None;
    bool mergeable = false;          // 仅连续单字符输入/退格可合并
};
```

- 历史容器：`std::deque<TextEditEntry> m_undoStack; std::vector<TextEditEntry> m_redoStack;`（或 deque）；`m_undoBytes` 统计两栈全部条目的预算字节：`Σ_entry [kUndoEntryMetadataBytes + Σ_hunk(kUndoHunkMetadataBytes + removed.size() + inserted.size())]`（`kUndoEntryMetadataBytes=kUndoHunkMetadataBytes=64`，把 vector/字符串对象与偏移元数据计入 8MiB 预算，避免仅计文本片段导致多 hunk 元数据无界；快照复制同口径字节）。`m_mergeOpen` 标记当前合并组是否仍可扩展。
- **偏移定义（只含此前 hunk 的前缀和，不含当前 hunk 自身 delta）**：对升序 hunk `i`，`startAfter_i = startBefore_i + Σ_{j<i}(inserted_j.size() - removed_j.size())`。单 hunk 插入/删除/替换均有 `startAfter == startBefore`（例：在位置 5 插入 `"ab"` 的 `startBefore=startAfter=5`；在位置 5 将 `"abc"` 替换为 `"X"` 的 `startBefore=startAfter=5`，该 hunk 的 delta=-2 只影响后续 hunk 的 `startAfter`）。正向/重做在 `startBefore` 处用 `inserted` 替换 `removed`；撤销在 `startAfter` 处用 `removed` 替换 `inserted`。
- **多 hunk 应用顺序**：正向/重做必须按 `startBefore` **降序**（从后往前）应用；撤销必须按 `startAfter` **降序**（从后往前）应用；禁止按升序直接使用原始 `startBefore`（前面的 hunk 改变长度会使后续偏移失效）。
- 不保存全文副本；历史内存 O(删除片段 + 插入片段)，不随文件总长度线性增长（除用户实际编辑过的字节）。
- 不存样式 span/行索引副本；撤销/重做重新经控件自身增量应用路径更新派生缓存。

#### 4.2.2 统一编辑收口（EditBox protected 虚 hooks）

```cpp
protected:
    virtual bool isUndoRedoAllowedByMode() const { return !m_readOnly; } // ComboBox/NUD 可覆写
    virtual void applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo);
    virtual void ensureSelectionVisible();
    virtual void notifyTextChangedOnce(); // 默认 m_onTextChanged + kEventTextChanged 各一次；CodeEditor 覆写保留计数
    // 单/多 hunk 事务提交入口；内部再次校验 isUndoRedoAllowed()（含 enable/visible/mode），返回 false 表示只读/非法/净零未提交（无任何副作用）：
    bool commitTextEdit(std::vector<TextEditHunk> hunks,
                        const EditSelectionState& after,
                        TextEditMergeKind mergeKind = TextEditMergeKind::None,
                        bool mergeable = false);
    void breakUndoMergeGroup();  // 光标/选区/非编辑动作/边界调用
    // 内部插入收口（protected 非虚，不改既有受保护 virtual EditBox::insertText 签名）：
    bool commitInsertText(const std::string& text, bool typing); // typing=true 仅 TextInput 调用
    void insertTextFromTyping(const std::string& text) { commitInsertText(text, true); }
    void commitSelectionOnly(const EditSelectionState& after); // 净零文本操作的选区收敛：写三字段+ensureSelectionVisible+breakUndoMergeGroup；无历史/无回调/不动栈
```

- `applyTextHunksToModel` 负责按 hunk 更新 `m_text` 及派生状态，不触发回调：
  - `EditBox`：正向/重做按 `startBefore` **降序**执行 `m_text.replace(startBefore, removed.size(), inserted)`；撤销按 `startAfter` **降序**执行 `m_text.replace(startAfter, inserted.size(), removed)`；之后 `loadFontInternal()`、`updateTextOffset()`。
  - `TextArea`：按上述正向/撤销降序等价方式应用 `m_text`（多 hunk 可单趟构建，见 CR26002 §3.2.4），先 `loadFontInternal()` 保留既有字体预加载（raylib CJK 等；不删除），再仅一次 `rebuildLines()`（一次事务只重建一次，不按 hunk 重复）、`m_lastTextForRebuild = m_text`、`updateVScrollBar()/updateHScrollBar()`；**不**调用 `EditBox::draw`/整篇测量；实现时移除 `TextArea` 现有 Paste/Cut/insertText/deleteSelectedText 等路径中在统一事务之后重复的 `rebuildLines()`/滚动刷新调用。
  - `CodeEditor`：正向/重做按 `startBefore` **降序**对每个非空 hunk 调 `ceApplyTextReplace(startBefore, removed.size(), inserted)`；撤销按 `startAfter` **降序**调 `ceApplyTextReplace(startAfter, inserted.size(), removed)`（增量行索引/缓存/清 span/更新 gutter）；全部 hunk 后 `updateVScrollBar()/updateHScrollBar()`；**不得调用 `setText`**，避免 `ceRebuildLineIndexFull`/`textCopyCount`；禁止按升序直接应用原始 `startBefore`。
  - `ensureSelectionVisible` 落到具体类：`EditBox` 默认 `updateTextOffset()`；`TextArea` 覆写调用 `ensureCursorVisible()+ensureCursorHorizontalVisible()`；`CodeEditor` 直接复用其既有覆写；保证 `m_cursorPosition` 可见（不假设 cursor 等于 selectionEnd）；不额外恢复历史滚动位置。
  - `notifyTextChangedOnce` 为受保护虚函数：`EditBox` 默认调用 `m_onTextChanged` 一次 + `fireCCallback(kEventTextChanged, String)` 一次；`CodeEditor` 覆写先 `++m_cePerf.textChangedEventCount` 再调基类（等价保留 `ceNotifyTextChanged` 计数），保证每次 `text-changed` 计数恰 +1；TextArea 不覆写（无该计数）。
- `commitTextEdit` 流程（返回 true=已提交并触发一次回调；返回 false=模式拒绝/非法/净零，无任何副作用）：
  0. **模式守卫**：若 `!isUndoRedoAllowed()`（包含 `enable && visible && isUndoRedoAllowedByMode()`）直接返回 false（只读/不可编辑/禁用/隐藏均不修改文本/历史/选区/滚动、不回调）；`setText` 是唯一明确允许于只读模式并清历史的程序化边界（走 `setText`，不经过 `commitTextEdit`）。
  1. **校验与净零判定（所有写操作前）**：捕获当前 `EditSelectionState before`；校验/规范化 hunk（升序、不重叠、边界 clamp/拒绝非法，按 §4.2.1 计算 `startAfter`）。**净零文本变化契约**：若有效 hunk 为空或所有 hunk 均 `removed == inserted`（字节级相同、文本无差异）→ 立即返回 false，**不修改文本/选区/光标/undo/redo 栈/`m_undoBytes`/`m_mergeOpen`，不修改滚动、不调用 `breakUndoMergeGroup`、不触发回调**；需要仅更新选区/断合并组的调用方（如 CR26002 单行相同空格串替换）不得调用 `commitTextEdit`，应改调 `commitSelectionOnly(after)`（或等价直接写入三字段+`ensureSelectionVisible()`+`breakUndoMergeGroup()`）。
  2. 通过 `applyTextHunksToModel(hunks, /*undo=*/false)` 应用文本与派生缓存；更新 `m_cursorPosition/m_selectionStart/m_selectionEnd = after`；调用 `ensureSelectionVisible()`。
  3. 记录历史（全部在回调前完成）：先清空 redo 栈（新编辑清空 redo，符合标准撤销树）并扣减被清空条目的预算字节；若 `mergeable && m_mergeOpen` 且可合并则更新栈顶条目（仅更新 `after`/hunk 扩展/预算增量，`entry.before` 不变；见 §4.3）；否则入栈并计入该条目完整预算（§4.2.1 公式）；`m_mergeOpen = mergeable`；执行上限淘汰（§4.4，淘汰时同步扣减被移除条目预算），保证 `m_undoBytes` 始终等于两栈公式和。
  4. 同步调用虚 `notifyTextChangedOnce()`（CodeEditor 计数 +1，`m_onTextChanged` 一次 + C 回调一次）；回调前文本/历史/选区已就绪；回调内重入 `setText`/`clearUndoHistory`/重新提交 span/查询 `canUndo/canRedo` 均按最终状态生效；回调返回后本流程不再读写栈/文本，避免覆盖重入结果。
- **插入来源区分（不改既有 public/受保护 virtual 签名）**：`EditBox::insertText(const std::string&)`（受保护 virtual，`include/EditBox.h:73`）及 `TextArea/CodeEditor::insertText`（public override 保持）签名保持不变，统一委托 `commitInsertText(text, /*typing=*/false)`（程序化/paste 路径：`mergeKind=None`、不可合并）；新增受保护非虚 helper `commitInsertText(text, typing)`/`insertTextFromTyping(text)`。`commitInsertText` 流程：① 先做模式守卫（`!isUndoRedoAllowed()` 直接返回 false）；**空文本边界**：`text.empty()` 时——`typing` 或无选区直接返回 false 无操作（不修改文本/选区/历史、不回调）；程序化/paste 且存在选区时保留既有 `EditBox/TextArea::insertText("")` 的删除选区语义，构造单 hunk `{removed=选区字节, inserted=""}` 走 `commitTextEdit(..., None, false)` 删除选区并触发一次回调（`CodeEditor::insertText` 既有空串早退保持不变，不进入此分支）；② **净零选区收敛**：若 `hasSelection()` 且当前选区字节与 `text` 完全相等（程序化/paste 粘贴相同文本、键入内容与选中文本相同、IME 覆盖相同文本），不调用 `commitTextEdit`，构造 `after={cursor=low+text.size(), selectionStart=selectionEnd=low+text.size()}` 并调用 `commitSelectionOnly(after)`，返回 true（文本未变：不产生历史、不回调、不改变 redo/bytes；未选中的插入不适用）；③ 否则把“删除当前选区 + 插入 text”合并为单个 hunk（`removed=`选区字节或空、`inserted=text`；`low = hasSelection() ? min(m_selectionStart, m_selectionEnd) : m_cursorPosition`），计算 `after` 三字段为 `start=low+text.size()` 且 selectionStart=selectionEnd=cursor=start，再走 `commitTextEdit`；当且仅当 `typing && !hasSelection() && text 恰为 1 个完整 UTF-8 码点` 时 `mergeKind=TypingInsert, mergeable=true`，否则（有选区替换、多码点 IME、程序化、paste）`None`、不可合并；`commitTextEdit` 返回 false（模式拒绝/非法/净零）时不留下任何副作用。**通用规则**：所有可能产生 `removed==inserted` 的调用方都必须在调用 `commitTextEdit` 前先做净零判定并改走 `commitSelectionOnly`（`commitTextEdit` 自身不负责净零选区收敛）。`insertTextFromTyping` 仅由 `handleEvent` 的 TextInput 分支调用（EditBox `src/EditBox.cpp:499`、TextArea `src/TextArea.cpp:669`、CodeEditor `src/CodeEditor.cpp:1839`；ComboBox/NUD/Inline 经 `EditBox::handleEvent` 进入），不走公开虚 `insertText`；paste（`EditBox.cpp:780`、`CodeEditor.cpp:543`）与宿主直接 `insertText` 走程序化 None 路径。因此连续单字符键入合并，而程序化/paste 永不合并。
- 所有编辑路径统一走 `commitTextEdit`（Backspace/删除/回车/粘贴等均按下列分类传 `TextEditMergeKind`/`mergeable`）：
  - `EditBox`：`TextInput`（经 `insertTextFromTyping`，单码点无选区 `TypingInsert` 可合并，多码点 IME `None` 单步）、`insertText`（受保护 virtual→程序化 `None`）、`deleteSelectedText`（`None`）、`cut`（`None`）、`paste`（经 `insertText` `None`）、`Backspace`（仅无选区且删除恰好 1 个完整 backward 码点时 `TypingBackspace` 可合并；带选区 Backspace 经 `deleteSelectedText` 为 `None`）、`Del`（`None`）。
  - `TextArea`：`TextInput`（经 `insertTextFromTyping`，同上分类）、`Return`（保持现有语义：在 `m_cursorPosition` 处插入 `\n`，不删除当前选区、不清选区字段、不调用 `m_onEnter`，`None` 单步；记录实际 hunk 与前后三选区/光标）、`deleteSelectedText`（`None`）、`insertText`（public override→程序化 `None`）、`insertTextAtCursor`（保持现有文本/选区语义：在 cursor 处插入、不替换/不清选区、cursor += len、选区字段不变；`None` 单步并触发一次 `text-changed`）、`paste`/`cut`（`None`）、`Backspace`（无选区单完整码点 `TypingBackspace` 可合并，带选区 `None`）、`Del`（`None`）；`setText` 仅走边界清历史。
  - `CodeEditor`：`TextInput`（经 `insertTextFromTyping`，同上）、`commitEdit`（Return 替换选区插入 `\n`、Backspace、Del；**均不调用 `m_onEnter`**；Return 命中“选区字节恰为 `\n` 且插入 `\n`”的净零分支不调用 `commitTextEdit`，改调 `commitSelectionOnly(after={cursor=start+1, selectionStart=selectionEnd=cursor})` 清选区/定位光标/断合并组/不产生历史与回调；其余 Return/Del 及带选区 Backspace 为 `None`，无选区且删除单个完整码点的 Backspace 为 `TypingBackspace` 可合并）、`insertText`（public override→程序化 `None`）、`deleteSelectedText`（`None`）、`paste`（`None`）、`cut`（`None`）、`Backspace`/`Del`；`setText` 仅走边界清历史；保持 `ceApplyTextReplace` 的 span 清除与行索引增量更新。
  - CR20261226002 Tab/Shift+Tab 多 hunk 编辑同样调用 `commitTextEdit`（`None` 不可合并、一次事务、一个历史步、一次 `text-changed`）。
- **回调归一化与 `onEnter` 契约**：所有实际改变文本的单次编辑事务恰触发一次 `text-changed`（包括程序化 `insertText`/`deleteSelectedText`/`insertTextAtCursor`、`cut`、Backspace/Del、undo/redo、Tab 缩进）；`setText` 保持不触发。现状中 `EditBox::deleteSelectedText`/`cut`/`TextArea::insertTextAtCursor` 不发回调、TextArea 选区替换可能经虚 `deleteSelectedText` + `insertText` 触发两次；统一收口后按一次语义执行（列入 §8.2 确认）。`onEnter` 既有契约保持：`EditBox::handleEvent` 的 Return 只调用 `m_onEnter`/kEventEnter、不修改文本；`TextArea`/`CodeEditor` 的 Return 分别插换行/替换选区插换行，**不调用 `m_onEnter`**；ComboBox/NumericUpDown 自身 Return 分支保持各自原回调；undo/redo/Tab 永不触发 `onEnter`。

### 4.3 合并、边界与派生控件语义

- **合并规则**：
  - `TypingInsert`：仅当自上次提交后无光标/选区/焦点变化、无选区替换、当前 `TextInput` 过滤后恰为 **1 个 UTF-8 码点**、插入位置紧邻上一条 `TypingInsert` 的末尾（`hunk.startBefore + inserted.size() == newPos`）、且 `m_mergeOpen=true` 时，合并为上一条（追加 `inserted`，**仅更新 `after` 选区/光标，`entry.before` 保持合并组首步前状态不变**；按 §4.2.1 公式对新增片段/元数据增量更新 `m_undoBytes`）。多码点 `TextInput`（包括多字符 IME 提交/粘贴式整段提交）为独立 `None` 事务一步。单码点 IME 提交与键入行为一致，可能与相邻连续键入合并（设计显式约定，见 §8 待确认项）。
  - `TypingBackspace`：仅当无选区、上一条为 `TypingBackspace`、连续单码点退格且删除位置紧邻时合并（向左扩展 hunk 删除范围：更新 `startBefore/startAfter/removed`；**仅更新 `after` 选区/光标，`entry.before` 保持合并组首步前状态不变**；按 §4.2.1 公式以新增片段/元数据增量更新 `m_undoBytes`）。Del、带选区删除、Cut、Paste、Return、多行缩进等均为 `None` 单步（不合并）。
  - 刷新 `m_mergeOpen=false` 的动作：鼠标按下/拖动/选区变化、方向键/Home/End/PageUp/PageDown、`setSelection/selectAll/clearSelection`、`setText`/外部重载、`clearUndoHistory`、`restoreHistoryState`、`undo`/`redo`、焦点变化（失焦/重新聚焦）、任何 `None` 类编辑、非文本属性边界提交；`paste`/`cut`/程序化 `insertText`/`deleteSelectedText` 不合并。实现必须覆盖派生自有路径：`TextArea::handleEvent`（`src/TextArea.cpp:748-1207`）与 `CodeEditor::handleEvent`（`src/CodeEditor.cpp:1875-2135`）直接改成员/焦点的位置均调用 `breakUndoMergeGroup()`；`CodeEditor::onFocusGained/onFocusLost`（`:1252-1261`）覆写未调用基类，须显式断开合并组；`ControlImpl::show/hide` 直接写 `m_visible`（`src/ControlBase.cpp:946-956`），`CodeEditor::setVisible`/`hide`（`src/CodeEditor.cpp:1238-1250`）又直接调用 `ControlImpl::setVisible/hide` 绕过 `EditBox`：实现时 `EditBox` 需覆写 `show/hide/setVisible` 在实际变化时断组，`CodeEditor` 的 `hide/setVisible` 覆写同样须显式断组或转调 `EditBox` 对应实现（`show` 经 `EditBox` 覆写）；`setReadOnly`（含 NUD 自身覆写）/`setEditable`/`setEnable`/`setVisible`/`show`/`hide` 仅在实际状态变化时断开（重复写同值不断开、不改历史、不回调）；测试覆盖 TextArea/CodeEditor 点击、方向键、失焦/重聚焦及 enable/visible/show/hide/readOnly/editable 变化与重复同值不断合并。
- **历史边界与派生重置**：
  - `EditBox::setText`、`TextArea::setText`、`CodeEditor::setText`：清空 undo/redo 与合并组；`setText` 不触发 `text-changed`、不入栈、不记录为可撤销步骤。
  - 外部重载/清空文档由宿主调用 `setText` 实现（同一契约）；**保存不清历史**（保存是宿主文件操作，不调用引擎历史 API）。
  - **只读/不可编辑/禁用/隐藏边界（分类统一）**：文本编辑入口以 `isUndoRedoAllowed()`（`enable && visible && isUndoRedoAllowedByMode()`）为总守卫；`isUndoRedoAllowedByMode()` 为 false 的情形：只读 `EditBox`/`TextArea`/`CodeEditor`；非可编辑 `ComboBox`；只读 `NumericUpDown`（按自身 `m_readOnly`）。**（a）自由文本编辑入口**（TextInput/IME、Backspace/Del、TextArea/CodeEditor Return 的换行/文本替换、paste/cut、程序化 `insertText`/`deleteSelectedText`/`insertTextAtCursor`、Tab/Shift+Tab 缩进、undo/redo、NumericUpDown 文本键入/Return 提交）在 `!isUndoRedoAllowed()` 时于入口直接返回无操作（`commitTextEdit` 再兜底）：不修改文本/历史/选区/滚动，不触发 `text-changed`/`onValueChanged`，不写剪贴板（`cut` 在 `copy` 前判断）；`setSelection/selectAll/clearSelection`/copy/`setText` 仍允许（`setText` 清历史、不回调）；`canUndo/canRedo` 返回 false、`undo/redo` 返回 false、快捷键不消费返回 false（§4.5）；历史栈保留，恢复可编辑后可用（除非随后 `setText`/`clearUndoHistory`）。**（b）选项选择/程序化回填路径**（不是自由文本编辑，保持既有语义且不受只读/不可编辑禁用）：`ComboBox` 的 `selectItem`、`cycleSelection`、Up/Down/Wheel/下拉点击、`setSelectedIndex`、`setSelectedValue`、`setItems/clearItems/removeItem`、`setText/SetString("text")`、`restorePreviousSelection`，以及可编辑 `Return` 命中项经 `selectItem` —— 无论 `m_editable` 与 `m_readOnly` 组合（含默认非可编辑、可编辑+只读）均允许修改 `m_text`/选中项，`onSelectionChanged` 等既有回调保持；它们不入 undo 历史且在修改文本/触发回调前先清空历史并断开合并组（`restorePreviousSelection` 仅非可编辑取消弹窗调用，防御性清历史）；`selectItem` 等不再写新历史。`NumericUpDown` 的程序化 `setValue/stepValue` 仍允许（经 `setValueInternal`→`EditBox::setText` 清历史），只读仅禁文本编辑/undo/redo。**（c）非编辑既有回调**：只读 `EditBox`/`InlineEditBox` 的 Return 仍按既有契约触发 `m_onEnter`/`kEventEnter`（不修改文本，不是编辑回调，不抑制）；TextArea/CodeEditor Return 属文本编辑在只读下拒绝且不触发 `onEnter`；`restoreHistoryState` 在只读/不可编辑下仍允许（只恢复栈/选区/光标、不改文本）；`setEditable(bool)` 任一次状态变化（true↔false；仅实际变化时清空，重复同值无副作用）均清空历史并断合并组，确保非可编辑期间 restore 的快照不会在切回可编辑后暴露；`setReadOnly`/`setEditable`/`setEnable`/`setVisible` 实际状态变化时断开合并组。C ABI `UICornerstone_EditBoxCut/Paste/DeleteSelectedText` 使用 `findEditBoxNoAssert` 解析并以 `isUndoRedoAllowed()` 守卫，非法/无关句柄/只读/不可编辑/禁用/隐藏返回 0 且无副作用（不写剪贴板），合法可编辑执行并返回 1；`EditBoxCopy`/`copy()` 只读仍允许。
  - 所有文本/历史/选区写入均为 UI 线程同步；历史片段仅驻留进程内存，不写磁盘；`clearUndoHistory`/快照销毁释放相应内存。
- **派生控件语义**：
  - `ComboBox`：
    - 覆盖 `isUndoRedoAllowedByMode()` = `!m_readOnly && m_editable`；`setEditable(false)` 与 `setEditable(true)` 在实际状态变化时均清空历史并断开合并组（重复同值无副作用），保证非可编辑期间即便 `restoreHistoryState` 注入了快照，切回可编辑也从空历史开始；非可编辑模式正常操作为历史为空。
    - 可编辑模式用户键入/退格/Del/粘贴/剪切/IME（走 `EditBox` 路径）入历史，可撤销/重做；撤销/重做触发一次 `text-changed`，不改变 `m_selectedIndex`、不触发 `onSelectionChanged`（文本选区变化不触发选项回调）。
    - 选项选择/程序化回填均**不**入历史且清空历史：`selectItem`、`cycleSelection`、`setSelectedIndex`、`setSelectedValue`、下拉列表点击（经 `selectItem`）、可编辑 `Return` 命中选项（`selectItem`）、`setItems`/`clearItems`/`removeItem`、`setText`/`SetString("text")`（所有选项选择/回填路径 `selectItem`/`cycleSelection`/`setSelectedIndex`/`setSelectedValue`/可编辑 Return 命中/下拉点击均在写入 `m_text`/`m_selectedIndex` 与触发 `onSelectionChanged` 之前调用统一 `resetOptionHistory()` 清历史+断合并组；`setItems/clearItems/removeItem`/`setText`/`restorePreviousSelection` 同样清历史；`onSelectionChanged` 回调查询看到清空后的历史）；**`restorePreviousSelection`（仅非可编辑模式取消弹窗调用）实际直接写 `m_text`（恢复旧选中项 label 或清空）**，属程序化边界：实现时防御性清空历史并断开合并组（非可编辑模式历史已因 `setEditable(false)` 为空，不产生可撤销步骤），保持现有不触发 `text-changed`/`onSelectionChanged` 的行为；T8 覆盖取消弹窗恢复与空历史断言。可编辑 `Return` 无匹配项：保留输入文本，`m_selectedIndex=-1`，不新增文本历史步（文本未变，历史保留）；有无匹配均不触发 `onEnter`（ComboBox 自有分支）。既有 `onSelectionChanged`/`onTextChanged` 契约不变。
  - `NumericUpDown`：覆盖 `isUndoRedoAllowedByMode()` = 自身 `!m_readOnly`（不得读被隐藏的 `EditBox::m_readOnly`）；`setReadOnly` 状态变化时断开合并组；用户键入/退格/Del/粘贴/剪切入历史；只读 NUD 经 C ABI `EditBoxPaste/Cut/DeleteSelectedText` 或公开方法均被入口守卫/`commitTextEdit` 模式拒绝（不写剪贴板/文本，返回 0/无操作；修复原基类 `m_readOnly` 未同步导致只读仍可被 C ABI 写入的问题，测试覆盖）；箭头/Page/Home/End `stepValue`、`setValue` 经 `setValueInternal`→`EditBox::setText(formatValue(...))` 强制清空历史；`Return` 的 `commitEditBoxText` 在非法文本分支 catch 内直接 `EditBox::setText(formatValue(m_value))`（`src/NumericUpDown.cpp:229-231`）清历史，`onFocusLost()` 调用 `EditBox::onFocusLost(); commitEditBoxText();`（`:255-259`，失焦提交/格式化也清历史）均不作为撤销步；程序化 `setValue`/`stepValue` 在只读下仍允许（与文本编辑入口区分，经 `setValueInternal` 清历史）；`onValueChanged` 回调时机与次数保持。`setValueInternal` 期间若从用户键入触发 `commitEditBoxText`，先清历史，再按新格式化文本作为基线（不可再撤销回编辑前的原始输入）；需显式测试。注意 `NumericUpDown::setReadOnly` 隐藏基类同签名非虚入口：经 `NumericUpDown*`/属性/C ABI 设置生效；若宿主经 `EditBox*` 基类指针调用 `setReadOnly` 只写被遮蔽的基类字段（既有语义），应经 NUD 类型/属性通道；实施时可评估同步基类字段或虚化入口。
  - `InlineEditBox`：继承 `EditBox`，活跃编辑期间键入/删除/粘贴等入历史，可撤销/重做；`finish(commit/cancel)` 回调语义不变（默认保留历史至下次 `setText` 边界，宿主可显式 `clearUndoHistory`）；`setEditActive` 本身不清历史，历史边界来自宿主每次 `beginEdit` 新建对象并 `setText`（如 `ListView.cpp:1531-1537`、`TreeView.cpp:2056-2064`）或显式 `setText`；不新增专用 API。是否在 `finish` 清历史见 §8 确认。
  - `TextArea`/`CodeEditor`：继承历史；`CodeEditor` 撤销/重做清空 span 并按既有契约触发一次 `text-changed`（`cePerf.textChangedEventCount` +1），宿主在回调中重提交 span；`TextArea` 撤销/重做调用 `rebuildLines`/滚动条更新一次；`onEnter` 仅按上述各控件既有 Return 契约触发（TextArea/CodeEditor 的 Return 不调用 `onEnter`），undo/redo 永不触发。
- **快照与多标签工作流**（设计器 `CodeEditor` 切页签）：
  - `saveHistoryState()` 在切走前保存：`st = saveHistoryState()`（同时记录当前文本/选区由控制自身保持；快照含选区与文本指纹）；切到另一页签 `setText(tabBText)`（清空当前历史，不把切换记为可撤销步骤）；切回时宿主 `setText(savedTabAText)` 后调用 `restoreHistoryState(st)`；由于 `setText` 会清空历史且光标置文末，`restore` 校验 `savedTabAText` 指纹一致后恢复栈和快照光标/选区，随后宿主可按原有方式刷新语法高亮/滚动（`restore` 不改文本、不回调）。
  - 切换页签期间宿主不得在 `setText(savedTabAText)` 与 `restore` 之间做文本编辑；指纹不匹配时 `restore` 返回 false 且当前文本/历史/选区保持原样，避免把旧页签偏移应用到新文本。
  - 快照保存可多次、互不共享可变状态（`HistoryState` 不可变），销毁由 RAII/C ABI Destroy 负责；快照大小受同一历史预算约束（≤8MiB，含文本片段与 hunk/条目元数据估计，按 §4.4 公式；≤256 步；不含全文副本，仅 8 字节指纹+长度）；快照复制同口径预算，不另行放大内存。

### 4.4 上限、淘汰与内存

- 常量：`kUndoMaxSteps = 256`、`kUndoMaxBytes = 8 * 1024 * 1024`、`kUndoHunkMetadataBytes = 64`、`kUndoEntryMetadataBytes = 64`（两栈合计 count/预算 bytes；`m_undoBytes` 按 §4.2.1 公式包含文本片段 + hunk/条目元数据预算估计）。上限为具名常量，测试与文档引用常量名，不写死魔法数。
- 每次提交/合并后：若总步数超过步数上限或总字节超过字节上限，从 `m_undoStack` 队首淘汰最旧条目并扣减字节；redo 栈在非 undo/redo 操作时为空（新编辑清空），undo 后移动条目不会增加条目字节总量；若单条新事务自身预算字节（片段 + 元数据估计）超过 `kUndoMaxBytes`，按严格上限清空历史且不保留该条（对 2MB 文件最坏单事务“整选区替换”约 4MiB 片段 + 单 hunk 元数据 < 8MiB，仍在预算内；20k 行多 hunk 事务约 1.3MiB 预算亦在预算内；如果外部输入更大文本则该超大编辑不可撤销，文档记录）。合并扩展后若超预算字节也按同规则淘汰/清空；任何清空历史路径（单条超预算清空、淘汰后栈被清空）同时重置 `m_mergeOpen=false`，合并前必须检查对应栈非空且 `m_mergeOpen==true`。
- 测试钩子可读取 undo/redo 深度与预算字节统计（`getUndoHistoryBytesForTest()` 按含元数据的公式）；不暴露内部容器地址。

### 4.5 快捷键与焦点路由矩阵

| 焦点控件状态 | Ctrl+Z（无 Alt） | Ctrl+Y / Ctrl+Shift+Z | 返回值/宿主路由 |
|---|---|---|---|
| 可编辑 `EditBox`/`TextArea`/可编辑 `ComboBox`/非只读 `NumericUpDown`/`InlineEditBox`/`CodeEditor`（且 focused、enable、visible） | 执行 undo；栈空则无操作 | 执行 redo；栈空则无操作 | 均 **消费并返回 true**（即使栈空/无操作，也阻止输入框内 Ctrl+Z 穿透到画布撤销）；undo/redo 成功时恰好一次 `text-changed`；栈空不触发回调 |
| 上述控件只读或不可编辑（只读 TextArea/CodeEditor/EditBox、非可编辑 ComboBox、只读 NUD） | 不执行任何操作 | 不执行任何操作 | **不消费并返回 false**（不误消费，让宿主按 `GetFocusedEditInfo.editable=0` 决定路由；文本/历史/选区/焦点不变）；`canUndo/canRedo==false`、`undo()/redo()==false` |
| 未聚焦/禁用/隐藏该控件 | 不处理 | 不处理 | 返回 false |
| 焦点为非 EditBox 控件或 null | 不处理 | 不处理 | 返回 false；`GetFocusedEditInfo` 返回 0 且字段清零 |

- 快捷键修饰：`Ctrl` 必须按下、`Alt`/`Gui` 不参与（带 Alt/Gui 时不按 undo/redo 处理，交还宿主/系统）；`Shift` 仅区分 `Ctrl+Shift+Z=redo`；`Ctrl+Z`（Shift 未按）=undo；`Ctrl+Y`=redo；`Ctrl+Shift+Y` 不绑定（不消费）。
- 处理位置：`EditBox::handleEvent` 在处理 `A/C/V/X` 前统一识别 Z/Y；`TextArea::handleEvent` 未处理的 Ctrl 组合会落到 `EditBox::handleEvent`，并在 `Return` 等分支前优先调用共享快捷键处理（避免被其它键分支吞掉）；`CodeEditor::handleEvent` 的 `Ctrl` 分支显式调用共享处理（其不回落基类 `handleEvent`）；三者均保证可编辑控件返回 true、只读/不可编辑返回 false。`NumericUpDown::handleEvent` 只读早退已对 KeyDown/TextInput 返回 false（`src/NumericUpDown.cpp:103-110`），保持现状即可满足只读矩阵（无需放开 Z/Y）；其 `isUndoRedoAllowedByMode()` 按自身 `m_readOnly` 覆写即可。
- 宿主路由：`GetFocusedEditInfo` 返回当前聚焦 `EditBox` 系控件句柄与 `editable/canUndo/canRedo`（`editable` 取公开 `isUndoRedoAllowed()`）；推荐宿主菜单项启用条件 `editable && canUndo/canRedo`；**全局快捷键只要焦点为任意 EditBox 系控件（`GetFocusedEditInfo` 返回 1 或 `outInfo.control != NULL`，含只读/不可编辑/历史空）就不执行画布撤销**，避免输入框/代码查看器内 Ctrl+Z 误撤销画布；可编辑控件自身消费并返回 true，只读/不可编辑控件引擎返回 false 由宿主按上述规则忽略；`Undo/Redo` API 对只读控件返回 0 不修改。可调用 `EditBoxUndo(info.control)` 执行菜单动作（无需控件当前仍聚焦；只要控件可编辑且栈非空）；多视口下 `GetFocusedEditInfo(owner)` 返回活动子视口控件时，同一 owner 实例可直接调 `EditBoxCanUndo/Undo/...`（§4.1.2 `findEditBoxNoAssert` 支持 owner 查子视口句柄）；焦点为禁用/隐藏但仍被 FocusManager 持有的 EditBox 系时 `GetFocusedEditInfo` 返回非空 control 且 editable=0，宿主 control!=NULL 不撤画布、控件自身快捷键返回 false，结果无操作（显式 T12 断言）。
- 历史空的可编辑控件：消费快捷键并返回 true（无操作），避免空历史时把 `Ctrl+Z` 穿透给画布；`canUndo/canRedo` 返回 false 供菜单置灰。

### 4.6 快照的文本指纹与数据一致性

- 指纹：`uint64_t fingerprint = FNV-1a64(m_text)` + `size_t textBytes = m_text.size()`；保存/恢复时在 UI 线程计算；仅在快照保存/恢复（切标签低频）做 O(n)，不影响每次按键 O(edit) 路径。
- **快照恢复指纹不匹配**：`restoreHistoryState` 校验文本长度/指纹，不一致直接返回 false，**当前文本/undo/redo 历史/选区/光标完全不变**（不清空当前历史），不进行部分恢复。
- **undo/redo 栈条目校验（与快照恢复分开）**：应用栈顶条目前校验 hunk 偏移与期望片段（redo 按 `startBefore` 降序验证当前文本在对应位置等于 `removed`（空则校验边界）；undo 按 `startAfter` 降序验证当前文本等于 `inserted`（空则校验边界））；若不一致说明存在绕过统一编辑入口的外部文本修改，清空 undo/redo 历史与合并组并返回 false，不修改文本/选区、不回调，避免破坏文本。
- 快照与 `setText` 的配合：快照不捕获样式 span/行索引/滚动；切回后由 `setText` 重建 CodeEditor 行索引、清 span，宿主重提高亮；`restore` 仅恢复历史与选区/光标；`ensureSelectionVisible` 可触发滚动跟随，宿主如需保持页签滚动可在外层恢复（与设计器现有保存/恢复滚动一致）。

## 5. 兼容、风险与限制

1. **核心 vtable/类布局变化**：`EditBox` 新增历史成员、虚 hooks（`isUndoRedoAllowedByMode`/`applyTextHunksToModel`/`ensureSelectionVisible`/`notifyTextChangedOnce`）及方法；`ControlBase.h` 仅在 CR20261226002 中增加 `handleTabKey`（若同批实施）；核心库与核心 C++ 宿主需同批重编译（与既有虚化口径一致）；不改变 release C ABI 既有符号，新增 C ABI 函数为追加导出，Binding 新符号带旧 DLL 缺符号守卫。
2. **回调语义归一化**：统一收口后每次实际文本修改恰触发一次 `text-changed`（修复现有 `EditBox::deleteSelectedText`/`cut` 不通知、TextArea 选区替换可能两次通知的差异）；`setText` 仍不通知；`onEnter`/`onSelectionChanged`/`onValueChanged` 触发时机与次数保持。需检查既有测试依赖（`test_cr_code_editor` 的 `textChangedEventCount`、`test_editbox` 等）并更新必要断言。
3. **只读与派生 `isReadOnly()` 遮蔽**：`NumericUpDown` 自带 `m_readOnly`/`setReadOnly/isReadOnly` 隐藏 `EditBox` 版本；历史权限必须通过虚 `isUndoRedoAllowedByMode()` 覆写判定，不能用 `EditBox::isReadOnly()` 单独判断，避免只读 NUD 仍可撤销。
4. **CodeEditor span 契约**：undo/redo 会使旧 span 失效并清空（与任何文本修改一致）；`text-changed` 一次触发设计器重算高亮；若宿主不重提交则无样式，但不会出现错位旧 span。2MB 文本单字符编辑/撤销/重做使用 `ceApplyTextReplace` 增量路径，无整篇 `setText`/`textCopyCount`/`layoutRebuildCount`；只有用户执行超大整篇替换时由字符串替换本身 O(n) 成本承担，但不重建行索引全量。
5. **多标签快照限制**：快照仅绑定当前控件文本指纹，不包含全文；宿主切回时需先恢复对应文本再 restore；恢复失败不清空当前历史/文本。快照句柄不能被两个线程并发使用；C ABI Destroy 后不得再使用句柄（宿主责任；Binding RAII 管理）。
6. **密码模式/安全**：密码 `EditBox` 的撤销片段保存实际文本于进程内存（`m_text` 本身即内存明文）；不写入磁盘/快照之外；`clearUndoHistory()`/销毁释放片段；密码模式不影响历史记录的撤销/重做（不通过剪贴板脱敏）；如需更强内存擦除可后续另立安全增强。
7. **内存上限**：每控件历史文本片段上限 8MiB + 最多 256 条/其 hunk 元数据（有界）；多标签快照各保存一份栈（含同类有界元数据），宿主负责释放切走页签不再需要的快照；大文本每键仅 O(1) 增量，不产生全文副本。
8. **IME 单字符提交合并**：当前 `TextInput` 无显式 IME 标志，单码点 IME 提交按单字符键入合并（多码点提交独立单步）；若设计器/用户要求所有 IME 提交都单独成步，需额外事件标记（列为 §8 确认项）。
9. **状态恢复与滚动**：undo/redo 只恢复选区/光标并调用既有 `ensureCursorVisible/ensureCursorHorizontalVisible`；不保存原滚动值，长文档撤销后滚动可能随光标最小跟随移动（保持现有编辑/光标跟随语义）。
10. **旧 DLL Binding**：新函数缺符号时安全返回 false/空句柄；`release/binding/include` 更新后 `PropertyNames` 常量数不变（本 CR 不新增属性键），新增 C ABI 函数进入导出头/DynamicApi；`test_release_binding_probe` 增加新函数成功/缺符号用例。

## 6. 自动化测试与验收计划

### 6.1 新增专项测试 `test/test_cr_edit_undo_redo.cpp`

新增测试（注册 `test/CMakeLists.txt`，`TestRunMain`/`auto=5`，窗口测试带 `timeout 30`），三后端 Debug/Release 执行；使用 `TestInstance` 与真实输入事件/键盘事件（含 InputBackend 剪贴板注入）。白盒断言通过 `EditBox` 声明 `friend struct EditBoxTestAccess` 的测试辅助（定义于测试文件，可读 `m_undoStack/m_redoStack` 条目、hunk `startBefore/startAfter/removed/inserted`；不暴露 C ABI/Binding）完成；辅助验证 `commitTextEdit` 净零契约。测试分组与关键断言：

| 编号 | 场景 | 关键断言 |
|---|---|---|
| T1 | EditBox 基础历史/合并 | 键入连续单字符合并为 1 步（`getUndoDepthForTest()==1`）；undo 一次还原整段、redo 恢复，光标/选区正确；中途方向键/点击/选区分隔后新键入另起一步；**连续 Backspace 合并为 1 步后 undo→redo 文本与三选区/光标精确恢复到合并组首步前/最后一步后的状态**（`entry.before` 不随合并改写）；`text-changed` 每步恰一次；`setText` 清空历史且不入栈/不回调 |
| T2 | EditBox 删除/粘贴/剪切/IME | Backspace 连续单码点合并（合并后 undo/redo 文本与三选区/光标精确恢复）、Del 单步、选区删除单步、Paste 多字符单步、Cut 单步（含剪贴板内容校验）、多码点 TextInput 单步；UTF-8 多字节字符删除/插入/选区边界不产生半个码点；undo/redo 后选区与光标恢复，回调一次；另经 `EditBoxTestAccess` 断言单 hunk 插入/删除/替换 `startAfter==startBefore`、多 hunk `startAfter` 前缀和算例（首 hunk 0 偏移、后续 hunk 含前序 delta），并验证 `commitTextEdit` 净零（removed==inserted）返回 false 且不改进度/选区/redo/bytes/不回调；**选区相同文本粘贴/键入/IME 覆盖**：选区文本==输入文本时不清历史/不回调/不产生 undo 步，但清选区并把光标移到 `low+text.size()`、调用 ensure/断合并组（后续键入独立步）、redo 保留；不同文本正常替换；`EditBox::insertText("")`：带选区删除选区（1 历史步/1 回调）、无选区 no-op（无历史/无回调） |
| T3 | EditBox 快捷键/只读/历史空 | 聚焦可编辑：Ctrl+Z/Y/Ctrl+Shift+Z 被消费（返回 true），undo/redo 与栈空无操作行为正确；只读/不可编辑控件快捷键返回 false、不修改；只读期间 `isUndoRedoAllowed()==false`、`canUndo/canRedo==false`、`undo/redo==false`；只读模式下 `insertText`/`deleteSelectedText`/`insertTextAtCursor`/C ABI Paste/Cut/DeleteSelectedText 均无文本/历史/选区/回调变化，`setText` 仍允许并清历史；恢复可编辑后保留历史可继续（状态变化才断合并组）；非聚焦/禁用/隐藏不处理；`GetFocusedEditInfo` 对 EditBox/TextArea/CodeEditor/ComboBox/NUD/Inline 和非文本/空焦点返回正确，且只读 NUD/非可编辑 ComboBox 的 `editable=0`、只读控件 `control` 仍非空；`Ctrl+Shift+Y`/`Alt+Z`/`Gui+Z` 不被消费且无操作；只读下 `cut/paste/deleteSelectedText/insertText` 不改文本/历史/选区/滚动/剪贴板（Cut 校验剪贴板内容未变），C ABI `EditBoxCut/Paste/DeleteSelectedText` 返回 0（含只读 NUD、非可编辑 ComboBox、禁用/隐藏、非法/无关句柄，Debug 不 assert）；禁用/隐藏下程序化 `insertText/deleteSelectedText/insertTextAtCursor/paste/cut` 同样入口拒绝无副作用；只读 `EditBox` Return 仍触发既有 `onEnter`/`kEventEnter` 但不改文本 |
| T4 | TextArea 路径 | TextInput/Return/Backspace/Del/Paste/Cut/选区替换/`insertTextAtCursor` 全部入历史且回调一次；**TextArea 选区选中同一文本后键入/粘贴/IME 覆盖走 `commitSelectionOnly` 净零收敛**（清选区/光标到末尾/断合并组/无历史无回调）；`TextArea::insertText("")` 带选区删除选区/无选区 no-op（与 EditBox 一致），`CodeEditor::insertText("")` 保持早退 no-op（含带选区也不删）；`TextArea` 单码点连续 TextInput 合并 1 步、多码点 IME 单步；Return 保持现有语义（不替换选区/不清选区/不触发 `onEnter`）并记录实际 hunk/前3字段；`loadFontInternal()` 保留（不因收口丢失）；`insertTextAtCursor` 保持不替换/不清选区、光标+len、选区字段不变，并新增 1 历史步+1 回调；undo/redo 后 `rebuildLines` 行数/滚动条/`m_cursorPosition` 可见性与文本一致；`setText` 清历史；选中替换不再双回调；点击/方向键/失焦中断合并 |
| T5 | CodeEditor 增量路径 | 小文本编辑/Return（替换选区插换行、不触发 `onEnter`）/Backspace/Del/Paste/Cut/选区替换 undo/redo：文本/光标/选区/行索引/gutter/滚动正确；多 hunk 正向/撤销/重做按降序偏移应用文本完全正确；`ceApplyTextReplace` 路径：`layoutRebuildCount==0`、`textCopyCount==0`（单行编辑）、`backendTextCreateCount` 不异常；span 在编辑/undo/redo 后清空且回调一次，回调内重提 span 后绘制正确；`textChangedEventCount` 每次编辑/undo/redo 恰 +1（含多 hunk 一次事务只 +1）；单码点连续 TextInput 合并 1 步、无选区单码点 Backspace 合并 1 步（连续 Backspace 合并 undo→redo 文本与三字段精确恢复）；多码点 IME/程序化 `insertText`/paste 不合并（独立步）；**CodeEditor 选中字符为 `"\n"` 时按 Return**：净零分支不调用 `commitTextEdit`，清选区/光标=start+1/断合并组/无历史无回调；选中其他内容 Return 正常替换入历史；**选区内粘贴/键入相同文本**同 T2 净零行为；`insertText("")` 直接早退 no-op；不调用 `setText` 全量；点击/方向键/失焦中断合并 |
| T6 | 上限与合并边界 | 使用不可合并的编辑（每步 `insertText`/`deleteSelectedText`/paste 或每步间光标移动打断）构造 256/257 步验证 `kUndoMaxSteps` 淘汰最旧（连续单字符输入只合并为 1 步，另断言合并行为；程序化 `insertText`/paste 每步独立不合并）；大片段插入/删除达到 `kUndoMaxBytes` 边界淘汰/清空策略与 `getUndoHistoryBytesForTest`；单条超上限清空不记录；新编辑清 redo；undo 后新编辑不合并旧栈顶；净零 `commitTextEdit` 返回 false 无任何副作用（含不写栈/bytes/mergeOpen、不回调）；`EditBoxTestAccess` 验证多 hunk startAfter 前缀和；多 hunk 偏移/校验失败清栈保护；**预算闭包断言**：`getUndoHistoryBytesForTest()` 始终等于两栈 §4.2.1 公式和（覆盖新编辑清 redo 扣字节、合并增量 bytes、上限淘汰扣减、`entry.before` 不因合并改变）；单条超预算清空/淘汰清空后 `m_mergeOpen==false`，继续键入不合并 |
| T7 | 快照与多标签 | `saveHistoryState` 空/非空/多次保存；`setText` 后 restore 文本匹配恢复 undo/redo+选区且不触发 `text-changed`；文本指纹不匹配 restore=false 且状态不变；多次 restore；快照销毁/空指针安全；模拟切页签保存/切换/恢复历史；只读下 save/restore 可行但 undo 仍拒绝；`restoreHistoryState` 后 `getUndoHistoryBytesForTest()` 等于恢复后两栈公式和（不匹配时预算不变）、`m_mergeOpen` 重置 |
| T8 | 派生控件 | 可编辑 ComboBox 键入可撤销/重做，选项选择（键盘/程序化/下拉）、`setText`/SetString、`setItems/clearItems/removeItem` 不入历史且清历史；可编辑 Return 匹配清历史、无匹配仅保留文本且历史保留；非可编辑 ComboBox 不可撤销且清历史，取消弹窗 `restorePreviousSelection` 恢复旧文本/空文本且历史为空、不触发 text-changed/selection-changed；`selectItem` 清历史发生在 `onSelectionChanged` 回调前（回调查询历史为空）、undo/redo 不改变 `m_selectedIndex` 且不触发 `onSelectionChanged`；NumericUpDown 用户键入可撤销，方向键/Page/Home/End/Return/非法文本格式化清历史且不入历史，`onFocusLost` 提交/格式化清历史，只读 NUD（自身 `m_readOnly`）禁 undo、C ABI Paste/Cut/DeleteSelectedText 返回 0 且不写剪贴板/文本；`onValueChanged` 次数不变（程序化 `setValue/stepValue` 只读仍允许并清历史）；可编辑 ComboBox `m_readOnly=true` 时：自由文本键入/退格/Del/粘贴/剪切/undo/redo 拒绝，但 Up/Down/cycleSelection/下拉/Return 命中 selectItem 选择路径仍允许且清历史、不产生撤销步；非可编辑 ComboBox 下拉/键盘选择及 `restorePreviousSelection` 同样允许并清历史；`setEditable(false)`/`setEditable(true)` 状态变化均清历史（非可编辑期间 restore 的快照不暴露）；`setSelectedIndex`/`setSelectedValue` 等所有选项路径在 `onSelectionChanged` 回调前清历史；`setEnable/setVisible/setReadOnly`（含 CodeEditor setVisible、NUD setReadOnly）实际变化断开合并组，重复写同值不断开/不改历史/不回调；InlineEditBox 键入可撤销，finish/commit 回调不变，`setEditActive` 自身不清历史（宿主 `setText` 才清） |
| T9 | C ABI/多视口/既有CutPasteDelete | 新函数逐项：有效/无效/无关跨实例/非 EditBox/空句柄（Debug 下不触发断言，验证无断言 `findEditBoxNoAssert` 的 own+children 查找）；**既有 `EditBoxCut/Paste/DeleteSelectedText`**：合法可编辑返回 1，非法/无关句柄/只读/只读 NUD/非可编辑 ComboBox/禁用/隐藏返回 0、DEBUG 不 assert、不写剪贴板/文本；Undo/Redo 返回 0/1；Clear 返回 1；Save/Restore/Destroy 生命周期与指纹不匹配（不改变当前状态）；只读/不可编辑模式程序化编辑与 C ABI Paste/Cut/DeleteSelectedText 拒绝返回 0 且无剪贴板/文本副作用；`GetFocusedEditInfo` 空焦点/非文本/各 EditBox 系/只读 NUD/非可编辑 ComboBox/editable/canUndo/canRedo；**多视口**：owner 创建子视口并聚焦其 EditBox 时 `GetFocusedEditInfo(owner)` 返回子视口控件、owner 与子视口同时聚焦时优先 owner；`EditBoxCanUndo/Undo/Redo/Clear/Save/Restore(owner, childControl)` 与子视口实例调用自身控件均成功；无关实例句柄返回 0/NULL 且 Debug 不 assert；C ABI 文本修改后 undo/redo 与回调一次 |
| T10 | Binding/DynamicApi | **缓存实例一致性**：owner wrapper 先 `FromHandle(childHandle)` 缓存 owner 实例状态，再 `GetFocusedEditInfo()` 返回子视口控件时若 `outInfo.instance != state->instance` 不得复用旧缓存（按 `(instance,handle)` 或替换状态），随后 `GetString/GetType` 与 owner wrapper `EditBoxUndo` 均成功；`test_release_binding_probe` 增补：`EditBoxCanUndo/CanRedo/Undo/Redo/ClearUndoHistory/Save/Restore`、`EditHistoryState` 默认构造（IsValid false）/`Reset()` 幂等/不可拷贝/`static_assert(noexcept(move))`/RAII 析构与缺符号安全、`GetFocusedEditInfo` 成功路径/多视口焦点与旧 DLL 缺符号安全（函数指针置空 → false/NULL/全零，不崩溃）；`release/binding/include` 头编译通过；`check_release_headers.py` PASS（常量数不变）；显式比对 `release/binding/include/UICornerstoneAPI.h`/`UICornerstone.h` 与源 `include/UICornerstoneAPI.h`/`binding/include/UICornerstone.h` 最新导出声明一致；**多视口 Binding**：owner wrapper `GetFocusedEditInfo()` 焦点在子视口时返回的 `Control` 具有实际属主实例（`state.instance=outInfo.instance`），对其调用 `GetString("text")`/`GetType` 等通用方法及对 owner wrapper `EditBoxUndo(control)` 均成功；子视口 wrapper 的方法亦成功 |
| T11 | 回归 | 既有 `test_editbox`、`test_editbox_offset`、`test_gaps_cabi`、`test_combobox`、`test_numericupdown`、`test_cr_code_editor`（161/161）、`test_cr_code_editor_large_selection`（74/74）、`test_cr_theme_explicit_text`（107/107）、全量 SDL3 Debug 回归 0 FAILED；三后端专项通过 |
| T12 | 焦点路由/重入/空安全 | 宿主模拟：全局快捷键先查 `GetFocusedEditInfo`；焦点为任意 EditBox 系（含只读/不可编辑/禁用/隐藏）即不执行画布撤销（禁用/隐藏仍返回 1+control、editable=0 且无操作）；可编辑文本控件消费后不再触发画布撤销；非文本/空焦点 routes 正确；`GetFocusedEditInfo(NULL/outInfo=NULL)` 不崩溃并清零/返回 0；`instance->destroying` 分支为防御性检查（经内部状态/代码审查确认，不新增公开接口）；**子视口聚焦 EditBox**：owner `GetFocusedEditInfo` 返回句柄与 `outInfo.instance`=子视口实例、owner 实例 `Undo` 可撤销子视口文本、画布不被误撤销（owner/子视口焦点优先级）；`commitTextEdit` 触发的 `text-changed` 回调内重入 `setText`/`clearUndoHistory`/重提 span/查询 canUndo/canRedo 安全、结果不被覆盖；`undo()`/`redo()` 触发的回调内重入 `setText`/`clearUndoHistory` 后旧条目不再写回、`canUndo/canRedo` 反映清空、回调内重入 `undo()/redo()` 返回 false 无副作用；栈状态一致 |
| T13 | 性能（CodeEditor 2MB） | 复用 `testing_scripts/code_editor_sample.h` 的 `CodeEditorSample::Generate(2*1024*1024, 20000, 8192)` 确定性样本（2MiB/20,000 行，其中 `longLineBytes=8192` 为单条长行上限而非每行 8KB；字体就绪；不强求每轮 50k span，可放 1 个 span 验证清空/回调路径，不在计时内重提 50k span）；在 `setText`/依赖初始化与预热后**先调用 `resetPerfCountersForTest()` 清零 `layoutRebuildCount`/`textCopyCount`/`textChangedEventCount` 等计数**，再测量单字符输入、undo、redo 各 20+ 次样本（计时仅含 API/事件调用，不含回调重提 span/渲染/内容比对/日志；报告 cold、median、p95、max）：Release 单字符编辑/undo/redo med≤5ms 且 p95≤16.7ms（Debug 仅功能/计数断言）；断言 `layoutRebuildCount==0`、`textCopyCount==0`（单行增量）、每次操作 `textChangedEventCount` +1、文本/光标/选区/回调与 span 清空路径正确；原始日志写 `Temp/`，如需归档正式性能报告放 `design/test-reports/`；不改变 release 二进制大小预算要求 |
| T14 | 三层次测试（testing.md） | 标准 C++：`test/test_cr_edit_undo_redo.cpp`（T1–T13）；集成：`test/test_fromsource_cabi.cpp` 已解析 `SetColor/SetBool/SetInt/GetString/GetFloat/GetBool/SetCallback` 等通用导出（`:161-198`）与工厂 `createAllControls`（`:213` 起），仅需追加解析 `UICornerstone_LoadLayout`/`FindControl`/`GetInt` 及本用例实际调用的新 EditBox 子集符号（`EditBoxUndo/Redo/CanUndo/CanRedo/ClearUndoHistory/Save/Restore/DestroyHistoryState/GetFocusedEditInfo` 按基础撤销/焦点子集选用，Save/Restore 需同时解析 Destroy 释放句柄），新增 DLL 模式 JSON 布局加载 EditBox/TextArea/CodeEditor + 基础撤销/焦点查询用例；完整新 C ABI 函数覆盖由独立测试承担；独立 C ABI：新增 `test/test_cr_edit_undo_redo_cabi.cpp`，JSON 布局构建控件，覆盖新 C ABI 全部函数、无效/跨实例/只读返回、回调一次、`auto=5` 且支持任意参数顺序；三后端 Debug/Release 注册到 `test/CMakeLists.txt` |

- `test_release_binding_probe` 增补（新 C ABI 函数带旧 DLL 缺符号安全）；如需旧 DLL 缺符号测试，所有新函数指针置空后调用 Binding 安全返回 false/空；`EditHistoryState` 析构空安全。
- 三后端 `SDL3/SFML/raylib × Debug/Release` 新测试均 PASS；性能门禁在 Release 三后端或至少 SDL3 Release 参考机执行并记录（测试断言采用参考机门禁，Debug 不设耗时门槛）；全量回归脚本新增测试自动纳入。

### 6.2 回归、构建与发布

- 三后端 Debug/Release 构建零新增警告；新增测试与既有专项通过；`build/tools` ctest（schema 未变仍 73/73）；release validator strict 正/负例 PASS；无新 schema 属性/无新 PropertyNames 常量（本 CR），`check_release_headers.py --submodule-root` PASS；三层次测试（标准 C++ + `test_fromsource_cabi` 集成 + 独立 `test_cr_edit_undo_redo_cabi`）三后端 Debug/Release 通过。
- 发布：三后端 Release DLL + tools 重建，`release/` 同步设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`），哈希/文件零差异；docs/release docs/submodule docs 一致。
- 独立代码检视按 AGENTS 闭环（新独立只读会话；源码/测试/发布物/设计/手册/导航/截图；发现问题修改→新独立会话复检直到通过；结论同步设计/requirements/history）。

## 7. 用户手册与文档更新计划

| 文档 | 更新内容 |
|---|---|
| `docs/controls/editbox.html` | 新增“撤销/重做（Undo/Redo）”小节：`Ctrl+Z`/`Ctrl+Y`/`Ctrl+Shift+Z`、连续输入/退格合并、上限（256 步/8MiB）、`setText` 边界、只读语义（含程序化编辑方法在只读下拒绝、`setText` 例外）、C ABI/Binding API 及示例、旧 DLL 缺符号安全说明；只读下程序化编辑与 `EditBoxCut/Paste/DeleteSelectedText` 拒绝（不写剪贴板、C ABI 返回 0、`setText` 例外）；程序化 `insertText("")`：带选区删除选区（一次事务/回调），无选区 no-op 不回调；更新事件表 `text-changed` 说明（编辑/删除/粘贴/剪切/undo/redo 恰一次；`setText` 不触发） |
| `docs/controls/textarea.html` | 继承撤销/重做行为、多行编辑/选区替换/滚动跟随、`setText` 清历史、`insertTextAtCursor` 新增一次 `text-changed` 与只读拒绝语义；程序化 `insertText("")` 带选区删除选区/无选区 no-op；多标签/快照说明（代码编辑器共用） |
| `docs/controls/code-editor.html` | 在 4.5.2/4.5.7 补充 CodeEditor 增量撤销/重做、span 清空与 `text-changed` 重算契约、2MB 性能说明、多标签历史快照工作流；方法表增补继承的 undo/redo API 及 C ABI/Binding 映射；同步更新现有只读/方法说明（`:113,143,245` 等）：程序化 `insertText`/`deleteSelectedText`/`paste` 在只读下亦被拒绝（`setText` 例外），并补 `text-changed` 一次性语义 |
| `docs/controls/combobox.html`、`numericupdown.html` | 派生语义：可编辑 ComboBox 键入可撤销，选项选择/程序化回填在只读/不可编辑下仍允许且清历史、不产生 undo 步、回调前清历史；可编辑+只读仅禁自由文本编辑/undo/redo；NUD 数值提交/格式化清历史、只读禁文本编辑/撤销但程序化 `setValue/stepValue` 允许；只读 EditBox Return 仍触发 `onEnter` 无文本修改；既有回调不变；程序化 `insertText("")` 带选区仍删除选区（无选区 no-op 不回调）边界说明 |
| `docs/appendix/capi.html` | 8.4.2 增补 `EditBoxCanUndo/CanRedo/Undo/Redo/ClearUndoHistory/Save/Restore/DestroyHistoryState` 与 `GetFocusedEditInfo`（含 `UIEditFocusInfo.instance` 属主实例字段）说明/表；既有 `EditBoxCut/Paste/DeleteSelectedText` 只读/不可编辑/禁用/隐藏/非法句柄返回 0 且不写剪贴板；示例代码（含快照保存/恢复、多视口焦点路由、owner 传子视口句柄、用 `info.instance` 构造子视口句柄）；旧 DLL 缺符号安全说明 |
| `docs/appendix/binding.html` | 11.5.2 增补对应 Binding 方法、`EditHistoryState` RAII、`FocusedEditInfo` 示例、多视口口径与缺符号安全说明 |
| `docs/appendix/properties.html`、`declarative-syntax.html` | 本 CR 无新增声明式属性/键，补充说明 undo/redo 为运行时行为/快捷键，`text` 仍为唯一文本属性边界（`setText` 清历史） |
| `README.md`、`design/API_Mapping_Table.md` | README 测试清单/回归说明新增 `test_cr_edit_undo_redo`、`test_cr_edit_undo_redo_cabi`、集成与 binding probe 更新；API 映射表 EditBox/CodeEditor 行补充 Undo/Redo/快照/焦点查询映射 |
| `design/CR20261224001_CodeEditor_Design.md`、`design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md`、`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` | 实施后回填 CodeEditor 撤销/重做引用、与 Tab 缩进共用事务的交叉说明；本 CR 设计/需求镜像/历史同步 |
| 截图/导航 | 本 CR 无默认视觉外观变化、无新增视觉属性（不新增/重拍截图/不改既有布局与导航）；按 AGENTS 截图规范明确记录“无视觉变化、无需新增或重拍截图”，仅补充运行时 API/快捷键文字与代码示例 |

## 8. 实施拆分与待评审确认

### 8.1 实施拆分（评审通过后）

1. **核心历史模型**：`include/EditBox.h`/`src/EditBox.cpp` 引入 `TextEditHunk`/`EditSelectionState`/`TextEditEntry`/历史栈/上限（含元数据预算常量）/合并/快照/测试钩子/`friend struct EditBoxTestAccess`/`m_inUndoRedo`；`commitTextEdit`（含净零契约）+ 虚 hooks + `commitInsertText`/`insertTextFromTyping`/`commitSelectionOnly`；统一收口 EditBox 与 TextArea/CodeEditor 所有文本修改路径，`EditBox::insertText` 受保护 virtual 与 `TextArea/CodeEditor` public override 签名不变；`commitInsertText` 与 CodeEditor Return 等净零分支走 `commitSelectionOnly`；不改 `setText` 回调契约（仅清历史）。
2. **派生接入**：`ComboBox`（可编辑历史；统一 `resetOptionHistory()` 先清历史再回调；非可编辑/只读选项选择路径保留；`setEditable` 双向实际变化清历史；`isUndoRedoAllowedByMode` 覆写）、`NumericUpDown`（自身 `m_readOnly`/非法文本与 `onFocusLost` 提交清历史/只读入口守卫/程序化 `setValue` 允许）、`InlineEditBox`（边界确认）、`TextArea`/`CodeEditor` 全编辑路径适配（含 TextInput 走 `insertTextFromTyping`、TextArea 保留 `loadFontInternal()`）；`CodeEditor::setText`/`TextArea::setText` 清历史。
3. **快捷键/宿主查询/ABI**：共享 `Ctrl+Z/Y/Shift+Z` 处理（EditBox/TextArea/CodeEditor 按矩阵处置、NUD 保持只读早退 false）；C ABI 新函数与 `UIEditFocusInfo`（含 `instance`/空安全/禁用隐藏语义）/`UIEditHistoryStateHandle` 实现（无断言 `findEditBoxNoAssert` 支持本实例+直接子视口，无关实例拒绝/不 assert；`GetFocusedEditInfo` 按 owner 自身焦点优先→activeViewport 焦点解析、用公开 `isUndoRedoAllowed()`）；既有 `EditBoxCut/Paste/DeleteSelectedText` 迁移同 helper 并以 `isUndoRedoAllowed()` 守卫返回 0 不写剪贴板；`UICornerstoneAPI.h` 导出；Binding/DynamicApi/RAII 头与实现（缺符号守卫；`FocusedEditInfo.control` 用 `outInfo.instance` 构造 `ControlState.instance` 保持完整 Control 语义）；release 头同步并比对 source-header 声明。
4. **测试与文档**：新增 `test/test_cr_edit_undo_redo.cpp`（T1–T13）与独立 `test/test_cr_edit_undo_redo_cabi.cpp`（JSON 布局/C ABI/auto=5，注册 `test/CMakeLists.txt`）、追加 `test/test_fromsource_cabi.cpp` 集成；三后端 Debug/Release；扩展 `test_release_binding_probe`；更新 `test_cr_code_editor` 等受影响断言/文档/README/API 映射；性能测量（先 `resetPerfCountersForTest()` 再采样，`CodeEditorSample::Generate(2MiB,20000,8192)`，若 2MB 门禁需调整按实测与评审确认）；全量回归/发布同步/独立代码检视。

### 8.2 待评审确认项

1. **API 名称与形式**：C++ `canUndo/canRedo/undo/redo/clearUndoHistory` + 公开 `isUndoRedoAllowed()` + `saveHistoryState/restoreHistoryState`；C ABI `UICornerstone_EditBoxCanUndo/CanRedo/Undo/Redo/ClearUndoHistory/SaveHistoryState/RestoreHistoryState/DestroyHistoryState` 与 `UICornerstone_GetFocusedEditInfo(UIEditFocusInfo*)`；Binding RAII `EditHistoryState`/`FocusedEditInfo`；`GetFocusedEditInfo.control` 对只读/不可编辑 EditBox 系仍返回句柄、`editable` 用公开 `isUndoRedoAllowed()`；非法/无关跨实例 C ABI 用无断言 `findEditBoxNoAssert` 路径（含既有 Cut/Paste/DeleteSelectedText）；`GetFocusedEditInfo`/undo API 按 owner 自身焦点优先否则 activeViewport，owner 可传子视口句柄（`findEditBoxNoAssert` 查本实例+直接子视口）；`UIEditFocusInfo.instance` 填实际属主实例供 Binding 构造完整 `Control`；Binding `MakeControlWithInstance` 对 `(instance,handle)` 缓存/不复用异实例旧状态；仅本次语义变更的 `EditBoxCut/Paste/DeleteSelectedText` 迁移无断言 helper，其余既有只读/选区访问器保持原路径；是否同意命名/结构/返回语义。
2. **合并规则与插入来源**：仅连续单码点键入（TextInput 经 `insertTextFromTyping` → `TypingInsert`）与连续单码点 Backspace（`TypingBackspace`）合并；Del/选区删除/粘贴/剪切/回车/多码点 IME 独立一步；程序化 `insertText` 与 paste 走 `None` 不合并；公开虚 `insertText` 签名不变；单码点 IME 提交按连续键入处理（如要求 IME 全部独立，需新增事件标记另议）；光标/选区/焦点变化与 undo/redo 后中断合并；TextArea/CodeEditor 派生自有点击/导航/焦点路径均断合并组，只读/可编辑状态仅实际变化时断。
3. **上限常量与单条超大编辑策略**：`kUndoMaxSteps=256`、`kUndoMaxBytes=8MiB`、`kUndoHunkMetadataBytes=64`/`kUndoEntryMetadataBytes=64`；两栈合计且预算含片段+元数据估计；超限淘汰最旧；单条事务自身预算超过 8MiB 时清空历史不记录（2MB 文件整选区替换 4MiB+元数据、20k 行多 hunk 约 1.3MiB 预算可记录）；是否同意或调整数值/策略。
4. **只读/不可编辑/禁用/隐藏编辑边界**：自由文本编辑入口（含程序化 `insertText`/`deleteSelectedText`/`insertTextAtCursor`、Tab、undo/redo、C ABI Paste/Cut/DeleteSelectedText 返回 0、禁用/隐藏时同样拒绝）与 `commitTextEdit` 以 `isUndoRedoAllowed()` 守卫、入口级无副作用（`cut` 不写剪贴板）；`setText` 例外允许加载/重载并清历史；`setSelection/selectAll/clearSelection`/copy 允许；只读 NUD 使用自身 `m_readOnly` 判定（修复隐藏字段漏洞）；只读 `EditBox` Return 保留既有 `onEnter` 回调无文本修改；选项选择/程序化回填路径（ComboBox 各类选择/`setSelectedIndex`/`setSelectedValue`/restorePreviousSelection，含可编辑+只读与非可编辑）仍允许且清历史不入撤销步；只读保留历史、恢复可编辑后可用；`setEditable(true)` 从空历史开始；是否同意（含对旧 `CodeEditor/TextArea` 程序化 insertText 在只读下从允许改为拒绝、禁用/隐藏拒绝及 C ABI Cut/Paste/Delete 只读返回值改为 0 的兼容性确认）。
5. **快捷键与宿主路由**：可编辑聚焦控件始终消费 Ctrl+Z/Y/Ctrl+Shift+Z（历史空也消费但无操作）；只读/不可编辑控件不消费返回 false 且无操作；宿主推荐“焦点为任意 EditBox 系（control 非空，含只读/不可编辑）即不触发画布撤销”，菜单启用用 `editable && canUndo/canRedo`；`GetFocusedEditInfo` 字段与返回 0/1 语义（多视口 owner 焦点优先→activeViewport；owner 查子视口句柄并可直接 Undo）；只读保留栈、恢复可编辑后可用；是否确认。
6. **快照工作流与校验**：快照不含全文（仅栈+三选区/光标+文本长度/64-bit FNV-1a 指纹），`restore` 不修改文本、要求当前文本指纹匹配，不匹配返回 false 且当前文本/历史/选区完全不变；宿主切页签流程为 save→setText(另一文档)→setText(原文本)→restore；允许只读 save/restore（undo 仍禁）；历史栈预算严格按 §4.2.1 公式 ≤8MiB（含文本片段与 hunk/条目元数据估计，≤256 步）；快照历史部分同此预算，另仅增加 8 字节指纹 + 文本长度、无全文副本；restore 按公式重算预算并重置合并组；快照句柄生命周期/跨实例仅指纹匹配、建议同控件使用；是否确认。
7. **派生边界**：可编辑 ComboBox 键入可撤销；所有选项选择/回填（selectItem/cycleSelection/setSelectedIndex/setSelectedValue/下拉/可编辑 Return 命中/setItems/clearItems/removeItem/SetString(text)/setEditable(false)/setEditable(true)）在修改文本或触发 `onSelectionChanged` 前清历史并断合并组，且在选择路径只读/不可编辑下仍允许（可编辑+只读仅禁自由文本编辑）；非可编辑 ComboBox 取消弹窗 `restorePreviousSelection` 恢复旧/空文本且历史为空、不回调；NumericUpDown 任何值提交/格式化/SetValue 清历史（只读下程序化 setValue/stepValue 仍允许），用户键入可撤销，按自身只读字段判定；InlineEditBox finish 默认保留历史至下次 setText 边界（如要求 finish 即清历史请确认）；`onSelectionChanged/onEnter/onValueChanged` 不被 undo/redo 触发（undo/redo 不改 `m_selectedIndex`）；NUD 非法文本恢复与 `onFocusLost` 提交清历史；只读 EditBox Return 保留 onEnter；InlineEditBox `setEditActive` 自身不清历史、宿主 `setText` 才清；是否确认。
8. **回调归一化、净零与 Return/程序化语义**：统一一次实际文本修改恰触发一次 `text-changed`（包括程序化 `insertText`/`deleteSelectedText`/`insertTextAtCursor`/cut/undo/redo/Tab）；程序化 `EditBox/TextArea::insertText("")`：带选区按既有行为删除选区（一次事务/一次回调），无选区 no-op 不回调（CodeEditor 空串早退保持）；`setText` 不触发；净零文本替换（选区与输入字节相同、CodeEditor 选中 `\n` 按 Return、CR26002 相同空格串等）不调用 `commitTextEdit`、不入历史、不触发 `text-changed`，通过 `commitSelectionOnly(after)` 收敛选区/光标/ensure/断合并组（保持替换后清选区语义）；`commitTextEdit` 净零 hunk 返回 false 且无任何副作用；`EditBox` Return 仅 `onEnter` 不改文本（只读仍保留 onEnter），`TextArea` Return 插 `\n` 保持既有不替换选区/不调用 onEnter，`CodeEditor` Return 替换选区插 `\n` 不调用 onEnter；`TextArea::insertTextAtCursor` 保持不替换/不清选区、光标+len，仅新增历史步与回调一次；`undo()/redo()` 在回调前完成栈迁移、回调内重入 `undo/redo` 返回 false，回调内 `setText/clearUndoHistory` 结果不被覆盖；是否同意修正现有静默/双回调与确认既有测试/宿主依赖。
9. **性能门禁**：复用 `CodeEditorSample::Generate(2MiB,20000,8192)`（8192 为单条长行上限）CodeEditor 单字符输入/undo/redo 各 20+ 样本 Release med≤5ms、p95≤16.7ms，Debug 仅功能/计数；原始日志 Temp，正式报告如需归档 design/test-reports；是否同意阈值/统计口径。
10. **文档/测试/发布**：无新 schema/PropertyNames 常量（本 CR）/无默认视觉变化、无新增/重拍截图、不改导航；历史/合并规则明确 `entry.before` 仅代表合并组首步前状态（连续 Backspace 合并撤销/重做精确恢复）与预算闭包（redo 清空扣字节/合并增量/restore 重算/淘汰扣减）；更新 editbox/textarea/code-editor/combobox/numericupdown/appendix（含 `UIEditFocusInfo.instance`、只读 C ABI Cut/Paste/Delete 返回 0）/README/API 映射；遵循 testing.md 三层次测试（`test_cr_edit_undo_redo` + fromsource 集成 + `test_cr_edit_undo_redo_cabi`）；`release/binding/include` 导出声明与源头比对一致；是否同意。

> **设计器评审记录（2026-12-26）**：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261226001_设计器评审意见.md` 结论 **通过（无阻塞项）**，同意按 v1.5 进入用户确认后实施；§8.2 上述 10 项待评审确认项全部确认。非阻塞实施/集成提醒（Binding `EditHistoryState` 默认构造/noexcept 移动/Reset、多标签切换顺序与陈旧快照清理、全局快捷键/菜单按 `GetFocusedEditInfo` 路由、`text-changed` 归一化联调断言、`MakeControlWithInstance` 缓存约束、T13 与联调完整帧耗时口径）已吸收/记录为 v1.6，待用户确认后实施。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-26 | 初稿（待设计器与用户评审，未实施）：分析 CR20261226001；提出 EditBox 共享增量历史、多 hunk 事务与快照指纹模型、公开 C++/C ABI/Binding 接口、合并/上限/边界/派生语义、快捷键与焦点路由矩阵、三后端/2MB 专项测试及文档计划；列出 9 项待评审确认项 |
| v1.1 | 2026-12-26 | 吸收独立文档检视第一轮 7 项阻塞与非阻塞建议：①修正 startAfter 为仅此前 hunk 前缀和（单 hunk startAfter=startBefore），统一正向/重做 startBefore 降序、undo startAfter 降序；②notifyTextChangedOnce 虚化并保留 CodeEditor textChangedEventCount；③公开 isUndoRedoAllowed() 供 GetFocusedEditInfo/只读 NUD/ComboBox 判定；④明确只读/不可编辑下除 setText 外全部编辑入口拒绝（含程序化/C ABI/NUD 隐藏只读修复）；⑤明确 TextArea/CodeEditor Return/insertTextAtCursor 与 onEnter 既有契约；⑥修正 ComboBox restorePreviousSelection 事实与边界；另补无断言 C ABI 路径、派生合并断点/去重复 rebuild、快照/undo 校验区分、ensureSelectionVisible 落点、测试/性能/文档细节及截图明确说明 |
| v1.2 | 2026-12-26 | 吸收第二轮独立文档检视 4 项阻塞与非阻塞建议：①`GetFocusedEditInfo` 明确 owner 焦点优先/否则 activeViewport、owner 可查子视口句柄及统一无断言 `findEditBoxNoAssert`（本实例+直接子视口），T9/T12 增加多视口用例；②`undo()/redo()` 规定先摘出/完成对侧栈/字节/合并迁移与文本应用后再通知回调，回调后不写栈，`m_inUndoRedo` 禁重入；③新增 `commitInsertText`/`insertTextFromTyping` 区分 TextInput（TypingInsert/TypingBackspace）与程序化/paste（None）且不改公开虚签名，补 TextArea TextInput/CodeEditor Backspace 分类；④`commitTextEdit` 净零（空/全部 removed==inserted）返回 false 无任何副作用，CR26002 相同空格串分支直接更新字段/断合并组；另吸收只读入口守卫（cut 不写剪贴板/C ABI 返回 0）、TextArea 保留 `loadFontInternal`、NUD 恢复/失焦清历史与只读早退事实、快照内存口径、测试 friend/白盒 hunk 断言、样本精确参数、文档只读语义/头文件比对、ComboBox/Inline/措辞等建议 |
| v1.3 | 2026-12-26 | 吸收第三轮独立文档检视 4 项阻塞与非阻塞建议：①新增 `commitSelectionOnly` 净零选区收敛 helper，`commitInsertText` 选区相同文本（键入/IME/paste）与 CodeEditor 选中 `\n` 按 Return 同文本分支不调用 `commitTextEdit`，直接收敛三字段/ensure/断合并组/无历史无回调（T2/T5）；②既有 C ABI `EditBoxCut/Paste/DeleteSelectedText` 迁移 `findEditBoxNoAssert` 并以 `isUndoRedoAllowed()` 守卫，非法/无关/只读/不可编辑/禁用/隐藏返回 0 且不写剪贴板不 assert（T3/T9），程序化入口与 `commitTextEdit` 统一用 `isUndoRedoAllowed()`；③明确自由文本编辑入口与 ComboBox 选项选择/回填路径分离：选项路径在非可编辑与可编辑+只读下仍允许、回调前清历史不入撤销步，`setEditable` 双向实际变化清历史；只读 EditBox Return 保留 `onEnter`；④`UIEditFocusInfo` 新增 `instance` 实际属主实例字段，Binding 以该实例构造 `ControlState.instance` 使子视口焦点 `Control` 通用方法及 owner EditBox API 均可用（T10/T12）；另吸收三层次测试 T14、hunk/条目元数据预算常量计入 8MiB、禁用/隐藏程序化拒绝、GetFocusedEditInfo 空安全/禁用隐藏语义、setEnable/setVisible/并入合并断点、T13 先 reset 性能计数、文档/措辞（`insertText` 为受保护 virtual）修订 |
| v1.4 | 2026-12-26 | 吸收第四轮独立文档检视 1 项阻塞与非阻塞建议：①修正 `TypingBackspace`（及 `TypingInsert`）合并规则：hunk 扩展/仅更新 `after` 选区/光标，`entry.before` 保持合并组首步前不变；明确 `m_undoBytes` 预算闭包（清 redo 扣字节、合并增量、入栈计全预算、淘汰扣减、restore 重算/恢复、失败不变）；T1/T2/T5 增连续 Backspace 合并 undo/redo 三字段精确恢复，T6/T7 增预算公式断言；另有 `commitTextEdit` 注释统一 `isUndoRedoAllowed()`、`commitInsertText` 笔误修正与空串边界（带选区删除沿用、无选区 no-op/不回调、CodeEditor 空串早退保持）、Binding `MakeControlWithInstance` 缓存按 `(instance,handle)`/不复用异实例旧状态及 T10 用例、`CodeEditor::setVisible` 绕过基类须显式断合并组及同值重复测试、T14 fromsource 导出符号清单、快照预算措辞统一、仅 Cut/Paste/Delete 迁移访问器说明、T4 TextArea 净零选区断言等建议 |
| v1.5 | 2026-12-26 | 吸收第五轮独立文档检视（通过、无阻塞）非阻塞建议：①T14 修正 fromsource 现状（已含通用 Set/Get 导出，仅需追加 LoadLayout/FindControl/GetInt 及实际调用子集符号/按需 Destroy，完整覆盖由独立 C ABI 测试承担）；②`show()/hide()` 直接写 `m_visible` 与 CodeEditor hide/setVisible 绕过 EditBox 的断组要求纳入合并断点；③单条超预算清空/淘汰清空后重置 `m_mergeOpen=false` 并补 T6；④明确 `commitInsertText` 无选区 `low=cursor`，补 `insertText("")` 带选区删除/无选区 no-op/CodeEditor 早退测试与 editbox/textarea 文档；⑤`commitTextEdit` 净零调用方统一改调 `commitSelectionOnly`、`EditBox::insertText` 受保护 virtual 笔误、restore 失败状态/m_mergeOpen 与禁用隐藏 save/restore允许、快照预算措辞统一、NUD 基类指针 setReadOnly 限制说明、T12 destroying 防御性检查、交叉引用版本更新 |
| v1.6 | 2026-12-26 | 设计器评审通过（无阻塞项，§8.2 十项确认全部通过），待用户确认/实施；吸收非阻塞集成提醒：Binding `EditHistoryState` 默认构造/不可拷贝/noexcept 移动/Reset/IsValid（旧 DLL 缺符号 false）并补 T10 断言、多标签保存恢复顺序与旧快照清理、宿主路由/联调断言与 T13 帧耗时口径；未实施 |
| v1.7 | 2026-12-26 | 实施完成记录（§11）：核心/C ABI/Binding/派生控件/三层次测试/用户手册/schema 无变更/发布同步；独立代码检视 4 轮闭环（第 1 轮 4 阻塞/7 非阻塞、第 2 轮 1 阻塞、第 3 轮 3 文档阻塞已修复，第 4 轮通过无阻塞）；引擎项 closed，设计器项 open 待联调；详见 §11 |
| v1.8 | 2026-12-30 | 引擎镜像同步设计器侧闭环状态：设计器项 closed（2026-12-27 联调闭环：引擎交付检视通过；tabWidth/多页签历史/只读边界/焦点路由/DialogFocus/JSON prop_color/子视口 ColorPicker 接入；auto=2 Debug/Release/发布包 **1408/0**、auto=4 **98/0**、auto=1/3/5/6/7 通过、strict/release 干净、exe `f571ea03…`）；引擎项 closed；未改引擎源码/测试/发布产物。 |

## 10. 独立文档检视记录（2026-12-26）

- 第一轮（v1.0）：**不通过（7 阻塞）**：B1 `startAfter` 公式错误（误含当前 hunk delta）；B2 多 hunk CodeEditor 正向应用顺序描述为“升序降序均可”；B3 `notifyTextChangedOnce` 未保留 CodeEditor `textChangedEventCount`；B4 `GetFocusedEditInfo.editable` 缺少公开可调用查询、无法识别只读 NUD/非可编辑 ComboBox；B5 只读/程序化编辑边界与 NUD 隐藏 `m_readOnly` 漏洞未闭合；B6 TextArea Return/`insertTextAtCursor` 语义及 `onEnter` 源码事实不符；B7 ComboBox `restorePreviousSelection` 误写为不产生文本变更。已按 v1.1 修订（见 §9 v1.1）。非阻塞建议（C ABI 无断言跨实例路径、派生合并断点、TextArea 去重复 rebuild、§4.6 分句、ensureSelectionVisible 落点、测试 cap/性能样本/正式报告位置、行号/路径/文案、截图说明与宿主路由、回调归一化确认）已吸收；待第二轮独立文档检视确认。

- 第二轮（v1.1）：**不通过（4 阻塞）**：B1 `GetFocusedEditInfo` 未定义多视口 owner/activeViewport 焦点解析及子视口句柄的实例归属/撤销 API 口径；B2 `undo()/redo()` 未规定回调前完成栈迁移，回调重入 `setText/clearUndoHistory` 可致旧条目复活/字节失配；B3 TextInput 与程序化/paste 共用虚 `insertText` 无法区分合并语义，TextArea TextInput 路径漏列、CodeEditor Backspace 分类未明；B4 `commitTextEdit` 净零文本差异契约未定义，与 CR26002 单行相同空格串替换分支不一致。已按 v1.2 修订（见 §9 v1.2；同步 CR26002 v1.2 单行相同空格分支不调用 `commitTextEdit`）。非阻塞建议（只读 cut/paste/delete 入口守卫及 C ABI 返回 0、TextArea 保留 `loadFontInternal`、NUD 源码事实修正与 `onFocusLost`、快照内存口径、`EditBoxTestAccess` 白盒断言、样本 `CodeEditorSample::Generate` 参数、文档只读语义/发布头比对、ComboBox/Inline/快捷键/措辞）已吸收；待第三轮独立文档检视确认。

- 第三轮（v1.2）：**不通过（4 阻塞）**：B1 `commitTextEdit` 净零契约遗漏 `commitInsertText` 相同选区文本与 CodeEditor 选中 `\n` 按 Return 的选区收敛兜底；B2 既有 C ABI `EditBoxCut/Paste/DeleteSelectedText` 仍走 `editBoxOf→validateControl`，与非法/无关句柄 Debug 无断言返回 0 矛盾；B3 只读/不可编辑“全部文本入口拒绝”误伤 ComboBox 默认选项选择/回填路径及只读 EditBox Return 的 `onEnter` 既有契约；B4 Binding `FocusedEditInfo.control` 在子视口焦点时未绑定实际属主实例，通用 `Control` 方法失败/断言。已按 v1.3 修订（见 §9 v1.3；与 CR26002 v1.3 对齐 `commitSelectionOnly`/选项路径/主题/规范化语义）。非阻塞建议（testing.md 三层次测试 T14、历史元数据预算量化、禁用/隐藏守卫统一、GetFocusedEditInfo 空安全/禁用隐藏、选项路径回调顺序与 setEditable 双向清历史/setEnable/visible 断合并组、T13 计数重置、`EditBox::insertText` 受保护 virtual 措辞）已吸收；待第四轮独立文档检视确认。

- 第四轮（v1.3）：**不通过（1 阻塞）**：B1 `TypingBackspace` 合并规则错误要求同时更新 `before` 选区（连续退格合并后 undo 光标无法回到合并组首步前，与撤销语义/T1/T2/T5 断言矛盾），且合并/清 redo/restore 的 `m_undoBytes` 预算更新未闭环。已按 v1.4 修订（见 §9 v1.4；与 CR26002 v1.5 `commitSelectionOnly` 一致）。非阻塞建议（commitTextEdit 注释统一 `isUndoRedoAllowed()`、commitInsertText 笔误与空串边界/兼容说明、Binding MakeControlWithInstance 缓存实例一致性与 T10、CodeEditor setVisible 绕过基类与同值重复测试、T14 fromsource 需追加导出符号、快照预算措辞、仅 Cut/Paste/Delete 迁移说明、T4 TextArea 净零断言）已吸收；待第五轮独立文档检视确认。

- 第五轮（v1.4）：**通过（无阻塞）**；非阻塞建议（T14 导出符号清单与 CR26002 表述一致/仅追加缺失符号且明确 fromsource 子集、`history.md` v1.4 记录换行修复、`show()/hide()` 可见性切换断组、超大事务清空重置 `m_mergeOpen`、`commitInsertText` 无选区 `low` 定义与 `insertText("")` 边界测试/文档、净零调用方统一 `commitSelectionOnly`/受保护 virtual 笔误/restore 失败状态与禁隐 save-restore/快照预算措辞/NUD 基类指针 setReadOnly 限制/T12 destroying 可达性/交叉引用版本）已吸收为 v1.5，待第六轮独立文档检视复核。
- 第六轮（v1.5）：**通过（无阻塞）**；设计可定稿提交设计器与用户评审；少量非阻塞措辞/测试落点建议（快照预算措辞、净零调用方统一 commitSelectionOnly、T3/T5/T8 show/hide/setVisible 断言、T7 禁用/隐藏/不可编辑 save/restore 断言、ensureSelectionVisible 表述、insertText("") after 细节）作为评审/实施备注，不影响定稿。
- 设计器评审（v1.5，2026-12-26）：**通过（无阻塞项）**；评审意见 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261226001_设计器评审意见.md`，§8.2 十项确认全部通过；非阻塞实施/集成提醒已在 v1.6 吸收/记录（`EditHistoryState` RAII 存储契约与 T10、多标签切换顺序/快照清理、全局路由与只读边界联调、`text-changed` 归一化对设计器断言影响、T13 与完整帧耗时口径）；待用户确认后实施。

## 11. 实施与验证记录（2026-12-26）

### 11.1 实施内容

- `EditBox`：新增不透明 `struct HistoryState`（字段仅在 `src/EditBox.cpp` 定义）与 `HistoryStatePtr`；`TextEditHunk`/`EditSelectionState`/`TextEditMergeKind`/`TextEditEntry` 及历史栈仅 protected；公开 `canUndo()/canRedo()/undo()/redo()/clearUndoHistory()/isUndoRedoAllowed()/saveHistoryState()/restoreHistoryState()`；`commitTextEdit`（校验/排序/前缀和 `startAfter`/净零无副作用/256 步 + 8MiB 含 64B hunk/entry 元数据预算/redo 清空/单条超限清空/淘汰/合并组首 `entry.before` 不变且仅更新 after）、`commitSelectionOnly`、`commitInsertText`/`insertTextFromTyping`、`handleUndoRedoKey`；标准 FNV-1a 64-bit 指纹（offset basis `14695981039346656037`）；`restoreHistoryState` 校验指纹后调用 `validateHistoryState` 校验栈数/预算/hunk 排序与 `startAfter` 前缀和/边界/选区范围，非法状态返回 false 且不改状态；`setText` 清历史不入栈不回调；只读/不可编辑/禁用/隐藏总守卫；`show/hide/setVisible/setEnable/setReadOnly/setFocused/onFocusGained/onFocusLost` 实际变化断组；`insertText("")` 边界。
- `TextArea`：`applyTextHunksToModel` 多 hunk 单趟正向/撤销构建 + `loadFontInternal`/`rebuildLines`；`ensureSelectionVisible`/`notifyTextChangedOnce`；TextInput/Return/Backspace/Del/paste/cut/insertText/insertTextAtCursor/deleteSelectedText 收口；滚动条鼠标事件/导航/鼠标/焦点断组；保留只读 Return 既有 `onEnter` 契约。
- `CodeEditor`：`applyTextHunksToModel` 单 hunk/跨行 hunk 维持 `ceApplyTextReplace` 增量；多 hunk 且不跨行批处理（单趟构建 + 批量行索引更新；等长 hunk 也强制失效行宽缓存）；`layoutRebuildCount`/`textCopyCount` 保持 0；`notifyTextChangedOnce` 保持 `textChangedEventCount`；paste/cut/Return/Backspace/Del/TextInput/insertText/deleteSelectedText 收口；文本变更清 span + 后端缓存；hide/setVisible/onFocus* 断组；滚动条鼠标事件断组。
- `ComboBox`：`isUndoRedoAllowedByMode()`；`setEditable` 双向实际变化清历史；所有选项/回填路径在写文本或回调前清历史；箭头/点击 MouseDown 断合并组。`NumericUpDown`：自身 `m_readOnly` 判定；`setReadOnly` 实际变化断组；`setValue/stepValue`/提交/非法文本恢复/失焦格式化清历史；只读 C ABI Cut/Paste/Delete 拒绝。
- C ABI / Binding：`include/UICornerstoneAPI.h` 追加 `UIEditHistoryStateHandle`、`UIEditFocusInfo`（control/instance/editable/canUndo/canRedo）与 9 个新函数；`findEditBoxNoAssert`（本实例 + 直接子视口）覆盖新 API 与既有 Cut/Paste/DeleteSelectedText（非法/无关/只读/不可编辑/禁用/隐藏返回 0 不写剪贴板、Debug 无断言）；`GetFocusedEditInfo` owner 焦点优先→activeViewport 回退、空安全、只读/禁用/隐藏保留 control 且 editable=0；Binding 新增 `EditHistoryState` RAII、`FocusedEditInfo`、`EditBox*` 封装、`MakeControlWithInstance` 实例缓存修正与旧 DLL 缺符号安全；DynamicApi 解析新符号。
- 文档/发布：`docs/controls/{editbox,textarea,code-editor,combobox,numericupdown}.html`、`docs/theme.html`、`docs/appendix/{capi,binding,properties,declarative-syntax}.html`、`docs/assets/controls/README.md`、`README.md`、`design/API_Mapping_Table.md`、`design/CR20261224001_CodeEditor_Design.md`、`design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md`、`design/guidelines/build.md`、`testing_scripts/check_release_headers.py`、`testing_scripts/manual_shots.cpp` 同步；CR26001/CR26002 两份独立检视闭环共用修复记录见 §11.3。

### 11.2 验证结果

- 标准 C++：`test/test_cr_edit_undo_redo.cpp` SDL3 Debug **185/185**、Release **185/185**（T1–T13：合并/断组/净零/只读/禁用/隐藏/剪贴板/快照指纹与预算（含末尾删除/缩短替换/删至空/多行 Shift+Tab 缩短快照恢复）/上限/快捷键/派生/CodeEditor span 清理/回调重入/白盒预算闭包与多 hunk 前缀和/2MB T13 性能）；T13 性能报告 `design/test-reports/CR20261226001_UndoRedo_Perf.md`：SDL3 Release 24 样本编辑/undo/redo median 0.60/0.78/0.48ms、p95 1.08/0.87/0.53ms（≤5ms/≤16.7ms 门禁，`layoutRebuildCount=0`/`textCopyCount=0`/`textChangedEventCount=72`）；SFML Release 16.50/17.41/16.85ms（非参考机，记录）、raylib Release 0.48/0.74/0.45ms；Debug 仅功能/计数断言。
- 集成：`test/test_fromsource_cabi.cpp` 追加 `EditBoxCanUndo/CanRedo/Undo/Redo/ClearUndoHistory/Save/Restore/DestroyHistoryState/GetFocusedEditInfo/LoadLayout/FindControl/GetInt/EditBoxSetSelection` 解析与 DLL 模式 JSON 布局 EditBox/TextArea/CodeEditor 基础 undo/redo/焦点/Tab 冒烟；三后端 Debug/Release `test_fromsource_cabi` 通过。
- 独立 C ABI：`test/test_cr_edit_undo_redo_cabi.cpp` JSON 布局 + 真实事件通路，Debug/Release **59/59**（全部新函数、空/非 EditBox/跨实例/无关句柄无断言返回 0/NULL、回调一次、快照指纹不匹配、只读/禁用/隐藏 EditBox/NUD/非可编辑 ComboBox 拒绝与 GetFocusedEditInfo editable=0、剪贴板副作用、多视口 owner/子视口焦点与 owner 实例操作子视口控件）。
- Binding：`test/test_release_binding_probe.cpp`（`release/binding/include` 编译）Debug/Release **84/84**：`EditHistoryState` 默认构造/不可拷贝/noexcept 移动/Reset 幂等、Undo/Redo/Clear/Save/Restore、旧 DLL 缺符号安全、`GetFocusedEditInfo`、T10 多视口缓存实例一致性（owner FromHandle 缓存后 GetFocusedEditInfo 返回子视口控件并成功 GetType/GetString/owner wrapper EditBoxUndo/Redo/子视口 wrapper 方法）。
- 回归/发布：三后端 Debug/Release 专项（`test_cr_edit_undo_redo` 185/185、`test_cr_text_tab_indent` 123/123、两个独立 C ABI 测试 59/59 与 44/44、`test_fromsource_cabi`、`test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107、`test_cr_theme_bool` 16/16、`test_cr_focus_ring_source` 75/75、`test_editbox`、`test_tabcontrol` 全部通过）；全量 SDL3 Debug 回归 124 OK / 0 FAILED（`testing_scripts/run_regression.sh`）；`check_release_headers.py --submodule-root` PASS（803 常量，含 `release/include` 与子模块 `include`）；Release 三后端 DLL + tools 同步 `release/` 与设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`）；哈希：UICornerstone.dll `cfc9e979bab3511a188ae5319e637bdfd4f318d663a25cffcb7a24b4ede6b109`、UIBackend_sdl3.dll `f92d0e98d13f1140a355ce564a1d0e7208ec668798394e893adc6ff9fed68b65`、UIBackend_sfml.dll `26d8c0089e0ed764f677980161a72c9cec169d2ccc431eb0926dbf0772d86ec2`、UIBackend_raylib.dll `5e995a411716897aaa16e5032143f03ee2af20e0a31777879597bcb9f72cd9a6`、validate_layout.exe `339bc2841e3bbf7f6e3035ef28af5ed91f6b9f5971310d5173ffb58d9e633a14`、declarative-ui.schema.json `3ad7f4efcde54e11b8b484e72aa7b2c4e4068bc2a824451c3c52da3f0349b629`、part-types.json `26cc98f0692c036fda0c1fe595fded01068daaee18b9512295dd57766c454771`、PropertyNames.h `90a6a0802314dcdf6530f584bbc9a4ec945c7a40a238e9e5ff84bb530c1af32c`（803 常量）、UICornerstoneAPI.h `fbc02ce92d8470869c19e4c431c18ba33f596df36b5987246df9dccf4789d123`、UICornerstone.h `04e8e8a0d453a383ff25696b46f833b709086051b6fd0f75f0a5dab4f4686bd1`。
- 独立代码检视：`第 4 轮全新独立只读代码检视通过（无阻塞；第 1 轮 4 阻塞/7 非阻塞、第 2 轮 1 阻塞、第 3 轮 3 文档阻塞均已按各自 §11.3 / 记录修复并复检）`。
- CR 状态：设计器项 closed（2026-12-27 设计器联调/独立检视闭环，见设计器 Temp 清单）；引擎项 closed。

### 11.3 独立代码检视修复记录

- 第 1 轮（全新独立只读会话）：**不通过（4 阻塞 / 7 非阻塞）**。修复：①`HistoryState` 改为不透明前置声明 + cpp 内定义，内部 hunk/entry/枚举改 protected，`restoreHistoryState` 增 `validateHistoryState` 完整结构/预算/边界校验，FNV-1a 恢复标准 offset basis；②补 T13 2MB/20k 行 24 样本性能用例与 `design/test-reports/CR20261226001_UndoRedo_Perf.md`（SDL3 Release 参考门禁断言，其余后端记录）；③补强 T2/T3/T6/T7/T8/T9/T10/T12 测试（`EditBoxTestAccess` 白盒预算闭包/前缀和/合并组首 before、FakeClipboardInputBackend 剪贴板、净零/UTF-8、回调重入 undo/redo/edit、C ABI 非 EditBox/跨实例/禁用/隐藏/剪贴板、Binding T10 多视口缓存、ComboBox restorePreviousSelection/NUD/InlineEditBox、只读 onEnter 与同值/变化断组）；④修复非阻塞：ThemeStyle 显式 `tab-width` 仅整数采集、滚动条/ComboBox 箭头/`setTabIndent/setTabWidth` 断组、批处理等长 hunk 行宽失效、文档 figure 图注/示例/API 映射/CR25001 引用/requirements 状态与性能报告口径；待第 2 轮独立会话复检。
- 第 2 轮（全新独立只读会话）：**不通过（1 阻塞）**：`validateHistoryState` 以当前文本长度约束历史 hunk 会拒绝合法缩短快照（末尾删除/缩短替换/Shift+Tab/删至空）——已改为按 undo/redo 栈链推导每条目 beforeSize/afterSize 校验 hunk/选区边界，并补 T7 末尾删除/缩短替换/删至空/多行 Shift+Tab 快照恢复 undo 测试；非阻塞同步：C ABI 系统剪贴板条件块移除（C++ FakeClipboardInputBackend 确定性覆盖）、状态/记录措辞待第 3 轮结果、性能报告口径；待第 3 轮独立会话复检。
- 第 3 轮（全新独立只读会话）：**不通过（3 文档阻塞 / 3 非阻塞）**（均为文档/记录一致性，不涉及实现）：CR26002 设计/历史/requirements 的旧性能数值、正例+6负例口径、全量回归嵌套反引号、字面 Tab 与轮次占位已修正；源码/测试/发布物复核无新问题；待第 4 轮独立会话复检。
- 第 4 轮（全新独立只读会话）：**通过（无阻塞）**；确认第 1/2/3 轮所有阻塞与非阻塞（含 validateHistoryState 链式校验/缩短快照恢复、T13/T12 性能报告、测试计数 185/123/59/44/84、release/submodule 文件与哈希、文档/记录一致性）均已闭合；仅提出 5 项记录措辞滞后非阻塞建议，已同步修正为最终通过状态（header/CR 行/修订行/§11.3/requirements/history），可交付归档。
