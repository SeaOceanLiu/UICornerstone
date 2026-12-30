// UICornerstone C++ Binding — 动态 API 层实现（纯 LoadLibrary 模式）
// 许可证 MIT。所有 C ABI 导出均经 GetProcAddress 运行时解析，
// 不链接 UICornerstone_dll.lib；核心 DLL 进程级驻留（不主动 FreeLibrary）。
#include "DynamicApi.h"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#undef NOMINMAX
#endif

namespace UICornerstone {
namespace Dyn {

// ============================================================
// GetProcAddress 解析（C4191 不安全转换警告：经 void* 槽位写入）
// 成员统一 fn 前缀（token paste）：windows.h 的 UNICODE 条件宏
// （CreateDialog→CreateDialogA/W 等）只匹配完整 token，fnCreateDialog
// 与之无冲突，故无需 #undef。
// 导出名经 #name 字符串化（# 阻止参数宏展开）→ 恒为 "UICornerstone_<name>"。
// ============================================================
#ifdef _WIN32
#define RESOLVE(name) \
    do { \
        FARPROC p = ::GetProcAddress(h, "UICornerstone_" #name); \
        if (p) { void** slot = reinterpret_cast<void**>(&api.fn##name); *slot = reinterpret_cast<void*>(p); } \
    } while (0)
#else
#define RESOLVE(name) (void)0
#endif

static Api& LoadInto(Api& api, void* handle) {
#ifdef _WIN32
    HMODULE h = static_cast<HMODULE>(handle);

    RESOLVE(CreateInstance);
    RESOLVE(DestroyInstance);
    RESOLVE(CreateInstanceFromPlugin);

    RESOLVE(SetBackendConfig);
    RESOLVE(SetBackendConfigInt);
    RESOLVE(SetBackendConfigBool);
    RESOLVE(GetBackendConfig);
    RESOLVE(GetBackendConfigInt);
    RESOLVE(GetBackendConfigBool);

    RESOLVE(CreateViewport);
    RESOLVE(SetViewport);
    RESOLVE(SetViewportBackgroundColor);
    RESOLVE(GetViewport);

    RESOLVE(SetViewportScaleMode);
    RESOLVE(GetViewportScaleMode);
    RESOLVE(SetCanvasSize);
    RESOLVE(GetViewportScale);
    RESOLVE(SetViewportAnchor);

    RESOLVE(GetWindowSize);
    RESOLVE(SetWindowSize);
    RESOLVE(GetNativeWindowHandle);
    RESOLVE(SetWindowVisible);
    RESOLVE(GetWindowVisible);
    RESOLVE(SetWindowAlwaysOnTop);
    RESOLVE(GetWindowAlwaysOnTop);
    RESOLVE(SetWindowForeground);
    RESOLVE(SetWindowResizeCallback);
    RESOLVE(SetDropFileCallback);

    RESOLVE(ProcessEvents);
    RESOLVE(Update);
    RESOLVE(PushUIEvent);
    RESOLVE(Render);
    RESOLVE(RenderOverlays);
    RESOLVE(Clear);
    RESOLVE(Present);
    RESOLVE(IsQuitRequested);
    RESOLVE(GetBackendCapabilities);

    RESOLVE(Debug_GetAliveCount);
    RESOLVE(Debug_GetAliveInstance);
    RESOLVE(Debug_GetActiveViewport);
    RESOLVE(Debug_IsControlFocused);

    RESOLVE(ApplyTheme);
    RESOLVE(SetThemeVariant);
    RESOLVE(GetThemeVariant);
    RESOLVE(ClearThemeOverrides);
    RESOLVE(RefreshResponsiveTheme);
    RESOLVE(GetActiveMedia);
    RESOLVE(SetContentPadding);
    RESOLVE(GetContentPadding);
    RESOLVE(LoadLayout);
    RESOLVE(LoadLayoutFromFile);
    RESOLVE(FindControl);
    RESOLVE(SetControlId);
    RESOLVE(RegisterAction);

    RESOLVE(LoadComponentPackage);
    RESOLVE(LoadComponentPackageFromFile);
    RESOLVE(BindComponentMap);
    RESOLVE(BindComponentMapFromFile);
    RESOLVE(FreeComponentResult);
    RESOLVE(ComponentResult_GetStatus);
    RESOLVE(ComponentResult_GetErrorCode);
    RESOLVE(ComponentResult_GetIdempotent);
    RESOLVE(ComponentResult_GetString);
    RESOLVE(ComponentResult_GetBindingCount);
    RESOLVE(ComponentResult_GetBinding);
    RESOLVE(ComponentResult_GetDiagnosticCount);
    RESOLVE(ComponentResult_GetDiagnostic);

    RESOLVE(CreateButton);
    RESOLVE(CreateLabel);
    RESOLVE(CreateCheckBox);
    RESOLVE(CreateEditBox);
    RESOLVE(CreateProgressBar);
    RESOLVE(CreateSlider);
    RESOLVE(CreatePanel);
    RESOLVE(CreateTextArea);
    RESOLVE(CreateWinFrame);
    RESOLVE(CreateMenuBar);
    RESOLVE(CreateMenuPanel);
    RESOLVE(CreateMenuItem);
    RESOLVE(MenuBarAddMenu);
    RESOLVE(MenuBarRemoveMenu);
    RESOLVE(MenuPanelAddItem);
    RESOLVE(MenuPanelAddSeparator);
    RESOLVE(MenuPanelRemoveItem);
    RESOLVE(MenuItemSetSubMenu);
    RESOLVE(MenuItemSetLeadingControl);
    RESOLVE(MenuItemSetLeadingGap);
    RESOLVE(IsPointInVisiblePopup);
    RESOLVE(SetTooltipEnabled);
    RESOLVE(GetTooltipEnabled);
    RESOLVE(SetTooltipDelay);
    RESOLVE(GetTooltipDelay);
    RESOLVE(SetTooltipMaxWidth);
    RESOLVE(GetTooltipMaxWidth);
    RESOLVE(DismissTooltip);
    RESOLVE(SetTooltipProvider);
    RESOLVE(CreateColorPicker);
    RESOLVE(CreateNumericUpDown);
    RESOLVE(CreateComboBox);
    RESOLVE(CreateSplitter);
    RESOLVE(CreateScrollBar);
    RESOLVE(CreateTreeView);
    RESOLVE(CreateShape);
    RESOLVE(CreateListView);
    RESOLVE(ListViewAddRow);
    RESOLVE(ListViewRemoveRow);
    RESOLVE(ListViewMoveRow);
    RESOLVE(ListViewSetCellText);
    RESOLVE(ListViewGetCellText);
    RESOLVE(ListViewAddColumn);
    RESOLVE(ListViewSetColumnWidth);
    RESOLVE(ListViewBeginEditCell);
    RESOLVE(ListViewCommitEdit);
    RESOLVE(ListViewCancelEdit);
    RESOLVE(ListViewIsEditing);
    RESOLVE(ListViewGetEditingCell);
    RESOLVE(ListViewHitTestColumnDivider);
    RESOLVE(ListViewBeginColumnResize);
    RESOLVE(ListViewUpdateColumnResize);
    RESOLVE(ListViewEndColumnResize);
    RESOLVE(ListViewCancelColumnResize);
    RESOLVE(ListViewSetColumnResizeCursor);
    RESOLVE(ListViewSetCellControl);
    RESOLVE(ListViewClearCellControl);
    RESOLVE(ListViewGetCellControl);
    RESOLVE(ListViewSetCellLeadingControl);
    RESOLVE(CreateStatusBar);
    RESOLVE(CreateContextMenu);
    RESOLVE(CreateTabControl);
    RESOLVE(CreateCodeEditor);
    RESOLVE(CodeEditorLoadStyleDefs);
    RESOLVE(CodeEditorSetStyleSpans);
    RESOLVE(StatusBarAddItem);
    RESOLVE(StatusBarSetItemText);
    RESOLVE(StatusBarSetItemTextColor);
    RESOLVE(StatusBarSetItemBackgroundColor);
    RESOLVE(StatusBarSetItemFontSize);
    RESOLVE(StatusBarSetItemTextShadow);
    RESOLVE(StatusBarSetItemFontName);
    RESOLVE(StatusBarSetItemHoverBackgroundColor);
    RESOLVE(StatusBarRemoveItem);
    RESOLVE(ListViewInsertRow);
    RESOLVE(ListViewInsertColumn);
    RESOLVE(ListViewRemoveColumn);
    RESOLVE(ListViewSetRowCells);
    RESOLVE(ListViewSetRowLeadingControl);
    RESOLVE(ListViewSetCellStyle);
    RESOLVE(ListViewSetColumnHeaderStyle);
    RESOLVE(ListViewSetColumnHeaderBackground);
    RESOLVE(ListViewSetColumnHeaderShadow);
    RESOLVE(ListViewSetColumnIcon);
    RESOLVE(ListViewSetColumnSorter);
    RESOLVE(ListViewSetColumnValues);
    RESOLVE(ListViewSetCellShadow);
    RESOLVE(ListViewSetCellTextColor);
    RESOLVE(ListViewSetCellFontName);
    RESOLVE(ListViewSetColumnHeaderFontName);
    RESOLVE(ListViewSetCellHoverBackgroundColor);
    RESOLVE(TreeViewSetNodeTextColor);
    RESOLVE(TreeViewSetNodeBackgroundColor);
    RESOLVE(TreeViewSetNodeShadow);
    RESOLVE(TreeViewSetNodeFont);
    RESOLVE(TreeViewSetNodeHoverBackgroundColor);
    RESOLVE(StatusBarSetItemIcon);
    RESOLVE(StatusBarSetItemLeadingInteractive);   // CR20261126002
    RESOLVE(StatusBarSetItemMenu);
    RESOLVE(ContextMenuAddItem);
    RESOLVE(ContextMenuAddItemEx);
    RESOLVE(ContextMenuAddSeparator);
    RESOLVE(ContextMenuShow);
    RESOLVE(ContextMenuClose);
    RESOLVE(ContextMenuSyncSize);
    RESOLVE(ContextMenuGetMenuPanelRect);
    RESOLVE(TabAddPage);
    RESOLVE(TabRemovePage);
    RESOLVE(TabMovePage);
    RESOLVE(TabGetItemRect);
    RESOLVE(TabSetPage);
    RESOLVE(TabSetTitle);
    RESOLVE(TabSetTabLeadingControl);
    RESOLVE(TabSetTabLeadingInteractive);   // CR20261126002：缺失时 API() 为空指针，Binding 方法降级返回 false
    RESOLVE(TabSetTabTrailingControl);      // CR20261223001
    RESOLVE(TabSetTabTrailingInteractive);  // CR20261223001：旧 DLL 缺符号 → 空指针安全返回 false
    RESOLVE(ShapeSetPoints);
    RESOLVE(ShapeMapToDrawPoint);
    RESOLVE(ShapeAddPrimitive);
    RESOLVE(ShapeSetPrimitiveColor);
    RESOLVE(ShapeSetPrimitiveFloat);
    RESOLVE(ShapeSetPrimitivePoints);
    RESOLVE(ShapeClearPrimitives);
    RESOLVE(ActorSetSourceRect);
    RESOLVE(SetInstanceScale);
    RESOLVE(GetInstanceScale);
    RESOLVE(TreeViewAddNode);
    RESOLVE(TreeViewRemoveNode);
    RESOLVE(TreeViewMoveNode);
    RESOLVE(TreeViewSetNodeLabel);
    RESOLVE(TreeViewSetNodeUserData);
    RESOLVE(TreeViewBeginEditNode);
    RESOLVE(TreeViewCommitEdit);
    RESOLVE(TreeViewCancelEdit);
    RESOLVE(TreeViewIsEditing);
    RESOLVE(TreeViewGetEditingId);
    RESOLVE(TreeViewSelectNode);
    RESOLVE(TreeViewClearSelection);
    RESOLVE(TreeViewExpandNode);
    RESOLVE(TreeViewCollapseNode);
    RESOLVE(TreeViewExpandAll);
    RESOLVE(TreeViewCollapseAll);
    RESOLVE(TreeViewClearItems);
    RESOLVE(TreeViewGetSelectedId);
    RESOLVE(TreeViewGetNodeAt);
    RESOLVE(TreeViewSetNodeEditorControl);
    RESOLVE(TreeViewSetNodeEditorLayout);
    RESOLVE(TreeViewSetNodeEditorAlign);
    RESOLVE(TreeViewSetNodeRowHeight);
    RESOLVE(TreeViewSetLabelWidth);
    RESOLVE(TreeViewGetNodeRect);
    RESOLVE(EditBoxSelectAll);
    RESOLVE(EditBoxSetSelection);
    RESOLVE(EditBoxClearSelection);
    RESOLVE(EditBoxHasSelection);
    RESOLVE(EditBoxGetCursorPosition);
    RESOLVE(EditBoxCopy);
    RESOLVE(EditBoxCut);
    RESOLVE(EditBoxPaste);
    RESOLVE(EditBoxDeleteSelectedText);
    RESOLVE(EditBoxCanUndo);
    RESOLVE(EditBoxCanRedo);
    RESOLVE(EditBoxUndo);
    RESOLVE(EditBoxRedo);
    RESOLVE(EditBoxClearUndoHistory);
    RESOLVE(EditBoxSaveHistoryState);
    RESOLVE(EditBoxRestoreHistoryState);
    RESOLVE(EditBoxDestroyHistoryState);
    RESOLVE(GetFocusedEditInfo);
    RESOLVE(NumericUpDownStep);
    RESOLVE(ComboBoxAddItem);
    RESOLVE(ComboBoxRemoveItem);
    RESOLVE(ComboBoxClearItems);
    RESOLVE(ComboBoxGetItemCount);
    RESOLVE(CreateHandleControl);
    RESOLVE(SetHandleTarget);
    RESOLVE(HandleHitTest);
    RESOLVE(SetHandleRectFilter);
    RESOLVE(SetHandleMoveVisible);
    RESOLVE(CreateImage);
    RESOLVE(CreateAnimation);
    RESOLVE(CreateAnimatedButton);
    RESOLVE(CreateDialog);
    RESOLVE(CreatePopup);
    RESOLVE(CreateConfirmPopup);

    RESOLVE(SetControlScale);
    RESOLVE(GetControlScale);
    RESOLVE(SetRect);
    RESOLVE(GetRect);
    RESOLVE(AddChildControl);
    RESOLVE(GetRoot);
    RESOLVE(Debug_ValidateHandle);
    RESOLVE(RemoveChild);
    RESOLVE(DestroyControl);
    RESOLVE(GetControlId);
    RESOLVE(AnimationPrepare);
    RESOLVE(AnimationSetFrameFilter);
    RESOLVE(CaptureRect);
    RESOLVE(CaptureViewport);
    RESOLVE(CaptureBench);
    RESOLVE(CaptureControl);
    RESOLVE(SavePixelsToFile);
    RESOLVE(GetFontCount);
    RESOLVE(GetFontName);

    RESOLVE(SetColor);
    RESOLVE(SetStateColor);
    RESOLVE(SetBool);
    RESOLVE(SetInt);
    RESOLVE(SetFloat);
    RESOLVE(SetString);
    RESOLVE(SetEnum);
    RESOLVE(SetPtr);
    RESOLVE(GetColor);
    RESOLVE(GetStateColor);
    RESOLVE(GetBool);
    RESOLVE(GetInt);
    RESOLVE(GetFloat);
    RESOLVE(GetString);
    RESOLVE(GetEnum);
    RESOLVE(GetPtr);
    RESOLVE(GetControlType);

    RESOLVE(SetCallback);
#else
    (void)api; (void)handle;
#endif
    return api;
}

// ============================================================
// 进程级单例
// ============================================================
static Api& Instance() {
    static Api api;
    return api;
}

Api& Get() {
    return Instance();
}

bool LoadCore(const char* dllName) {
    Api& api = Instance();
    if (api.loaded) return true;

#ifdef _WIN32
    HMODULE h = ::LoadLibraryA(dllName);
    if (!h) return false;
    LoadInto(api, h);
    if (!api.fnCreateInstance) {   // 关键函数必须解析成功
        ::FreeLibrary(h);
        return false;
    }
    api.coreHandle = h;
    api.loaded = true;
    return true;
#else
    (void)dllName;
    return false;
#endif
}

std::pair<UIBackendCallbacks*, void*> LoadBackend(
    const std::string& searchPath, const std::string& backend)
{
#ifdef _WIN32
    std::string dllName = "UIBackend_" + backend + ".dll";
    std::string dllPath = searchPath.empty() ? dllName : (searchPath + "/" + dllName);
    HMODULE h = ::LoadLibraryA(dllPath.c_str());
    if (!h) return {nullptr, nullptr};
    auto fn = reinterpret_cast<UIBackendCallbacks* (*)(void)>(::GetProcAddress(h, "GetUIBackendCallbacks"));
    if (!fn) { ::FreeLibrary(h); return {nullptr, nullptr}; }
    return {fn(), reinterpret_cast<void*>(h)};
#else
    (void)searchPath; (void)backend;
    return {nullptr, nullptr};
#endif
}

#undef RESOLVE

} // namespace Dyn
} // namespace UICornerstone
