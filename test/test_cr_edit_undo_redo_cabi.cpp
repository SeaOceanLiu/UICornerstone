// =========================================================================
// CR20261226001：EditBox 系统一文本 Undo/Redo 独立 C ABI 测试
// JSON 布局 + 真实鼠标/文本事件通路；支持 auto=<秒> 任意位置。
// 覆盖：新 C ABI 全部函数、无效/只读句柄、回调一次、快照指纹、多视口
//       （owner/子视口焦点与 owner 实例操作子视口控件）。
// =========================================================================
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../include/UICornerstoneAPI.h"

extern "C" UIBackendCallbacks* GetUIBackendCallbacks(void);

typedef UIInstance (*UICreateInstanceFn)(const UIBackendCallbacks*, const UIInstanceConfig*);
typedef UIInstance (*UICreateViewportFn)(UIInstance, UIRect);
typedef void       (*UIDestroyInstanceFn)(UIInstance);
typedef void       (*UISetViewportFn)(UIInstance, float, float, float, float);
typedef void       (*UIProcessEventsFn)(UIInstance);
typedef void       (*UIUpdateFn)(UIInstance, double);
typedef void       (*UIClearFn)(UIInstance);
typedef void       (*UIRenderFn)(UIInstance);
typedef void       (*UIPresentFn)(UIInstance);
typedef int        (*UIIsQuitRequestedFn)(UIInstance);
typedef UIControlHandle (*UICreateEditBoxFn)(UIInstance, float, float, float, float, float, float);
typedef int        (*UILoadLayoutFn)(UIInstance, const char*);
typedef UIControlHandle (*UIFindControlFn)(UIInstance, const char*);
typedef void       (*UIPushUIEventFn)(UIInstance, const UIEvent*);
typedef int        (*UISetBoolFn)(UIInstance, UIControlHandle, const char*, int);
typedef int        (*UIGetBoolFn)(UIInstance, UIControlHandle, const char*, int*);
typedef int        (*UISetStringFn)(UIInstance, UIControlHandle, const char*, const char*);
typedef int        (*UIGetStringFn)(UIInstance, UIControlHandle, const char*, char*, int, int*);
typedef int        (*UISetCallbackFn)(UIInstance, UIControlHandle, const char*, UIEventCallback, void*);
typedef int        (*UIEditBoxSimpleFn)(UIInstance, UIControlHandle);
typedef int        (*UIEditBoxSetSelectionFn)(UIInstance, UIControlHandle, int, int);
typedef UIEditHistoryStateHandle (*UIEditBoxSaveStateFn)(UIInstance, UIControlHandle);
typedef int        (*UIEditBoxRestoreStateFn)(UIInstance, UIControlHandle, UIEditHistoryStateHandle);
typedef void       (*UIEditBoxDestroyStateFn)(UIEditHistoryStateHandle);
typedef int        (*UIGetFocusedEditInfoFn)(UIInstance, UIEditFocusInfo*);

