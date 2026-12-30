// UICornerstone C++ Binding — 动态 API 层（纯 LoadLibrary 模式）
// 许可证 MIT。核心 DLL 与后端 DLL 全部经 LoadLibrary 显式加载，
// binding 不链接任何导入库（UICornerstone_dll.lib / UICornerstone.lib）。
#ifndef UICORNERSTONE_BINDING_DYNAMIC_API_H
#define UICORNERSTONE_BINDING_DYNAMIC_API_H

#include "UICornerstoneAPI.h"
#include <string>

namespace UICornerstone {
namespace Dyn {

// C ABI 函数指针表（与 UICornerstoneAPI.h 导出符号一一对应）。
// 成员统一 fn 前缀：规避 windows.h UNICODE 条件宏（CreateDialog→CreateDialogA/W、
// DialogBoxParamA/W 等）对成员名的预处理替换，无需 #undef。
struct Api {
    // 实例生命周期
    UIInstance (*fnCreateInstance)(const UIBackendCallbacks*, const UIInstanceConfig*) = nullptr;
    void       (*fnDestroyInstance)(UIInstance) = nullptr;
    UIInstance (*fnCreateInstanceFromPlugin)(const char*, const UIInstanceConfig*) = nullptr;

    // 后端配置
    int (*fnSetBackendConfig)(UIInstance, const char*, const char*) = nullptr;
    int (*fnSetBackendConfigInt)(UIInstance, const char*, int) = nullptr;
    int (*fnSetBackendConfigBool)(UIInstance, const char*, int) = nullptr;
    int (*fnGetBackendConfig)(UIInstance, const char*, char*, int) = nullptr;
    int (*fnGetBackendConfigInt)(UIInstance, const char*, int*) = nullptr;
    int (*fnGetBackendConfigBool)(UIInstance, const char*, int*) = nullptr;

