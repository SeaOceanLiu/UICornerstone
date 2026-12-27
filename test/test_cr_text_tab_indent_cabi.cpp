// =========================================================================
// CR20261226002：TextArea/CodeEditor Tab/Shift+Tab 空格制表位缩进独立 C ABI 测试
// JSON 布局（含显式 tab-indent/tab-width）+ 主题显式优先级 + 真实键盘事件通路。
// 支持 auto=<秒> 任意位置；未知参数 WARN 忽略。
// =========================================================================
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../../include/UICornerstoneAPI.h"

extern "C" UIBackendCallbacks* GetUIBackendCallbacks(void);

typedef UIInstance (*UICreateInstanceFn)(const UIBackendCallbacks*, const UIInstanceConfig*);
typedef void       (*UIDestroyInstanceFn)(UIInstance);
typedef void       (*UISetViewportFn)(UIInstance, float, float, float, float);
typedef void       (*UIProcessEventsFn)(UIInstance);
typedef void       (*UIUpdateFn)(UIInstance, double);
typedef void       (*UIClearFn)(UIInstance);
typedef void       (*UIRenderFn)(UIInstance);
typedef void       (*UIPresentFn)(UIInstance);
typedef int        (*UIIsQuitRequestedFn)(UIInstance);
typedef int        (*UILoadLayoutFn)(UIInstance, const char*);
typedef UIControlHandle (*UIFindControlFn)(UIInstance, const char*);
typedef void       (*UIPushUIEventFn)(UIInstance, const UIEvent*);
typedef int        (*UISetBoolFn)(UIInstance, UIControlHandle, const char*, int);
typedef int        (*UIGetBoolFn)(UIInstance, UIControlHandle, const char*, int*);
typedef int        (*UISetIntFn)(UIInstance, UIControlHandle, const char*, int);
typedef int        (*UIGetIntFn)(UIInstance, UIControlHandle, const char*, int*);
typedef int        (*UISetStringFn)(UIInstance, UIControlHandle, const char*, const char*);
typedef int        (*UIGetStringFn)(UIInstance, UIControlHandle, const char*, char*, int, int*);
typedef int        (*UIApplyThemeFn)(UIInstance, const char*);
typedef int        (*UIEditBoxSimpleFn)(UIInstance, UIControlHandle);
typedef int        (*UIEditBoxSetSelectionFn)(UIInstance, UIControlHandle, int, int);
typedef int        (*UIEditBoxGetCursorPositionFn)(UIInstance, UIControlHandle);
typedef int        (*UIEditBoxHasSelectionFn)(UIInstance, UIControlHandle);
typedef int        (*UIGetFocusedEditInfoFn)(UIInstance, UIEditFocusInfo*);

static UICreateInstanceFn    uiCreateInstance = nullptr;
static UIDestroyInstanceFn   uiDestroyInstance = nullptr;
static UISetViewportFn       uiSetViewport = nullptr;
static UIProcessEventsFn     uiProcessEvents = nullptr;
static UIUpdateFn            uiUpdate = nullptr;
static UIClearFn             uiClear = nullptr;
static UIRenderFn            uiRender = nullptr;
static UIPresentFn           uiPresent = nullptr;
static UIIsQuitRequestedFn   uiIsQuitRequested = nullptr;
static UILoadLayoutFn        uiLoadLayout = nullptr;
static UIFindControlFn       uiFindControl = nullptr;
static UIPushUIEventFn       uiPushUIEvent = nullptr;
static UISetBoolFn           uiSetBool = nullptr;
static UIGetBoolFn           uiGetBool = nullptr;
static UISetIntFn            uiSetInt = nullptr;
static UIGetIntFn            uiGetInt = nullptr;
static UISetStringFn         uiSetString = nullptr;
static UIGetStringFn         uiGetString = nullptr;
static UIApplyThemeFn        uiApplyTheme = nullptr;
static UIEditBoxSimpleFn     uiEditBoxCanUndo = nullptr;
static UIEditBoxSimpleFn     uiEditBoxUndo = nullptr;
static UIEditBoxSimpleFn     uiEditBoxRedo = nullptr;
static UIEditBoxSimpleFn     uiEditBoxClearUndoHistory = nullptr;
static UIEditBoxSetSelectionFn uiEditBoxSetSelection = nullptr;
static UIEditBoxGetCursorPositionFn uiEditBoxGetCursorPosition = nullptr;
static UIEditBoxHasSelectionFn uiEditBoxHasSelection = nullptr;
static UIGetFocusedEditInfoFn uiGetFocusedEditInfo = nullptr;