static UICreateInstanceFn        uiCreateInstance = nullptr;
static UICreateViewportFn        uiCreateViewport = nullptr;
static UIDestroyInstanceFn       uiDestroyInstance = nullptr;
static UISetViewportFn           uiSetViewport = nullptr;
static UIProcessEventsFn         uiProcessEvents = nullptr;
static UIUpdateFn                uiUpdate = nullptr;
static UIClearFn                 uiClear = nullptr;
static UIRenderFn                uiRender = nullptr;
static UIPresentFn               uiPresent = nullptr;
static UIIsQuitRequestedFn       uiIsQuitRequested = nullptr;
static UICreateEditBoxFn         uiCreateEditBox = nullptr;
static UILoadLayoutFn            uiLoadLayout = nullptr;
static UIFindControlFn           uiFindControl = nullptr;
static UIPushUIEventFn           uiPushUIEvent = nullptr;
static UISetBoolFn               uiSetBool = nullptr;
static UIGetBoolFn               uiGetBool = nullptr;
static UISetStringFn             uiSetString = nullptr;
static UIGetStringFn             uiGetString = nullptr;
static UISetCallbackFn           uiSetCallback = nullptr;
static UIEditBoxSimpleFn         uiEditBoxCanUndo = nullptr;
static UIEditBoxSimpleFn         uiEditBoxCanRedo = nullptr;
static UIEditBoxSimpleFn         uiEditBoxUndo = nullptr;
static UIEditBoxSimpleFn         uiEditBoxRedo = nullptr;
static UIEditBoxSimpleFn         uiEditBoxClearUndoHistory = nullptr;
static UIEditBoxSimpleFn         uiEditBoxCopy = nullptr;
static UIEditBoxSimpleFn         uiEditBoxCut = nullptr;
static UIEditBoxSimpleFn         uiEditBoxPaste = nullptr;
static UIEditBoxSimpleFn         uiEditBoxDeleteSelectedText = nullptr;
static UIEditBoxSimpleFn         uiEditBoxSelectAll = nullptr;
static UIEditBoxSetSelectionFn   uiEditBoxSetSelection = nullptr;
static UIEditBoxSaveStateFn      uiEditBoxSaveHistoryState = nullptr;
static UIEditBoxRestoreStateFn   uiEditBoxRestoreHistoryState = nullptr;
static UIEditBoxDestroyStateFn   uiEditBoxDestroyHistoryState = nullptr;
static UIGetFocusedEditInfoFn    uiGetFocusedEditInfo = nullptr;

static HMODULE g_uiDll = nullptr;
static UIInstance g_inst = nullptr;
static int g_autoSec = 0;
static int g_pass = 0;
static int g_fail = 0;
static int g_textChangedCount = 0;

#define CHECK(cond, msg) do { \
    if (cond) { ++g_pass; printf("PASS: %s\n", msg); } \
    else { ++g_fail; printf("FAIL: %s\n", msg); } \
} while (0)

static void onTextChanged(void*, const UIEventData*, void*) { ++g_textChangedCount; }

static bool resolveAll(HMODULE dll) {
#define RESOLVE(name) *(void**)&ui##name = (void*)GetProcAddress(dll, "UICornerstone_" #name)
    RESOLVE(CreateInstance);
    RESOLVE(CreateViewport);
    RESOLVE(DestroyInstance);
    RESOLVE(SetViewport);
    RESOLVE(ProcessEvents);
    RESOLVE(Update);
    RESOLVE(Clear);
    RESOLVE(Render);
    RESOLVE(Present);
    RESOLVE(IsQuitRequested);
    RESOLVE(CreateEditBox);
    RESOLVE(LoadLayout);
    RESOLVE(FindControl);
    RESOLVE(PushUIEvent);
    RESOLVE(SetBool);
    RESOLVE(GetBool);
    RESOLVE(SetString);
    RESOLVE(GetString);
    RESOLVE(SetCallback);
    RESOLVE(EditBoxCanUndo);
    RESOLVE(EditBoxCanRedo);
    RESOLVE(EditBoxUndo);
    RESOLVE(EditBoxRedo);
    RESOLVE(EditBoxClearUndoHistory);
    RESOLVE(EditBoxCopy);
    RESOLVE(EditBoxCut);
    RESOLVE(EditBoxPaste);
    RESOLVE(EditBoxDeleteSelectedText);
    RESOLVE(EditBoxSelectAll);
    RESOLVE(EditBoxSetSelection);
    RESOLVE(EditBoxSaveHistoryState);
    RESOLVE(EditBoxRestoreHistoryState);
    RESOLVE(EditBoxDestroyHistoryState);
    RESOLVE(GetFocusedEditInfo);
#undef RESOLVE
    return uiCreateInstance && uiCreateViewport && uiDestroyInstance && uiSetViewport &&
           uiProcessEvents && uiUpdate && uiClear && uiRender && uiPresent &&
           uiIsQuitRequested && uiCreateEditBox && uiLoadLayout && uiFindControl &&
           uiPushUIEvent && uiSetBool && uiGetBool && uiSetString && uiGetString &&
           uiSetCallback && uiEditBoxCanUndo && uiEditBoxCanRedo && uiEditBoxUndo &&
           uiEditBoxRedo && uiEditBoxClearUndoHistory && uiEditBoxCopy && uiEditBoxCut &&
           uiEditBoxPaste && uiEditBoxDeleteSelectedText && uiEditBoxSelectAll &&
           uiEditBoxSetSelection && uiEditBoxSaveHistoryState && uiEditBoxRestoreHistoryState &&
           uiEditBoxDestroyHistoryState && uiGetFocusedEditInfo;
}