    // 视口
    UIInstance (*fnCreateViewport)(UIInstance, UIRect) = nullptr;
    void (*fnSetViewport)(UIInstance, float, float, float, float) = nullptr;
    void (*fnGetViewport)(UIInstance, float*, float*, float*, float*) = nullptr;
    int (*fnSetViewportBackgroundColor)(UIInstance, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;

    // 视口缩放
    int (*fnSetViewportScaleMode)(UIInstance, int) = nullptr;
    int (*fnGetViewportScaleMode)(UIInstance, int*) = nullptr;
    int (*fnSetCanvasSize)(UIInstance, float, float) = nullptr;
    int (*fnGetViewportScale)(UIInstance, float*, float*) = nullptr;
    int (*fnSetViewportAnchor)(UIInstance, float, float) = nullptr;

    // 运行期窗口 API
    int (*fnGetWindowSize)(UIInstance, float*, float*) = nullptr;
    int (*fnSetWindowSize)(UIInstance, float, float) = nullptr;
    void* (*fnGetNativeWindowHandle)(UIInstance) = nullptr;
    int (*fnSetWindowVisible)(UIInstance, int) = nullptr;
    int (*fnGetWindowVisible)(UIInstance, int*) = nullptr;
    int (*fnSetWindowAlwaysOnTop)(UIInstance, int) = nullptr;
    int (*fnGetWindowAlwaysOnTop)(UIInstance, int*) = nullptr;
    int (*fnSetWindowForeground)(UIInstance) = nullptr;
    void (*fnSetWindowResizeCallback)(UIInstance, UIWindowResizeCallback, void*) = nullptr;
    void (*fnSetDropFileCallback)(UIInstance, UIEventCallback, void*) = nullptr;   // P0-100

    // 帧循环
    int (*fnProcessEvents)(UIInstance) = nullptr;   // 返回是否处理了事件（多实例调度）
    void (*fnUpdate)(UIInstance, double) = nullptr;
    void (*fnPushUIEvent)(UIInstance, const UIEvent*) = nullptr;
    void (*fnRender)(UIInstance) = nullptr;
    void (*fnRenderOverlays)(UIInstance) = nullptr;   // P0-52①
    void (*fnClear)(UIInstance) = nullptr;
    void (*fnPresent)(UIInstance) = nullptr;
    int  (*fnIsQuitRequested)(UIInstance) = nullptr;
    uint32_t (*fnGetBackendCapabilities)(UIInstance) = nullptr;

    // Debug 辅助
    int        (*fnDebug_GetAliveCount)(void) = nullptr;
    UIInstance (*fnDebug_GetAliveInstance)(int) = nullptr;
    UIInstance (*fnDebug_GetActiveViewport)(UIInstance) = nullptr;
    int        (*fnDebug_IsControlFocused)(UIInstance, UIControlHandle) = nullptr;

    // 布局系统
    int             (*fnLoadLayout)(UIInstance, const char*) = nullptr;
    int             (*fnLoadLayoutFromFile)(UIInstance, const char*) = nullptr;
    UIControlHandle (*fnFindControl)(UIInstance, const char*) = nullptr;
    int             (*fnSetControlId)(UIInstance, UIControlHandle, const char*) = nullptr;
    void            (*fnRegisterAction)(UIInstance, const char*, UIActionCallback, void*) = nullptr;

    // CR20261228001：组件包/映射表（13 个符号）
    UIComponentResultHandle (*fnLoadComponentPackage)(UIInstance, const char*, const char*, const char*) = nullptr;
    UIComponentResultHandle (*fnLoadComponentPackageFromFile)(UIInstance, const char*, const char*, const char*) = nullptr;
    UIComponentResultHandle (*fnBindComponentMap)(UIInstance, const char*) = nullptr;
    UIComponentResultHandle (*fnBindComponentMapFromFile)(UIInstance, const char*) = nullptr;
    void (*fnFreeComponentResult)(UIComponentResultHandle) = nullptr;
    int (*fnComponentResult_GetStatus)(UIComponentResultHandle) = nullptr;
    int (*fnComponentResult_GetErrorCode)(UIComponentResultHandle) = nullptr;
    int (*fnComponentResult_GetIdempotent)(UIComponentResultHandle) = nullptr;
    const char* (*fnComponentResult_GetString)(UIComponentResultHandle, int) = nullptr;
    int (*fnComponentResult_GetBindingCount)(UIComponentResultHandle) = nullptr;
    const UIComponentBindingInfo* (*fnComponentResult_GetBinding)(UIComponentResultHandle, int) = nullptr;
    int (*fnComponentResult_GetDiagnosticCount)(UIComponentResultHandle) = nullptr;
    const UIComponentDiagnostic* (*fnComponentResult_GetDiagnostic)(UIComponentResultHandle, int) = nullptr;

    // 编程式控件创建
    UIControlHandle (*fnCreateButton)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateLabel)(UIInstance, const char*, float, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateCheckBox)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateEditBox)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateProgressBar)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateSlider)(UIInstance, float, float, float, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreatePanel)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateTextArea)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateWinFrame)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateMenuBar)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateMenuPanel)(UIInstance, float, float) = nullptr;
    UIControlHandle (*fnCreateMenuItem)(UIInstance, const char*, int, float, float) = nullptr;
    void (*fnMenuBarAddMenu)(UIInstance, UIControlHandle, const char*, UIControlHandle) = nullptr;
    int (*fnMenuBarRemoveMenu)(UIInstance, UIControlHandle, const char*) = nullptr;   // P0-69
    void (*fnMenuPanelAddItem)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;
    void (*fnMenuPanelAddSeparator)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnMenuPanelRemoveItem)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;   // P0-98
    void (*fnMenuItemSetSubMenu)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;
    int (*fnMenuItemSetLeadingControl)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;   // CR20261126001
    int (*fnMenuItemSetLeadingGap)(UIInstance, UIControlHandle, float) = nullptr;                  // CR20261126001
    int (*fnIsPointInVisiblePopup)(UIInstance, float, float) = nullptr;                            // CR20261127002
    int (*fnSetTooltipEnabled)(UIInstance, int) = nullptr;                                          // CR20261127004
    int (*fnGetTooltipEnabled)(UIInstance, int*) = nullptr;
    int (*fnSetTooltipDelay)(UIInstance, int) = nullptr;
    int (*fnGetTooltipDelay)(UIInstance, int*) = nullptr;
    int (*fnSetTooltipMaxWidth)(UIInstance, float) = nullptr;
    int (*fnGetTooltipMaxWidth)(UIInstance, float*) = nullptr;
    int (*fnDismissTooltip)(UIInstance) = nullptr;
    int (*fnSetTooltipProvider)(UIInstance, UITooltipProviderCallback, void*) = nullptr;   // CR20261129003
    UIControlHandle (*fnCreateColorPicker)(UIInstance, float, float, float, float, const char*, float, float) = nullptr;
    UIControlHandle (*fnCreateNumericUpDown)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateComboBox)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateSplitter)(UIInstance, float, float, float, float, int, float, float) = nullptr;
    UIControlHandle (*fnCreateScrollBar)(UIInstance, float, float, float, float, int, float, float) = nullptr;
    UIControlHandle (*fnCreateTreeView)(UIInstance, float, float, float, float, float, float) = nullptr;

    // Shape 形状控件
    UIControlHandle (*fnCreateShape)(UIInstance, float, float, float, float, float, float) = nullptr;
    // ListView 列表控件（属性走 Control::Set* 通用接口；数据/对象类专用）
    UIControlHandle (*fnCreateListView)(UIInstance, float, float, float, float, float, float) = nullptr;
    // StatusBar 状态栏控件
    UIControlHandle (*fnCreateStatusBar)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateContextMenu)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateTabControl)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateCodeEditor)(UIInstance, float, float, float, float, float, float) = nullptr;
    int (*fnCodeEditorLoadStyleDefs)(UIInstance, UIControlHandle, const char*) = nullptr;
    int (*fnCodeEditorSetStyleSpans)(UIInstance, UIControlHandle, const UICodeEditorStyleSpan*, int) = nullptr;
    int (*fnStatusBarAddItem)(UIInstance, UIControlHandle, const char*, const char*, int) = nullptr;
    int (*fnStatusBarSetItemText)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;
    int (*fnStatusBarSetItemTextColor)(UIInstance, UIControlHandle, const char*, UIColor, const char*) = nullptr;      // P0-55
    int (*fnStatusBarSetItemBackgroundColor)(UIInstance, UIControlHandle, const char*, UIColor) = nullptr;             // P0-55
    int (*fnStatusBarSetItemFontSize)(UIInstance, UIControlHandle, const char*, float) = nullptr;                     // P0-58
    int (*fnStatusBarSetItemTextShadow)(UIInstance, UIControlHandle, const char*, UIColor, float, float) = nullptr;   // P0-58
    int (*fnStatusBarSetItemFontName)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;               // P0-63⑤
    int (*fnStatusBarSetItemHoverBackgroundColor)(UIInstance, UIControlHandle, const char*, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;  // P0-64④
    int (*fnStatusBarRemoveItem)(UIInstance, UIControlHandle, const char*) = nullptr;
    int (*fnListViewAddRow)(UIInstance, UIControlHandle, const char*, int, const char* const*) = nullptr;
    int (*fnListViewRemoveRow)(UIInstance, UIControlHandle, int) = nullptr;
    int (*fnListViewMoveRow)(UIInstance, UIControlHandle, int, int) = nullptr;   // P0-94
    int (*fnListViewSetCellText)(UIInstance, UIControlHandle, int, int, const char*) = nullptr;
    int (*fnListViewGetCellText)(UIInstance, UIControlHandle, int, int, char*, int) = nullptr;
    int (*fnListViewAddColumn)(UIInstance, UIControlHandle, const char*, float, int) = nullptr;
    int (*fnListViewSetColumnWidth)(UIInstance, UIControlHandle, int, float) = nullptr;
    int (*fnListViewBeginEditCell)(UIInstance, UIControlHandle, int, int) = nullptr;
    int (*fnListViewCommitEdit)(UIInstance, UIControlHandle) = nullptr;
    int (*fnListViewCancelEdit)(UIInstance, UIControlHandle) = nullptr;
    int (*fnListViewIsEditing)(UIInstance, UIControlHandle) = nullptr;
    int (*fnListViewGetEditingCell)(UIInstance, UIControlHandle, int*, int*, int*) = nullptr;
    int (*fnListViewHitTestColumnDivider)(UIInstance, UIControlHandle, float, float) = nullptr;
    int (*fnListViewBeginColumnResize)(UIInstance, UIControlHandle, int, float) = nullptr;
    float (*fnListViewUpdateColumnResize)(UIInstance, UIControlHandle, float) = nullptr;
    int (*fnListViewEndColumnResize)(UIInstance, UIControlHandle, int) = nullptr;
    int (*fnListViewCancelColumnResize)(UIInstance, UIControlHandle) = nullptr;
    int (*fnListViewSetColumnResizeCursor)(UIInstance, UIControlHandle, int) = nullptr;
    int (*fnListViewSetCellControl)(UIInstance, UIControlHandle, int, int, UIControlHandle, int) = nullptr;
    int (*fnListViewClearCellControl)(UIInstance, UIControlHandle, int, int) = nullptr;
    UIControlHandle (*fnListViewGetCellControl)(UIInstance, UIControlHandle, int, int) = nullptr;
    int (*fnListViewSetCellLeadingControl)(UIInstance, UIControlHandle, int, int, void*) = nullptr;
    int (*fnListViewInsertRow)(UIInstance, UIControlHandle, int, const char*, int, const char* const*) = nullptr;
    int (*fnListViewInsertColumn)(UIInstance, UIControlHandle, int, const char*, float, int) = nullptr;
    int (*fnListViewRemoveColumn)(UIInstance, UIControlHandle, int) = nullptr;
    int (*fnListViewSetRowCells)(UIInstance, UIControlHandle, int, int, const char* const*) = nullptr;
    int (*fnListViewSetRowLeadingControl)(UIInstance, UIControlHandle, int, void*) = nullptr;
    int (*fnListViewSetCellStyle)(UIInstance, UIControlHandle, int, int, uint8_t, uint8_t, uint8_t, uint8_t, int) = nullptr;
    int (*fnListViewSetColumnHeaderStyle)(UIInstance, UIControlHandle, int, uint8_t, uint8_t, uint8_t, uint8_t, int) = nullptr;
    int (*fnListViewSetColumnHeaderBackground)(UIInstance, UIControlHandle, int, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;           // P0-56
    int (*fnListViewSetColumnHeaderShadow)(UIInstance, UIControlHandle, int, uint8_t, uint8_t, uint8_t, uint8_t, float, float) = nullptr;  // P0-56
    int (*fnListViewSetColumnIcon)(UIInstance, UIControlHandle, int, void*) = nullptr;
    int (*fnListViewSetColumnSorter)(UIInstance, UIControlHandle, int, ListViewSortFn, void*) = nullptr;
    int (*fnListViewSetColumnValues)(UIInstance, UIControlHandle, int, int, const char* const*) = nullptr;
    int (*fnListViewSetCellShadow)(UIInstance, UIControlHandle, int, int, uint8_t, uint8_t, uint8_t, uint8_t, float, float) = nullptr;
    int (*fnListViewSetCellTextColor)(UIInstance, UIControlHandle, int, int, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;   // P0-62①
    int (*fnListViewSetCellFontName)(UIInstance, UIControlHandle, int, int, const char*) = nullptr;                            // P0-63②
    int (*fnListViewSetColumnHeaderFontName)(UIInstance, UIControlHandle, int, const char*) = nullptr;                         // P0-63③
    int (*fnListViewSetCellHoverBackgroundColor)(UIInstance, UIControlHandle, int, int, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;  // P0-64③
    int (*fnTreeViewSetNodeTextColor)(UIInstance, UIControlHandle, const char*, uint8_t, uint8_t, uint8_t, uint8_t, const char*) = nullptr;   // P0-62②
    int (*fnTreeViewSetNodeBackgroundColor)(UIInstance, UIControlHandle, const char*, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;           // P0-62②
    int (*fnTreeViewSetNodeShadow)(UIInstance, UIControlHandle, const char*, uint8_t, uint8_t, uint8_t, uint8_t, float, float) = nullptr;      // P0-62②
    int (*fnTreeViewSetNodeFont)(UIInstance, UIControlHandle, const char*, const char*, int) = nullptr;                                        // P0-63④
    int (*fnTreeViewSetNodeHoverBackgroundColor)(UIInstance, UIControlHandle, const char*, uint8_t, uint8_t, uint8_t, uint8_t) = nullptr;       // P0-64④
    int (*fnStatusBarSetItemIcon)(UIInstance, UIControlHandle, const char*, void*) = nullptr;
    int (*fnStatusBarSetItemLeadingInteractive)(UIInstance, UIControlHandle, const char*, int) = nullptr;   // CR20261126002
    int (*fnStatusBarSetItemMenu)(UIInstance, UIControlHandle, const char*, void*) = nullptr;
    int (*fnContextMenuAddItem)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;
    UIControlHandle (*fnContextMenuAddItemEx)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;   // P0-105
    int (*fnContextMenuAddSeparator)(UIInstance, UIControlHandle) = nullptr;
    int (*fnContextMenuShow)(UIInstance, UIControlHandle, float, float) = nullptr;
    int (*fnContextMenuClose)(UIInstance, UIControlHandle) = nullptr;
    int (*fnContextMenuSyncSize)(UIInstance, UIControlHandle) = nullptr;   // CR20261112002
    int (*fnContextMenuGetMenuPanelRect)(UIInstance, UIControlHandle, float*, float*, float*, float*) = nullptr;
    int (*fnTabAddPage)(UIInstance, UIControlHandle, const char*) = nullptr;
    int (*fnTabRemovePage)(UIInstance, UIControlHandle, int) = nullptr;   // P0-69
    int (*fnTabMovePage)(UIInstance, UIControlHandle, int, int) = nullptr;   // P0-91
    int (*fnTabGetItemRect)(UIInstance, UIControlHandle, int, float*, float*, float*, float*) = nullptr;   // P0-91
    int (*fnTabSetPage)(UIInstance, UIControlHandle, int, void*) = nullptr;
    int (*fnTabSetTitle)(UIInstance, UIControlHandle, int, const char*) = nullptr;
    int (*fnTabSetTabLeadingControl)(UIInstance, UIControlHandle, int, void*) = nullptr;
    int (*fnTabSetTabLeadingInteractive)(UIInstance, UIControlHandle, int, int) = nullptr;   // CR20261126002
    int (*fnTabSetTabTrailingControl)(UIInstance, UIControlHandle, int, void*) = nullptr;    // CR20261223001
    int (*fnTabSetTabTrailingInteractive)(UIInstance, UIControlHandle, int, int) = nullptr;  // CR20261223001
    int (*fnShapeSetPoints)(UIInstance, UIControlHandle, int, const float*, const float*) = nullptr;
    int (*fnShapeMapToDrawPoint)(UIInstance, UIControlHandle, float, float, float*, float*) = nullptr;
    int (*fnShapeAddPrimitive)(UIInstance, UIControlHandle, const char*, float, float, float, float) = nullptr;
    int (*fnShapeSetPrimitiveColor)(UIInstance, UIControlHandle, int, const char*, UIColor) = nullptr;
    int (*fnShapeSetPrimitiveFloat)(UIInstance, UIControlHandle, int, const char*, float) = nullptr;
    int (*fnShapeSetPrimitivePoints)(UIInstance, UIControlHandle, int, int, const float*, const float*) = nullptr;
    int (*fnShapeClearPrimitives)(UIInstance, UIControlHandle) = nullptr;
    int (*fnActorSetSourceRect)(UIInstance, UIControlHandle, float, float, float, float) = nullptr;
    int (*fnSetInstanceScale)(UIInstance, float, float) = nullptr;
    int (*fnGetInstanceScale)(UIInstance, float*, float*) = nullptr;
    int  (*fnTreeViewAddNode)(UIInstance, UIControlHandle, const char*, const char*, const char*, int) = nullptr;
    int  (*fnTreeViewRemoveNode)(UIInstance, UIControlHandle, const char*) = nullptr;
    int  (*fnTreeViewMoveNode)(UIInstance, UIControlHandle, const char*, const char*, int) = nullptr;   // P0-94
    int  (*fnTreeViewSetNodeLabel)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;
    int  (*fnTreeViewSetNodeUserData)(UIInstance, UIControlHandle, const char*, void*) = nullptr;
    int  (*fnTreeViewBeginEditNode)(UIInstance, UIControlHandle, const char*) = nullptr;
    int  (*fnTreeViewCommitEdit)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnTreeViewCancelEdit)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnTreeViewIsEditing)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnTreeViewGetEditingId)(UIInstance, UIControlHandle, char*, int, int*) = nullptr;
    int  (*fnTreeViewSelectNode)(UIInstance, UIControlHandle, const char*) = nullptr;
    void (*fnTreeViewClearSelection)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnTreeViewExpandNode)(UIInstance, UIControlHandle, const char*) = nullptr;
    int  (*fnTreeViewCollapseNode)(UIInstance, UIControlHandle, const char*) = nullptr;
    void (*fnTreeViewExpandAll)(UIInstance, UIControlHandle) = nullptr;
    void (*fnTreeViewCollapseAll)(UIInstance, UIControlHandle) = nullptr;
    void (*fnTreeViewClearItems)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnTreeViewGetSelectedId)(UIInstance, UIControlHandle, char*, int) = nullptr;
    int  (*fnTreeViewGetNodeAt)(UIInstance, UIControlHandle, float, float, char*, int) = nullptr;   // P0-107
    int  (*fnTreeViewSetNodeEditorControl)(UIInstance, UIControlHandle, const char*, UIControlHandle) = nullptr;
    int  (*fnTreeViewSetNodeEditorLayout)(UIInstance, UIControlHandle, const char*, float, float) = nullptr;
    int  (*fnTreeViewSetNodeEditorAlign)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;
    int  (*fnTreeViewSetNodeRowHeight)(UIInstance, UIControlHandle, const char*, float) = nullptr;
    int  (*fnTreeViewSetLabelWidth)(UIInstance, UIControlHandle, float) = nullptr;
    int  (*fnTreeViewGetNodeRect)(UIInstance, UIControlHandle, const char*, float*, float*, float*, float*) = nullptr;

    // EditBox / TextArea 文本操作
    int  (*fnEditBoxSelectAll)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxSetSelection)(UIInstance, UIControlHandle, int, int) = nullptr;
    int  (*fnEditBoxClearSelection)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxHasSelection)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxGetCursorPosition)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxCopy)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxCut)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxPaste)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxDeleteSelectedText)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxCanUndo)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxCanRedo)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxUndo)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxRedo)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxClearUndoHistory)(UIInstance, UIControlHandle) = nullptr;
    UIEditHistoryStateHandle (*fnEditBoxSaveHistoryState)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnEditBoxRestoreHistoryState)(UIInstance, UIControlHandle, UIEditHistoryStateHandle) = nullptr;
    void (*fnEditBoxDestroyHistoryState)(UIEditHistoryStateHandle) = nullptr;
    int  (*fnGetFocusedEditInfo)(UIInstance, UIEditFocusInfo*) = nullptr;

    // NumericUpDown 数值操作
    int  (*fnNumericUpDownStep)(UIInstance, UIControlHandle, int) = nullptr;

    // ComboBox 选项操作
    int  (*fnComboBoxAddItem)(UIInstance, UIControlHandle, const char*, const char*, int) = nullptr;
    int  (*fnComboBoxRemoveItem)(UIInstance, UIControlHandle, int) = nullptr;
    int  (*fnComboBoxClearItems)(UIInstance, UIControlHandle) = nullptr;
    int  (*fnComboBoxGetItemCount)(UIInstance, UIControlHandle) = nullptr;
    UIControlHandle (*fnCreateHandleControl)(UIInstance, UIControlHandle, float, float, float, float, float, float) = nullptr;
    int             (*fnSetHandleTarget)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;
    int             (*fnHandleHitTest)(UIInstance, UIControlHandle, float, float, int*) = nullptr;
    int             (*fnSetHandleRectFilter)(UIInstance, UIControlHandle, UIHandleRectFilter, void*) = nullptr;
    int             (*fnSetHandleMoveVisible)(UIInstance, UIControlHandle, int) = nullptr;
    UIControlHandle (*fnCreateImage)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateAnimation)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateAnimatedButton)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateDialog)(UIInstance, const char*, const char*, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreatePopup)(UIInstance, float, float, float, float, float, float) = nullptr;
    UIControlHandle (*fnCreateConfirmPopup)(UIInstance, const char*, float, float, float, float, float, float) = nullptr;

    // 控件通用操作
    int (*fnSetControlScale)(UIInstance, UIControlHandle, float, float) = nullptr;   // CR20261216001
    int (*fnGetControlScale)(UIInstance, UIControlHandle, float*, float*) = nullptr; // CR20261216001
    void (*fnSetRect)(UIInstance, UIControlHandle, float, float, float, float) = nullptr;
    void (*fnGetRect)(UIInstance, UIControlHandle, float*, float*, float*, float*) = nullptr;
    void (*fnAddChildControl)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;
    UIControlHandle (*fnGetRoot)(UIInstance) = nullptr;   // P0-61
    int (*fnDebug_ValidateHandle)(UIInstance, UIControlHandle) = nullptr;   // P0-84c
    int  (*fnRemoveChild)(UIInstance, UIControlHandle, UIControlHandle) = nullptr;   // P0-50
    void (*fnDestroyControl)(UIInstance, UIControlHandle) = nullptr;
    const char* (*fnGetControlId)(UIInstance, UIControlHandle) = nullptr;

    // LuotiAni 动画操作
    int (*fnAnimationPrepare)(UIInstance, UIControlHandle, int) = nullptr;
    int (*fnAnimationSetFrameFilter)(UIInstance, UIControlHandle, int) = nullptr;

    // 截图读回
    int (*fnCaptureRect)(UIInstance, float, float, float, float, uint8_t*, int*, int*) = nullptr;
    int (*fnCaptureViewport)(UIInstance, uint8_t*, int*, int*) = nullptr;
    int (*fnCaptureBench)(UIInstance, uint8_t*, int*, int*) = nullptr;
    int (*fnCaptureControl)(UIInstance, UIControlHandle, uint8_t*, int*, int*) = nullptr;
    int (*fnSavePixelsToFile)(const uint8_t*, int, int, const char*) = nullptr;

    // 字体枚举清单（P0-48 扩展②）
    int (*fnGetFontCount)() = nullptr;
    int (*fnGetFontName)(int, char*, int) = nullptr;

    // 属性系统
    int (*fnSetColor)(UIInstance, UIControlHandle, const char*, UIColor) = nullptr;
    int (*fnSetStateColor)(UIInstance, UIControlHandle, const char*, UIStateColor) = nullptr;
    int (*fnSetBool)(UIInstance, UIControlHandle, const char*, int) = nullptr;
    int (*fnSetInt)(UIInstance, UIControlHandle, const char*, int) = nullptr;
    int (*fnSetFloat)(UIInstance, UIControlHandle, const char*, float) = nullptr;
    int (*fnSetString)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;
    int (*fnSetEnum)(UIInstance, UIControlHandle, const char*, const char*) = nullptr;
    int (*fnSetPtr)(UIInstance, UIControlHandle, const char*, void*) = nullptr;
    int (*fnGetColor)(UIInstance, UIControlHandle, const char*, UIColor*) = nullptr;
    int (*fnGetStateColor)(UIInstance, UIControlHandle, const char*, UIStateColor*) = nullptr;
    int (*fnGetBool)(UIInstance, UIControlHandle, const char*, int*) = nullptr;
    int (*fnGetInt)(UIInstance, UIControlHandle, const char*, int*) = nullptr;
    int (*fnGetFloat)(UIInstance, UIControlHandle, const char*, float*) = nullptr;
    int (*fnGetString)(UIInstance, UIControlHandle, const char*, char*, int, int*) = nullptr;
    int (*fnApplyTheme)(UIInstance, const char*) = nullptr;
    int (*fnSetThemeVariant)(UIInstance, const char*) = nullptr;
    int (*fnGetThemeVariant)(UIInstance, char*, int, int*) = nullptr;
    int (*fnClearThemeOverrides)(UIInstance, UIControlHandle) = nullptr;
    int (*fnRefreshResponsiveTheme)(UIInstance, float, float) = nullptr;
    int (*fnGetActiveMedia)(UIInstance, char*, int, int*) = nullptr;
    int (*fnSetContentPadding)(UIInstance, UIControlHandle, float, float, float, float) = nullptr;
    int (*fnGetContentPadding)(UIInstance, UIControlHandle, float*, float*, float*, float*) = nullptr;   // P0-108：长度查询（cap,outLen）
    int (*fnGetEnum)(UIInstance, UIControlHandle, const char*, char*, int) = nullptr;
    int (*fnGetPtr)(UIInstance, UIControlHandle, const char*, void**) = nullptr;
    int (*fnGetControlType)(UIInstance, UIControlHandle, char*, int) = nullptr;

    // 回调
    int (*fnSetCallback)(UIInstance, UIControlHandle, const char*, UIEventCallback, void*) = nullptr;

    // 核心 DLL 句柄（进程级驻留，不主动卸载）
    void* coreHandle = nullptr;
    bool loaded = false;
};

// 进程级函数指针表（静态单例，首次访问加载）
Api& Get();

// 加载核心 DLL 并全量解析 C ABI 导出。重复调用幂等。
// dllName 缺省 "UICornerstone.dll"（exe 同目录 / 系统搜索）。
bool LoadCore(const char* dllName);

// 加载后端插件 DLL（UIBackend_<backend>.dll）。
// searchPath 非空 → 显式路径拼接；否则交给系统搜索（exe 同目录）。
// 返回回调表 + DLL 句柄（失败 {nullptr, nullptr}）。
std::pair<UIBackendCallbacks*, void*> LoadBackend(
    const std::string& searchPath, const std::string& backend);

// 便捷引用（调用点书写更短）：Dyn::API().fnProcessEvents(inst)
inline Api& API() { return Get(); }

} // namespace Dyn
} // namespace UICornerstone

#endif // UICORNERSTONE_BINDING_DYNAMIC_API_H