static HMODULE g_uiDll = nullptr;
static UIInstance g_inst = nullptr;
static int g_autoSec = 0;
static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg) do { \
    if (cond) { ++g_pass; printf("PASS: %s\n", msg); } \
    else { ++g_fail; printf("FAIL: %s\n", msg); } \
} while (0)

static bool resolveAll(HMODULE dll) {
#define RESOLVE(name) *(void**)&ui##name = (void*)GetProcAddress(dll, "UICornerstone_" #name)
    RESOLVE(CreateInstance);
    RESOLVE(DestroyInstance);
    RESOLVE(SetViewport);
    RESOLVE(ProcessEvents);
    RESOLVE(Update);
    RESOLVE(Clear);
    RESOLVE(Render);
    RESOLVE(Present);
    RESOLVE(IsQuitRequested);
    RESOLVE(LoadLayout);
    RESOLVE(FindControl);
    RESOLVE(PushUIEvent);
    RESOLVE(SetBool);
    RESOLVE(GetBool);
    RESOLVE(SetInt);
    RESOLVE(GetInt);
    RESOLVE(SetString);
    RESOLVE(GetString);
    RESOLVE(ApplyTheme);
    RESOLVE(EditBoxCanUndo);
    RESOLVE(EditBoxUndo);
    RESOLVE(EditBoxRedo);
    RESOLVE(EditBoxClearUndoHistory);
    RESOLVE(EditBoxSetSelection);
    RESOLVE(EditBoxGetCursorPosition);
    RESOLVE(EditBoxHasSelection);
    RESOLVE(GetFocusedEditInfo);
#undef RESOLVE
    return uiCreateInstance && uiDestroyInstance && uiSetViewport && uiProcessEvents &&
           uiUpdate && uiClear && uiRender && uiPresent && uiIsQuitRequested &&
           uiLoadLayout && uiFindControl && uiPushUIEvent && uiSetBool && uiGetBool &&
           uiSetInt && uiGetInt && uiSetString && uiGetString && uiApplyTheme &&
           uiEditBoxCanUndo && uiEditBoxUndo && uiEditBoxRedo &&
           uiEditBoxClearUndoHistory && uiEditBoxSetSelection &&
           uiEditBoxGetCursorPosition && uiEditBoxHasSelection && uiGetFocusedEditInfo;
}

static void pumpInstance(UIInstance inst) {
    uiProcessEvents(inst);
    uiUpdate(inst, 1.0 / 60.0);
    uiClear(inst);
    uiRender(inst);
    uiPresent(inst);
}

static void pushMouseClick(float x, float y) {
    UIEvent move; std::memset(&move, 0, sizeof(move));
    move.type = UI_EVENT_MOUSE_MOVE;
    *reinterpret_cast<float*>(move.data) = x;
    *reinterpret_cast<float*>(move.data + 4) = y;
    uiPushUIEvent(g_inst, &move);
    pumpInstance(g_inst);
    UIEvent down; std::memset(&down, 0, sizeof(down));
    down.type = UI_EVENT_MOUSE_DOWN;
    *reinterpret_cast<float*>(down.data) = x;
    *reinterpret_cast<float*>(down.data + 4) = y;
    *reinterpret_cast<int*>(down.data + 8) = 1;
    uiPushUIEvent(g_inst, &down);
    pumpInstance(g_inst);
    UIEvent up = down;
    up.type = UI_EVENT_MOUSE_UP;
    uiPushUIEvent(g_inst, &up);
    pumpInstance(g_inst);
}

static void pushText(const char* text) {
    UIEvent ev; std::memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_TEXT_INPUT;
    std::strncpy(reinterpret_cast<char*>(ev.data), text, UI_TEXT_MAX);
    uiPushUIEvent(g_inst, &ev);
    pumpInstance(g_inst);
}