static void pumpInstance(UIInstance inst) {
    uiProcessEvents(inst);
    uiUpdate(inst, 1.0 / 60.0);
    uiClear(inst);
    uiRender(inst);
    uiPresent(inst);
}

static void pushMouseClick(UIInstance inst, float x, float y) {
    UIEvent move; std::memset(&move, 0, sizeof(move));
    move.type = UI_EVENT_MOUSE_MOVE;
    *reinterpret_cast<float*>(move.data) = x;
    *reinterpret_cast<float*>(move.data + 4) = y;
    uiPushUIEvent(inst, &move);
    pumpInstance(inst);
    UIEvent down; std::memset(&down, 0, sizeof(down));
    down.type = UI_EVENT_MOUSE_DOWN;
    *reinterpret_cast<float*>(down.data) = x;
    *reinterpret_cast<float*>(down.data + 4) = y;
    *reinterpret_cast<int*>(down.data + 8) = 1;
    uiPushUIEvent(inst, &down);
    pumpInstance(inst);
    UIEvent up = down;
    up.type = UI_EVENT_MOUSE_UP;
    uiPushUIEvent(inst, &up);
    pumpInstance(inst);
}

static void pushText(UIInstance inst, const char* text) {
    UIEvent ev; std::memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_TEXT_INPUT;
    std::strncpy(reinterpret_cast<char*>(ev.data), text, UI_TEXT_MAX);
    uiPushUIEvent(inst, &ev);
    pumpInstance(inst);
}