// mod: 0=none, 1=LShift, 3=Shift, 0x40=LCtrl
static void pushKey(int code, int mod) {
    UIEvent down; std::memset(&down, 0, sizeof(down));
    down.type = UI_EVENT_KEY_DOWN;
    UI_EVENT_KEY_CODE(&down) = code;
    UI_EVENT_KEY_MOD(&down) = static_cast<uint16_t>(mod);
    uiPushUIEvent(g_inst, &down);
    pumpInstance(g_inst);
    UIEvent up = down;
    up.type = UI_EVENT_KEY_UP;
    uiPushUIEvent(g_inst, &up);
    pumpInstance(g_inst);
}

static std::string getText(UIControlHandle ctl) {
    char buf[512] = "";
    int len = 0;
    if (!uiGetString || !ctl) return "";
    if (uiGetString(g_inst, ctl, "text", buf, sizeof(buf), &len) != 1) return "";
    return std::string(buf);
}

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "auto=", 5) == 0) g_autoSec = std::atoi(argv[i] + 5);
        else printf("WARN: unknown argument ignored: %s\n", argv[i]);
    }

    printf("=== test_cr_text_tab_indent_cabi ===\n");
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
    cfg.windowTitle = "test_cr_text_tab_indent_cabi";
    cfg.windowWidth = 680;
    cfg.windowHeight = 360;
    g_inst = uiCreateInstance(callbacks, &cfg);
    if (!g_inst) { printf("FAIL: CreateInstance\n"); FreeLibrary(g_uiDll); return 1; }
    uiSetViewport(g_inst, 0, 0, 680, 360);

    const char* layoutJson = R"json({
        "version": "1.0",
        "controls": [
            { "type": "text-area", "id": "ta", "rect": { "x": 20, "y": 20, "w": 300, "h": 120 },
              "text": "", "tab-indent": true, "tab-width": 2 },
            { "type": "text-area", "id": "ta2", "rect": { "x": 340, "y": 20, "w": 300, "h": 120 },
              "text": "" },
            { "type": "text-area", "id": "taInvalid", "rect": { "x": 340, "y": 150, "w": 220, "h": 30 },
              "text": "", "tab-width": 2.0, "tab-indent": true },
            { "type": "code-editor", "id": "ce", "rect": { "x": 20, "y": 170, "w": 300, "h": 150 },
              "text": "" }
        ]
    })json";
    if (!uiLoadLayout(g_inst, layoutJson)) {
        printf("FAIL: LoadLayout\n");
        uiDestroyInstance(g_inst); FreeLibrary(g_uiDll); return 1;
    }
    pumpInstance(g_inst);
    pumpInstance(g_inst);
    UIControlHandle ta = uiFindControl(g_inst, "ta");
    UIControlHandle ta2 = uiFindControl(g_inst, "ta2");
    UIControlHandle ce = uiFindControl(g_inst, "ce");
    UIControlHandle taInvalid = uiFindControl(g_inst, "taInvalid");
    CHECK(ta && ta2 && ce && taInvalid, "layout loaded and controls found");

    // ---- 默认/显式属性与非法值 ----
    {
        int b = -1, w = -1;
        CHECK(uiGetBool(g_inst, ta, "tab-indent", &b) == 1 && b == 1 &&
              uiGetInt(g_inst, ta, "tab-width", &w) == 1 && w == 2,
              "TextArea explicit layout tab-indent=true tab-width=2");
        CHECK(uiGetBool(g_inst, ta2, "tab-indent", &b) == 1 && b == 0 &&
              uiGetInt(g_inst, ta2, "tab-width", &w) == 1 && w == 4,
              "TextArea defaults tab-indent=false tab-width=4");
        CHECK(uiGetBool(g_inst, ce, "tab-indent", &b) == 1 && b == 1 &&
              uiGetInt(g_inst, ce, "tab-width", &w) == 1 && w == 4,
              "CodeEditor defaults tab-indent=true tab-width=4");
        CHECK(uiGetInt(g_inst, taInvalid, "tab-width", &w) == 1 && w == 4,
              "layout float tab-width 2.0 skipped keeps default 4");
        CHECK(uiSetInt(g_inst, ta2, "tab-width", 0) == 0 &&
              uiSetInt(g_inst, ta2, "tab-width", 17) == 0 &&
              uiSetInt(g_inst, ta2, "tab-width", -1) == 0 &&
              uiGetInt(g_inst, ta2, "tab-width", &w) == 1 && w == 4,
              "SetInt invalid tab-width rejected keeps old value");
        CHECK(uiSetBool(g_inst, ta2, "tab-indent", 1) == 1 &&
              uiGetBool(g_inst, ta2, "tab-indent", &b) == 1 && b == 1,
              "C ABI SetBool tab-indent");
        CHECK(uiSetInt(g_inst, ta2, "tab-width", 3) == 1 &&
              uiGetInt(g_inst, ta2, "tab-width", &w) == 1 && w == 3,
              "C ABI SetInt tab-width valid");
    }

    // ---- 主题显式优先级：JSON 显式 / C ABI 显式保持；无显式接受主题 ----
    {
        const char* theme = R"json({"styles":[
            {"selector":"text-area","declarations":{"tab-indent":"1","tab-width":8}},
            {"selector":"code-editor","declarations":{"tab-indent":"false","tab-width":6}}
        ]})json";
        CHECK(uiApplyTheme(g_inst, theme) == 1, "ApplyTheme tab declarations");
        int b = -1, w = -1;
        CHECK(uiGetBool(g_inst, ta, "tab-indent", &b) == 1 && b == 1 &&
              uiGetInt(g_inst, ta, "tab-width", &w) == 1 && w == 2,
              "Layout explicit tab-indent/tab-width survive theme");
        CHECK(uiGetBool(g_inst, ta2, "tab-indent", &b) == 1 && b == 1 &&
              uiGetInt(g_inst, ta2, "tab-width", &w) == 1 && w == 3,
              "C ABI explicit tab-indent/tab-width survive theme");
        CHECK(uiGetBool(g_inst, ce, "tab-indent", &b) == 1 && b == 0 &&
              uiGetInt(g_inst, ce, "tab-width", &w) == 1 && w == 6,
              "CodeEditor without explicit accepts theme tab-indent=false/tab-width=6");
        CHECK(uiGetInt(g_inst, taInvalid, "tab-width", &w) == 1 && w == 8,
              "layout float tab-width 2.0 not explicit; theme tab-width 8 applies");
        CHECK(uiSetBool(g_inst, ce, "tab-indent", 1) == 1, "SetBool CodeEditor tab-indent explicit");
        CHECK(uiApplyTheme(g_inst, theme) == 1, "ApplyTheme re-apply");
        CHECK(uiGetBool(g_inst, ce, "tab-indent", &b) == 1 && b == 1 &&
              uiGetInt(g_inst, ce, "tab-width", &w) == 1 && w == 6,
              "Explicit C ABI CodeEditor tab-indent survives theme re-apply");
        CHECK(uiSetInt(g_inst, ce, "tab-width", 4) == 1 &&
              uiGetInt(g_inst, ce, "tab-width", &w) == 1 && w == 4,
              "SetInt CodeEditor tab-width=4 explicit before Tab tests");
    }

    // ---- TextArea Tab/Shift+Tab（tab-width=2） ----
    pushMouseClick(60.0f, 60.0f);   // focus ta
    pushText("ab");
    CHECK(getText(ta) == "ab", "TextArea typing before Tab");
    pushKey(9, 0);                  // Tab
    CHECK(getText(ta) == "ab  ", "TextArea Tab fills spaces to next tab stop (col 2->4)");
    CHECK(uiEditBoxCanUndo(g_inst, ta) == 1 &&
          uiEditBoxUndo(g_inst, ta) == 1 && getText(ta) == "ab",
          "TextArea Tab is single undo step");
    CHECK(uiEditBoxRedo(g_inst, ta) == 1 && getText(ta) == "ab  ",
          "TextArea Tab redo restores indentation");

    // 多行 Tab：选区覆盖每行按前导空白末尾补空格
    uiSetString(g_inst, ta, "text", "a\nb");
    uiEditBoxSetSelection(g_inst, ta, 0, 3);
    pushMouseClick(60.0f, 60.0f);
    uiEditBoxSetSelection(g_inst, ta, 0, 3);
    pushKey(9, 0);
    CHECK(getText(ta) == "  a\n  b", "TextArea multi-line Tab with tab-width=2");
    CHECK(uiEditBoxUndo(g_inst, ta) == 1 && getText(ta) == "a\nb",
          "TextArea multi-line Tab undo restores original");

    // Shift+Tab 多行退级
    uiSetString(g_inst, ta, "text", "  x\n   y");
    pushMouseClick(60.0f, 60.0f);
    uiEditBoxSetSelection(g_inst, ta, 0, 8);
    pushKey(9, 3);                  // Shift+Tab
    CHECK(getText(ta) == "x\n y", "TextArea multi-line Shift+Tab removes up to tab-width spaces per line");
    CHECK(uiEditBoxUndo(g_inst, ta) == 1 && getText(ta) == "  x\n   y",
          "TextArea Shift+Tab undo restores original");

    // Shift+Tab 无前导空白：不改文本、不入历史
    uiSetString(g_inst, ta, "text", "xy");
    pushMouseClick(60.0f, 60.0f);
    uiEditBoxSetSelection(g_inst, ta, 0, 2);
    pushKey(9, 3);
    CHECK(getText(ta) == "xy" && uiEditBoxCanUndo(g_inst, ta) == 0,
          "TextArea Shift+Tab no leading spaces: no edit/no history");

    // tab-indent=false：Tab 不缩进
    uiSetBool(g_inst, ta2, "tab-indent", 0);
    uiSetString(g_inst, ta2, "text", "z");
    pushMouseClick(380.0f, 60.0f);  // focus ta2
    pushKey(9, 0);                  // Tab -> focus traversal, not text edit
    UIEditFocusInfo afterTab{};
    const bool afterTabOk = uiGetFocusedEditInfo(g_inst, &afterTab) == 1;
    CHECK(getText(ta2) == "z" && (!afterTabOk || afterTab.control != ta2),
          "TextArea tab-indent=false leaves Tab to focus traversal");

    // ---- CodeEditor Tab/Shift+Tab（默认 tab-indent=true） ----
    pushMouseClick(60.0f, 200.0f);  // focus ce
    pushText("a");
    pushKey(9, 0);
    CHECK(getText(ce) == "a   ", "CodeEditor default Tab fills spaces (tab-width=4)");
    CHECK(uiEditBoxUndo(g_inst, ce) == 1 && getText(ce) == "a" &&
          uiEditBoxRedo(g_inst, ce) == 1 && getText(ce) == "a   ",
          "CodeEditor Tab undo/redo");

    uiSetString(g_inst, ce, "text", "ab\ncd");
    pushMouseClick(60.0f, 200.0f);
    uiEditBoxSetSelection(g_inst, ce, 0, 5);
    pushKey(9, 0);
    CHECK(getText(ce) == "    ab\n    cd", "CodeEditor multi-line Tab indent");
    CHECK(uiEditBoxUndo(g_inst, ce) == 1 && getText(ce) == "ab\ncd",
          "CodeEditor multi-line Tab undo");
    uiSetString(g_inst, ce, "text", "    ab\n    cd");
    pushMouseClick(60.0f, 200.0f);
    uiEditBoxSetSelection(g_inst, ce, 0, 13);
    pushKey(9, 3);
    CHECK(getText(ce) == "ab\ncd", "CodeEditor multi-line Shift+Tab outdents indented lines");
    CHECK(uiEditBoxUndo(g_inst, ce) == 1 && getText(ce) == "    ab\n    cd",
          "CodeEditor multi-line Shift+Tab undo restores indentation");

    // Ctrl+Tab 保留作用域焦点导航，不缩进
    uiSetString(g_inst, ce, "text", "q");
    pushMouseClick(60.0f, 200.0f);
    pushKey(9, 0x40);               // Ctrl+Tab (KeyMod::LCtrl=0x40)
    CHECK(getText(ce) == "q", "Ctrl+Tab does not indent");

    // 只读：Tab 不修改文本
    uiSetBool(g_inst, ce, "read-only", 1);
    uiSetString(g_inst, ce, "text", "r");
    pushMouseClick(60.0f, 200.0f);
    pushKey(9, 0);
    UIEditFocusInfo afterRo{};
    const bool afterRoOk = uiGetFocusedEditInfo(g_inst, &afterRo) == 1;
    CHECK(getText(ce) == "r" && (!afterRoOk || afterRo.control != ce),
          "readonly CodeEditor Tab does not edit text and keeps focus traversal");
    uiSetBool(g_inst, ce, "read-only", 0);

    // ---- 补充 C ABI 边界：空行多行/反向选区/UTF-8 内部偏移/非法字节/Shift+Tab 无 hunk ----
    {
        uiSetBool(g_inst, ta, "tab-indent", 1);
        uiSetInt(g_inst, ta, "tab-width", 2);
        uiSetString(g_inst, ta, "text", "a\n\nb");
        pushMouseClick(60.0f, 60.0f);
        uiEditBoxSetSelection(g_inst, ta, 0, 4);
        pushKey(9, 0);
        CHECK(getText(ta) == "  a\n  \n  b", "C ABI multi-line Tab indents empty line");
        CHECK(uiEditBoxUndo(g_inst, ta) == 1 && getText(ta) == "a\n\nb",
              "C ABI empty-line Tab undo");

        uiSetString(g_inst, ta, "text", "ab");
        pushMouseClick(60.0f, 60.0f);
        uiEditBoxSetSelection(g_inst, ta, 2, 0);   // reversed selection
        pushKey(9, 0);
        CHECK(getText(ta) == "  ", "C ABI reversed single-line selection replaces with spaces");
        CHECK(uiEditBoxUndo(g_inst, ta) == 1 && getText(ta) == "ab",
              "C ABI reversed selection Tab undo");

        uiSetString(g_inst, ta, "text", "\xE4\xBD\xA0" "a");
        pushMouseClick(60.0f, 60.0f);
        uiEditBoxSetSelection(g_inst, ta, 1, 4);   // start inside UTF-8 codepoint '你'
        pushKey(9, 0);
        CHECK(getText(ta) == "\xE4\xBD\xA0  " &&
              uiEditBoxGetCursorPosition(g_inst, ta) == 5,
              "C ABI UTF-8 internal selection snaps and inserts 2 spaces (display col 2)");
        CHECK(uiEditBoxUndo(g_inst, ta) == 1 && getText(ta) == "\xE4\xBD\xA0" "a" &&
              uiEditBoxGetCursorPosition(g_inst, ta) == 4,
              "C ABI UTF-8 internal selection Tab undo");

        uiSetString(g_inst, ta, "text", "\xFF");
        pushMouseClick(60.0f, 60.0f);
        uiEditBoxSetSelection(g_inst, ta, 1, 1);
        pushKey(9, 0);
        CHECK(getText(ta) == "\xFF ", "C ABI invalid UTF-8 byte counts one column");
        CHECK(uiEditBoxUndo(g_inst, ta) == 1, "C ABI invalid UTF-8 Tab undo");

        uiSetString(g_inst, ta, "text", "xy");
        uiEditBoxClearUndoHistory(g_inst, ta);
        pushMouseClick(60.0f, 60.0f);
        uiEditBoxSetSelection(g_inst, ta, 0, 2);
        pushKey(9, 3);
        CHECK(getText(ta) == "xy" && uiEditBoxCanUndo(g_inst, ta) == 0,
              "C ABI Shift+Tab no hunk keeps text and no history");
    }

    // ---- CR20261227001：等宽显示列真实按键（TextArea & CodeEditor） ----
    {
        const std::string kZhong = "\xE4\xB8\xAD";
        const std::string kWen = "\xE6\x96\x87";
        const std::string kKa = "\xE3\x81\x8B";
        const std::string kU3099 = "\xE3\x82\x99";
        const std::string kU302A = "\xE3\x80\xAA";
        const std::string kU16FE4 = "\xF0\x96\xBF\xA4";
        const std::string kU00AD = "\xC2\xAD";
        auto runWideSuite = [&](UIControlHandle ctl, float cx, float cy, const char* name) {
            const std::string prefix = std::string("C ABI ") + name + " ";
            pushMouseClick(cx, cy);
            uiSetBool(g_inst, ctl, "read-only", 0);
            CHECK(uiSetBool(g_inst, ctl, "tab-indent", 1) == 1,
                  (prefix + "tab-indent=true").c_str());
            auto runCase = [&](const std::string& text, int selS, int selE, int width,
                               const std::string& expected, int expCursor, const std::string& label) {
                CHECK(uiSetInt(g_inst, ctl, "tab-width", width) == 1,
                      (prefix + label + " set width").c_str());
                CHECK(uiSetString(g_inst, ctl, "text", text.c_str()) == 1,
                      (prefix + label + " set text").c_str());
                uiEditBoxSetSelection(g_inst, ctl, selS, selE);
                pushKey(9, 0);
                CHECK(getText(ctl) == expected, (prefix + label + " text").c_str());
                CHECK(uiEditBoxGetCursorPosition(g_inst, ctl) == expCursor,
                      (prefix + label + " cursor").c_str());
                CHECK(uiEditBoxHasSelection(g_inst, ctl) == 0,
                      (prefix + label + " clears selection").c_str());
                CHECK(uiEditBoxUndo(g_inst, ctl) == 1 && getText(ctl) == text &&
                      uiEditBoxGetCursorPosition(g_inst, ctl) == selE &&
                      uiEditBoxHasSelection(g_inst, ctl) == (selS != selE ? 1 : 0),
                      (prefix + label + " undo text/selection").c_str());
                CHECK(uiEditBoxRedo(g_inst, ctl) == 1 && getText(ctl) == expected &&
                      uiEditBoxGetCursorPosition(g_inst, ctl) == expCursor &&
                      uiEditBoxHasSelection(g_inst, ctl) == 0,
                      (prefix + label + " redo text/selection").c_str());
            };
            runCase(kZhong, 3, 3, 4, kZhong + "  ", 5, "zhong");
            runCase(kZhong + kWen, 6, 6, 4, kZhong + kWen + "    ", 10, "zhongwen");
            runCase(kZhong + "\t", 4, 4, 4, kZhong + "\t    ", 8, "zhong+tab");
            runCase("a\t" + kZhong, 5, 5, 4, "a\t" + kZhong + "  ", 7, "a+tab+zhong");
            runCase(kZhong + "x", 3, 4, 4, kZhong + "  ", 5, "zhong+selection");
            runCase(kU3099, 3, 3, 4, kU3099 + "    ", 7, "U+3099");
            runCase(kKa + kU3099, 6, 6, 4, kKa + kU3099 + "  ", 8, "ka+U+3099");
            runCase(kU302A, 3, 3, 4, kU302A + "    ", 7, "U+302A");
            runCase(kZhong + kU16FE4, 7, 7, 4, kZhong + kU16FE4 + "  ", 9, "zhong+U+16FE4");
            runCase(kU00AD, 2, 2, 4, kU00AD + "    ", 6, "U+00AD");
            runCase("a" + kU00AD, 3, 3, 4, "a" + kU00AD + "   ", 6, "a+U+00AD");
            runCase(kZhong, 3, 3, 1, kZhong + " ", 4, "width1");
            runCase(kZhong, 3, 3, 16, kZhong + std::string(14, ' '), 17, "width16");
            runCase("\xFF", 1, 1, 4, "\xFF   ", 4, "invalid FF width4");
            runCase(kZhong + "\xFF", 4, 4, 4, kZhong + "\xFF ", 5, "zhong+invalid FF");
            // 单行相同空格串分支：无历史/无回调，清选区并收敛光标
            CHECK(uiSetInt(g_inst, ctl, "tab-width", 4) == 1 &&
                  uiSetString(g_inst, ctl, "text", (kZhong + "  ").c_str()) == 1,
                  (prefix + "same-space setup").c_str());
            pushMouseClick(cx, cy);
            uiEditBoxClearUndoHistory(g_inst, ctl);
            uiEditBoxSetSelection(g_inst, ctl, 3, 5);
            pushKey(9, 0);
            CHECK(getText(ctl) == kZhong + "  " &&
                  uiEditBoxGetCursorPosition(g_inst, ctl) == 5 &&
                  uiEditBoxHasSelection(g_inst, ctl) == 0 &&
                  uiEditBoxCanUndo(g_inst, ctl) == 0,
                  (prefix + "same-space branch keeps bytes/no history").c_str());
            CHECK(uiSetInt(g_inst, ctl, "tab-width", 4) == 1,
                  (prefix + "restore tab-width 4").c_str());
        };
        runWideSuite(ta, 60.0f, 60.0f, "TA");
        runWideSuite(ce, 60.0f, 200.0f, "CE");
    }

    printf("== test_cr_text_tab_indent_cabi: pass=%d fail=%d ==\n", g_pass, g_fail);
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