static std::string getText(UIInstance inst, UIControlHandle ctl) {
    char buf[512] = "";
    int len = 0;
    if (!uiGetString || !ctl) return "";
    if (uiGetString(inst, ctl, "text", buf, sizeof(buf), &len) != 1) return "";
    return std::string(buf);
}

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "auto=", 5) == 0) g_autoSec = std::atoi(argv[i] + 5);
        else printf("WARN: unknown argument ignored: %s\n", argv[i]);
    }

    printf("=== test_cr_edit_undo_redo_cabi ===\n");
    g_uiDll = LoadLibraryA("UICornerstone.dll");
    if (!g_uiDll) { printf("FAIL: LoadLibrary(UICornerstone.dll)\n"); return 1; }
    if (!resolveAll(g_uiDll)) {
        printf("FAIL: missing C ABI exports\n");
        FreeLibrary(g_uiDll);
        return 1;
    }
    UIBackendCallbacks* callbacks = GetUIBackendCallbacks();
    if (!callbacks) { printf("FAIL: GetUIBackendCallbacks\n"); FreeLibrary(g_uiDll); return 1; }

    UIInstanceConfig cfg = UI_INSTANCE_CONFIG_DEFAULT;
    cfg.windowTitle = "test_cr_edit_undo_redo_cabi";
    cfg.windowWidth = 620;
    cfg.windowHeight = 360;
    g_inst = uiCreateInstance(callbacks, &cfg);
    if (!g_inst) { printf("FAIL: CreateInstance\n"); FreeLibrary(g_uiDll); return 1; }
    uiSetViewport(g_inst, 0, 0, 620, 360);

    const char* layoutJson = R"json({
        "version": "1.0",
        "controls": [
            { "type": "edit-box", "id": "eb", "rect": { "x": 20, "y": 20, "w": 260, "h": 30 }, "text": "" },
            { "type": "text-area", "id": "ta", "rect": { "x": 20, "y": 70, "w": 260, "h": 90 }, "text": "" },
            { "type": "code-editor", "id": "ce", "rect": { "x": 20, "y": 180, "w": 260, "h": 120 }, "text": "" },
            { "type": "edit-box", "id": "ebRo", "rect": { "x": 320, "y": 20, "w": 260, "h": 30 },
              "text": "locked", "read-only": true },
            { "type": "edit-box", "id": "ebOwner", "rect": { "x": 320, "y": 120, "w": 260, "h": 30 }, "text": "" },
            { "type": "numeric-up-down", "id": "nudRo", "rect": { "x": 320, "y": 160, "w": 160, "h": 30 },
              "read-only": true, "value": 5 },
            { "type": "combo-box", "id": "comboRo", "rect": { "x": 320, "y": 200, "w": 160, "h": 30 },
              "items": [ { "label": "A", "value": "a" }, { "label": "B", "value": "b" } ] },
            { "type": "button", "id": "btnDummy", "rect": { "x": 320, "y": 70, "w": 120, "h": 30 }, "caption": "Dummy" }
        ]
    })json";
    if (!uiLoadLayout(g_inst, layoutJson)) {
        printf("FAIL: LoadLayout\n");
        uiDestroyInstance(g_inst); FreeLibrary(g_uiDll); return 1;
    }
    pumpInstance(g_inst);
    pumpInstance(g_inst);
    UIControlHandle eb = uiFindControl(g_inst, "eb");
    UIControlHandle ta = uiFindControl(g_inst, "ta");
    UIControlHandle ce = uiFindControl(g_inst, "ce");
    UIControlHandle ebRo = uiFindControl(g_inst, "ebRo");
    UIControlHandle ebOwner = uiFindControl(g_inst, "ebOwner");
    UIControlHandle nudRo = uiFindControl(g_inst, "nudRo");
    UIControlHandle comboRo = uiFindControl(g_inst, "comboRo");
    CHECK(eb && ta && ce && ebRo && ebOwner && nudRo && comboRo, "layout loaded and controls found");
    UIControlHandle btnDummy = uiFindControl(g_inst, "btnDummy");
    CHECK(btnDummy != nullptr, "non-EditBox button handle found");
    {
        CHECK(uiEditBoxCanUndo(g_inst, btnDummy) == 0 && uiEditBoxCanRedo(g_inst, btnDummy) == 0 &&
              uiEditBoxUndo(g_inst, btnDummy) == 0 && uiEditBoxRedo(g_inst, btnDummy) == 0 &&
              uiEditBoxClearUndoHistory(g_inst, btnDummy) == 0 &&
              uiEditBoxSaveHistoryState(g_inst, btnDummy) == nullptr &&
              uiEditBoxRestoreHistoryState(g_inst, btnDummy, nullptr) == 0 &&
              uiEditBoxCut(g_inst, btnDummy) == 0 && uiEditBoxPaste(g_inst, btnDummy) == 0 &&
              uiEditBoxDeleteSelectedText(g_inst, btnDummy) == 0,
              "non-EditBox handle returns 0/NULL without assert");
        // Cross-instance / unrelated handles: Debug no assert, returns 0/NULL
        UIInstanceConfig cfg2 = UI_INSTANCE_CONFIG_DEFAULT;
        cfg2.windowTitle = "cr26001_other_instance";
        cfg2.windowWidth = 300;
        cfg2.windowHeight = 200;
        UIInstance inst2 = uiCreateInstance(callbacks, &cfg2);
        CHECK(inst2 != nullptr, "second UIInstance created for cross-instance checks");
        if (inst2) {
            uiSetViewport(inst2, 0, 0, 300, 200);
            UIControlHandle otherEb = uiCreateEditBox(inst2, 10.0f, 10.0f, 120.0f, 26.0f, 1.0f, 1.0f);
            CHECK(otherEb != nullptr, "other instance EditBox created");
            CHECK(uiEditBoxCanUndo(inst2, eb) == 0 && uiEditBoxUndo(inst2, eb) == 0 &&
                  uiEditBoxSaveHistoryState(inst2, eb) == nullptr &&
                  uiEditBoxCut(inst2, eb) == 0 && uiEditBoxPaste(inst2, eb) == 0 &&
                  uiEditBoxDeleteSelectedText(inst2, eb) == 0,
                  "unrelated instance handle rejected without assert");
            CHECK(uiEditBoxCanUndo(g_inst, otherEb) == 0 && uiEditBoxUndo(g_inst, otherEb) == 0 &&
                  uiEditBoxSaveHistoryState(g_inst, otherEb) == nullptr &&
                  uiEditBoxCut(g_inst, otherEb) == 0 && uiEditBoxPaste(g_inst, otherEb) == 0 &&
                  uiEditBoxDeleteSelectedText(g_inst, otherEb) == 0,
                  "owner instance rejects other instance control handle without assert");
            uiDestroyInstance(inst2);
        }
    }

    // ---- 空/无效参数安全 ----
    {
        UIEditFocusInfo fi;
        std::memset(&fi, 0xFF, sizeof(fi));
        CHECK(uiGetFocusedEditInfo(g_inst, &fi) == 0 && fi.control == nullptr,
              "GetFocusedEditInfo no focus returns 0 and zeroes out");
        CHECK(uiEditBoxCanUndo(g_inst, nullptr) == 0 && uiEditBoxCanRedo(g_inst, nullptr) == 0 &&
              uiEditBoxUndo(g_inst, nullptr) == 0 && uiEditBoxRedo(g_inst, nullptr) == 0 &&
              uiEditBoxClearUndoHistory(g_inst, nullptr) == 0 &&
              uiEditBoxSaveHistoryState(g_inst, nullptr) == nullptr &&
              uiEditBoxRestoreHistoryState(g_inst, nullptr, nullptr) == 0 &&
              uiEditBoxCut(g_inst, nullptr) == 0 && uiEditBoxPaste(g_inst, nullptr) == 0 &&
              uiEditBoxDeleteSelectedText(g_inst, nullptr) == 0 &&
              uiGetFocusedEditInfo(g_inst, nullptr) == 0 &&
              uiGetFocusedEditInfo(nullptr, &fi) == 0,
              "new EditBox C ABI APIs reject null handles/instances without assert");
        uiEditBoxDestroyHistoryState(nullptr);
        CHECK(true, "DestroyHistoryState(nullptr) safe");
    }

    // ---- 多视口：owner 查询子视口焦点控件；owner 实例操作子视口控件 ----
    {
        UIInstance vp = uiCreateViewport(g_inst, UIRect{ 0, 0, 300, 200 });
        CHECK(vp != nullptr, "create child viewport");
        UIControlHandle childEb = uiCreateEditBox(vp, 10.0f, 10.0f, 160.0f, 26.0f, 1.0f, 1.0f);
        CHECK(childEb != nullptr, "create EditBox in child viewport");
        pushMouseClick(vp, 30.0f, 20.0f);
        pushText(vp, "v");
        CHECK(getText(vp, childEb) == "v", "child viewport EditBox receives typing");
        UIEditFocusInfo vpFi;
        std::memset(&vpFi, 0, sizeof(vpFi));
        CHECK(uiGetFocusedEditInfo(g_inst, &vpFi) == 1 && vpFi.control == childEb &&
              vpFi.instance == vp && vpFi.editable == 1 && vpFi.canUndo == 1,
              "owner GetFocusedEditInfo resolves active viewport focus + actual instance");
        CHECK(uiEditBoxCanUndo(g_inst, childEb) == 1 &&
              uiEditBoxUndo(g_inst, childEb) == 1 && getText(vp, childEb).empty(),
              "owner instance EditBoxUndo operates on child viewport control");
        CHECK(uiEditBoxRedo(g_inst, childEb) == 1 && getText(vp, childEb) == "v",
              "owner instance EditBoxRedo operates on child viewport control");
        // owner 自身焦点优先于 activeViewport（点击 owner 区域外，不落入子视口）
        pushMouseClick(g_inst, 340.0f, 130.0f);
        UIEditFocusInfo ownerFi;
        std::memset(&ownerFi, 0, sizeof(ownerFi));
        CHECK(uiGetFocusedEditInfo(g_inst, &ownerFi) == 1 && ownerFi.control == ebOwner &&
              ownerFi.instance == g_inst,
              "owner focused control takes priority over active viewport focus");
        uiDestroyInstance(vp);
    }

    // ---- EditBox：合并键入/undo/redo/回调一次/快照/指纹 ----
    pushMouseClick(g_inst, 60.0f, 30.0f);   // focus eb
    g_textChangedCount = 0;
    uiSetCallback(g_inst, eb, "text-changed", onTextChanged, nullptr);
    pushText(g_inst, "a");
    pushText(g_inst, "b");
    CHECK(getText(g_inst, eb) == "ab", "EditBox merged typing text=ab");
    CHECK(g_textChangedCount == 2, "typing each step fires text-changed once");
    CHECK(uiEditBoxCanUndo(g_inst, eb) == 1 && uiEditBoxCanRedo(g_inst, eb) == 0,
          "CanUndo=1 CanRedo=0 after typing");
    UIEditFocusInfo ebFi;
    std::memset(&ebFi, 0, sizeof(ebFi));
    CHECK(uiGetFocusedEditInfo(g_inst, &ebFi) == 1 && ebFi.control == eb &&
          ebFi.instance == g_inst && ebFi.editable == 1 && ebFi.canUndo == 1 && ebFi.canRedo == 0,
          "GetFocusedEditInfo EditBox editable/canUndo/canRedo");

    int cbBefore = g_textChangedCount;
    CHECK(uiEditBoxUndo(g_inst, eb) == 1 && getText(g_inst, eb).empty(),
          "EditBoxUndo reverts merged typing as one step");
    CHECK(g_textChangedCount == cbBefore + 1, "undo fires text-changed exactly once");
    CHECK(uiEditBoxCanUndo(g_inst, eb) == 0 && uiEditBoxCanRedo(g_inst, eb) == 1,
          "after undo CanUndo=0 CanRedo=1");
    cbBefore = g_textChangedCount;
    CHECK(uiEditBoxRedo(g_inst, eb) == 1 && getText(g_inst, eb) == "ab",
          "EditBoxRedo reapplies merged typing");
    CHECK(g_textChangedCount == cbBefore + 1, "redo fires text-changed exactly once");

    UIEditHistoryStateHandle st = uiEditBoxSaveHistoryState(g_inst, eb);
    CHECK(st != nullptr, "SaveHistoryState returns non-null handle");
    CHECK(uiEditBoxClearUndoHistory(g_inst, eb) == 1 &&
          uiEditBoxCanUndo(g_inst, eb) == 0 && uiEditBoxCanRedo(g_inst, eb) == 0,
          "ClearUndoHistory clears both stacks");
    CHECK(uiEditBoxRestoreHistoryState(g_inst, eb, st) == 1 && uiEditBoxCanUndo(g_inst, eb) == 1,
          "RestoreHistoryState restores undo stack for matching text");

    UIEditHistoryStateHandle st2 = uiEditBoxSaveHistoryState(g_inst, eb);
    cbBefore = g_textChangedCount;
    CHECK(uiSetString(g_inst, eb, "text", "changed") == 1, "SetString text changed");
    CHECK(getText(g_inst, eb) == "changed" && uiEditBoxCanUndo(g_inst, eb) == 0 &&
          uiEditBoxCanRedo(g_inst, eb) == 0,
          "setText clears history and does not push undo step");
    CHECK(g_textChangedCount == cbBefore, "setText does not fire text-changed");
    CHECK(uiEditBoxRestoreHistoryState(g_inst, eb, st2) == 0 && getText(g_inst, eb) == "changed",
          "RestoreHistoryState rejects fingerprint mismatch without changing text");
    uiEditBoxDestroyHistoryState(st);
    uiEditBoxDestroyHistoryState(st2);

    // ---- 只读边界：只读控件拒绝编辑/undo/剪贴板，仍可查询/选区 ----
    {
        uiSetBool(g_inst, ebRo, "read-only", 1);
        pushMouseClick(g_inst, 360.0f, 30.0f);   // focus ebRo
        UIEditFocusInfo roFi;
        std::memset(&roFi, 0, sizeof(roFi));
        CHECK(uiGetFocusedEditInfo(g_inst, &roFi) == 1 && roFi.control == ebRo &&
              roFi.instance == g_inst && roFi.editable == 0,
              "readonly focused EditBox keeps control but editable=0");
        CHECK(uiEditBoxCanUndo(g_inst, ebRo) == 0 && uiEditBoxCanRedo(g_inst, ebRo) == 0 &&
              uiEditBoxUndo(g_inst, ebRo) == 0 && uiEditBoxRedo(g_inst, ebRo) == 0,
              "readonly EditBox refuses undo/redo");
        bool roSafe = uiEditBoxCut(g_inst, ebRo) == 0 && uiEditBoxPaste(g_inst, ebRo) == 0 &&
                      uiEditBoxDeleteSelectedText(g_inst, ebRo) == 0 &&
                      getText(g_inst, ebRo) == "locked";
        CHECK(roSafe, "readonly EditBox Cut/Paste/DeleteSelectedText return 0 without side effects");
        CHECK(uiEditBoxSelectAll(g_inst, ebRo) == 1 &&
              uiEditBoxCut(g_inst, ebRo) == 0 && getText(g_inst, ebRo) == "locked",
              "readonly Cut with selection returns 0 and keeps text");
        pushText(g_inst, "q");
        CHECK(getText(g_inst, ebRo) == "locked", "readonly TextInput ignored");

        // 只读 NumericUpDown / 非可编辑 ComboBox：C ABI Cut/Paste/DeleteSelectedText 返回 0
        CHECK(uiEditBoxCut(g_inst, nudRo) == 0 && uiEditBoxPaste(g_inst, nudRo) == 0 &&
              uiEditBoxDeleteSelectedText(g_inst, nudRo) == 0 &&
              uiEditBoxCanUndo(g_inst, nudRo) == 0,
              "readonly NumericUpDown refuses C ABI edit/undo");
        CHECK(uiEditBoxCut(g_inst, comboRo) == 0 && uiEditBoxPaste(g_inst, comboRo) == 0 &&
              uiEditBoxDeleteSelectedText(g_inst, comboRo) == 0 &&
              uiEditBoxCanUndo(g_inst, comboRo) == 0,
              "non-editable ComboBox refuses C ABI edit/undo");

        // 可编辑 eb 切只读：历史保留但不可用；切回可编辑后恢复可用
        pushMouseClick(g_inst, 60.0f, 30.0f);   // focus eb
        uiEditBoxSetSelection(g_inst, eb, 7, 7);
        pushText(g_inst, "z");
        CHECK(getText(g_inst, eb) == "changedz" && uiEditBoxCanUndo(g_inst, eb) == 1,
              "EditBox typing after setText creates new history");
        CHECK(uiSetBool(g_inst, eb, "read-only", 1) == 1, "SetBool read-only true");
        CHECK(uiEditBoxCanUndo(g_inst, eb) == 0 && uiEditBoxUndo(g_inst, eb) == 0 &&
              uiEditBoxRedo(g_inst, eb) == 0 && getText(g_inst, eb) == "changedz",
              "readonly hides retained history and refuses undo");
        CHECK(uiSetBool(g_inst, eb, "read-only", 0) == 1, "SetBool read-only false");
        CHECK(uiEditBoxCanUndo(g_inst, eb) == 1 && uiEditBoxUndo(g_inst, eb) == 1 &&
              getText(g_inst, eb) == "changed",
              "editable again restores retained history and undo works");
    }

    // ---- TextArea / CodeEditor 新增 API 走统一历史 ----
    pushMouseClick(g_inst, 60.0f, 90.0f);   // focus ta
    pushText(g_inst, "x");
    CHECK(getText(g_inst, ta) == "x" && uiEditBoxCanUndo(g_inst, ta) == 1,
          "TextArea typing pushes unified history");
    {
        UIEditFocusInfo fiTa{};
        CHECK(uiGetFocusedEditInfo(g_inst, &fiTa) == 1 && fiTa.control == ta &&
              fiTa.editable == 1 && fiTa.canUndo == 1,
              "GetFocusedEditInfo TextArea editable/canUndo");
    }
    CHECK(uiEditBoxUndo(g_inst, ta) == 1 && getText(g_inst, ta).empty() &&
          uiEditBoxRedo(g_inst, ta) == 1 && getText(g_inst, ta) == "x",
          "TextArea undo/redo via C ABI");

    pushMouseClick(g_inst, 60.0f, 220.0f);  // focus ce
    pushText(g_inst, "y");
    CHECK(getText(g_inst, ce) == "y" && uiEditBoxCanUndo(g_inst, ce) == 1,
          "CodeEditor typing pushes unified history");
    {
        UIEditFocusInfo fiCe{};
        CHECK(uiGetFocusedEditInfo(g_inst, &fiCe) == 1 && fiCe.control == ce &&
              fiCe.editable == 1 && fiCe.canUndo == 1,
              "GetFocusedEditInfo CodeEditor editable/canUndo");
    }
    CHECK(uiEditBoxUndo(g_inst, ce) == 1 && getText(g_inst, ce).empty() &&
          uiEditBoxRedo(g_inst, ce) == 1 && getText(g_inst, ce) == "y",
          "CodeEditor undo/redo via C ABI");

    // ---- T9/T12：禁用/隐藏焦点语义、Cut/Paste/Delete 不写剪贴板、Clear 只读合法 =1 ----
    {
        pushMouseClick(g_inst, 60.0f, 30.0f);   // focus eb
        uiSetString(g_inst, eb, "text", "state");
        uiEditBoxClearUndoHistory(g_inst, eb);
        pushText(g_inst, "k");
        CHECK(getText(g_inst, eb) == "statek", "prepare state before disabled/hidden checks");
        CHECK(uiSetBool(g_inst, eb, "enabled", 0) == 1, "disable eb");
        {
            UIEditFocusInfo fiDis{};
            CHECK(uiGetFocusedEditInfo(g_inst, &fiDis) == 1 && fiDis.control == eb && fiDis.editable == 0,
                  "disabled focused EditBox returned with editable=0");
        }
        CHECK(uiEditBoxUndo(g_inst, eb) == 0 && uiEditBoxCanUndo(g_inst, eb) == 0 &&
              uiEditBoxCut(g_inst, eb) == 0 && uiEditBoxPaste(g_inst, eb) == 0 &&
              uiEditBoxDeleteSelectedText(g_inst, eb) == 0 && getText(g_inst, eb) == "statek",
              "disabled EditBox refuses C ABI edit/undo");
        CHECK(uiEditBoxClearUndoHistory(g_inst, eb) == 1, "ClearUndoHistory valid disabled returns 1");
        uiSetBool(g_inst, eb, "enabled", 1);
        CHECK(uiSetBool(g_inst, eb, "visible", 0) == 1, "hide eb");
        {
            UIEditFocusInfo fiHid{};
            CHECK(uiGetFocusedEditInfo(g_inst, &fiHid) == 1 && fiHid.control == eb && fiHid.editable == 0,
                  "hidden focused EditBox returned with editable=0");
        }
        CHECK(uiEditBoxUndo(g_inst, eb) == 0 && uiEditBoxCut(g_inst, eb) == 0 &&
              uiEditBoxPaste(g_inst, eb) == 0 && uiEditBoxDeleteSelectedText(g_inst, eb) == 0,
              "hidden EditBox refuses C ABI edit/undo");
        uiSetBool(g_inst, eb, "visible", 1);
    }
    printf("== test_cr_edit_undo_redo_cabi: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);

    ULONGLONG autoT0 = GetTickCount64();
    while (!uiIsQuitRequested(g_inst)) {
        if (g_autoSec > 0 && (GetTickCount64() - autoT0) >= (ULONGLONG)g_autoSec * 1000) {
            UIEvent ue; std::memset(&ue, 0, sizeof(ue));
            ue.type = UI_EVENT_WINDOW_CLOSE;
            uiPushUIEvent(g_inst, &ue);
        }
        uiProcessEvents(g_inst);
        uiUpdate(g_inst, 1.0 / 60.0);
        uiClear(g_inst);
        uiRender(g_inst);
        uiPresent(g_inst);
    }

    uiDestroyInstance(g_inst);
    g_inst = nullptr;
    FreeLibrary(g_uiDll);
    g_uiDll = nullptr;
    return g_fail ? 1 : 0;
}
