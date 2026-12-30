// =========================================================================
// test_fromsource_cabi.cpp -- single fromsource C ABI test for all backends
// Backend name provided via -DBACKEND_SHORT_NAME / -DBACKEND_DISPLAY_NAME
// =========================================================================

#define NOMINMAX
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <windows.h>

#include "../../include/UICornerstoneAPI.h"

extern "C" UIBackendCallbacks* GetUIBackendCallbacks(void);

// ===== C ABI function pointer types =====
typedef UIInstance (*UICreateInstanceFn)(const UIBackendCallbacks*, const UIInstanceConfig*);
typedef void  (*UISetViewportFn)(UIInstance,float,float,float,float);
typedef void  (*UIProcessEventsFn)(UIInstance);
typedef void  (*UIUpdateFn)(UIInstance,double);
typedef void  (*UIClearFn)(UIInstance);
typedef void  (*UIRenderFn)(UIInstance);
typedef void  (*UIPresentFn)(UIInstance);
typedef int   (*UIIsQuitFn)(UIInstance);
typedef void  (*UIDestroyInstanceFn)(UIInstance);
typedef void* (*UICreateButtonFn)(UIInstance,const char*,float,float,float,float,float,float);
typedef void* (*UICreateLabelFn)(UIInstance,const char*,float,float,float,float,float,float,float);
typedef void* (*UICreateCheckBoxFn)(UIInstance,const char*,float,float,float,float,float,float);
typedef void* (*UICreateEditBoxFn)(UIInstance,float,float,float,float,float,float);
typedef void* (*UICreateProgressBarFn)(UIInstance,float,float,float,float,float,float);
typedef void* (*UICreatePanelFn)(UIInstance,float,float,float,float,float,float);
typedef void* (*UICreateTextAreaFn)(UIInstance,float,float,float,float,float,float);
typedef void* (*UICreateWinFrameFn)(UIInstance,const char*,float,float,float,float,float,float);
typedef void  (*UIAddChildControlFn)(UIInstance,void*,void*);
typedef void  (*UIPushUIEventFn)(UIInstance,const UIEvent*);
typedef void  (*UIDestroyControlFn)(UIInstance,void*);
typedef void* (*UICreateImageButtonFn)(UIInstance,const char*,const char*,const char*,float,float,float,float,float,float);
typedef void* (*UICreateSliderFn)(UIInstance,float,float,float,float,float,float,float,float,float);
typedef void* (*UICreateColorPickerFn)(UIInstance,float,float,float,float,const char*,float,float);
typedef void* (*UICreateNumericUpDownFn)(UIInstance,float,float,float,float,float,float);
typedef void* (*UICreateSplitterFn)(UIInstance,float,float,float,float,int,float,float);

// Property API function pointer types
typedef int   (*UISetColorFn)(UIInstance, void*, const char*, UIColor);
typedef int   (*UISetBoolFn)(UIInstance, void*, const char*, int);
typedef int   (*UISetFloatFn)(UIInstance, void*, const char*, float);
typedef int   (*UISetIntFn)(UIInstance, void*, const char*, int);
typedef int   (*UISetStringFn)(UIInstance, void*, const char*, const char*);
typedef int   (*UISetPtrFn)(UIInstance, void*, const char*, void*);
typedef int   (*UIGetStringFn)(UIInstance, void*, const char*, char*, int, int*);
typedef int   (*UIGetFloatFn)(UIInstance, void*, const char*, float*);
typedef int   (*UIGetBoolFn)(UIInstance, void*, const char*, int*);
typedef int   (*UISetCallbackFn)(UIInstance, void*, const char*, UIEventCallback, void*);
// CR20261226001：EditBox 撤销/重做/历史快照/焦点路由
typedef int   (*UIEditBoxSimpleFn)(UIInstance, void*);
typedef void* (*UIEditBoxSaveStateFn)(UIInstance, void*);
typedef int   (*UIEditBoxRestoreStateFn)(UIInstance, void*, void*);
typedef void  (*UIEditBoxDestroyStateFn)(void*);
typedef int   (*UIGetFocusedEditInfoFn)(UIInstance, UIEditFocusInfo*);
// CR20261226001/26002：JSON 布局 / 查找 / GetInt / 选区（fromsource 集成）
typedef int        (*UILoadLayoutFn)(UIInstance, const char*);
typedef void*      (*UIFindControlFn)(UIInstance, const char*);
typedef int        (*UIGetIntFn)(UIInstance, void*, const char*, int*);
typedef int        (*UIEditBoxSetSelectionFn)(UIInstance, void*, int, int);

// ===== C ABI function pointers =====
static UICreateInstanceFn   uiCreateInstance   = nullptr;
static UISetViewportFn      uiSetViewport      = nullptr;
static UIProcessEventsFn    uiProcessEvents    = nullptr;
static UIUpdateFn           uiUpdate           = nullptr;
static UIClearFn            uiClear            = nullptr;
static UIRenderFn           uiRender           = nullptr;
static UIPresentFn          uiPresent          = nullptr;
static UIIsQuitFn           uiIsQuit           = nullptr;
static UIDestroyInstanceFn  uiDestroyInstance  = nullptr;
static UICreateButtonFn     uiCreateButton     = nullptr;
static UICreateLabelFn      uiCreateLabel      = nullptr;
static UICreateCheckBoxFn   uiCreateCheckBox   = nullptr;
static UICreateEditBoxFn    uiCreateEditBox    = nullptr;
static UICreateProgressBarFn uiCreateProgressBar = nullptr;
static UICreatePanelFn      uiCreatePanel      = nullptr;
static UICreateTextAreaFn   uiCreateTextArea   = nullptr;
static UICreateWinFrameFn   uiCreateWinFrame   = nullptr;
static UIAddChildControlFn  uiAddChildControl  = nullptr;
static UIPushUIEventFn      uiPushUIEvent      = nullptr;
static UIDestroyControlFn   uiDestroyControl   = nullptr;
static UICreateImageButtonFn    uiCreateImageButton  = nullptr;
static UICreateSliderFn         uiCreateSlider       = nullptr;
static UICreateColorPickerFn    uiCreateColorPicker    = nullptr;
static UICreateNumericUpDownFn  uiCreateNumericUpDown  = nullptr;
static UICreateSplitterFn           uiCreateSplitter           = nullptr;
// New property API function pointers
static UISetColorFn    uiSetColor    = nullptr;
static UISetBoolFn     uiSetBool     = nullptr;
static UISetFloatFn    uiSetFloat    = nullptr;
static UISetIntFn      uiSetInt      = nullptr;
static UISetStringFn   uiSetString   = nullptr;
static UIGetStringFn   uiGetString   = nullptr;
static int g_gsLen = 0;   // P0-108：GetString 长度查询
static UIGetFloatFn    uiGetFloat    = nullptr;
static UIGetBoolFn     uiGetBool     = nullptr;
static UISetCallbackFn uiSetCallback = nullptr;
static UISetPtrFn      uiSetPtr      = nullptr;
static UIEditBoxSimpleFn uiEditBoxCanUndo = nullptr;
static UIEditBoxSimpleFn uiEditBoxCanRedo = nullptr;
static UIEditBoxSimpleFn uiEditBoxUndo = nullptr;
static UIEditBoxSimpleFn uiEditBoxRedo = nullptr;
static UIEditBoxSimpleFn uiEditBoxClearUndoHistory = nullptr;
static UIEditBoxSaveStateFn uiEditBoxSaveHistoryState = nullptr;
static UIEditBoxRestoreStateFn uiEditBoxRestoreHistoryState = nullptr;
static UIEditBoxDestroyStateFn uiEditBoxDestroyHistoryState = nullptr;
static UIGetFocusedEditInfoFn uiGetFocusedEditInfo = nullptr;
static UILoadLayoutFn        uiLoadLayout = nullptr;
static UIFindControlFn       uiFindControl = nullptr;
static UIGetIntFn            uiGetInt = nullptr;
static UIEditBoxSetSelectionFn uiEditBoxSetSelection = nullptr;

// ===== Control handle globals =====
static void* g_btnHandle      = nullptr;
static void* g_checkHandle    = nullptr;
static void* g_editHandle     = nullptr;
static void* g_progressHandle = nullptr;
static void* g_panelHandle    = nullptr;
static void* g_textAreaHandle = nullptr;
static void* g_chkStatus      = nullptr;
static void* g_prgStatus      = nullptr;
static void* g_edtStatus      = nullptr;
static void* g_winFrameHandle = nullptr;
static void* g_imgBtnHandle   = nullptr;
static void* g_aniBtnHandle   = nullptr;
static void* g_sliderHandle   = nullptr;
static void* g_colorPickerHandle = nullptr;
static void* g_nudHandle      = nullptr;
static void* g_splitterHandle = nullptr;
static void* g_spFirstPanel   = nullptr;
static void* g_spSecondPanel  = nullptr;
static void* g_winFrameLabel  = nullptr;

static HMODULE  g_uiDll = nullptr;
static UIInstance g_inst = nullptr;
static int     g_frameCount = 0;
static int     g_autoSec = 0;   // auto=<秒>：到时注入 WINDOW_CLOSE 自行退出（无人值守）

// ===== Button callback =====
static void onButtonClick(void* ctl, const UIEventData* evt, void* userData) {
    (void)ctl; (void)evt; (void)userData;
    printf("Button clicked! Showing WinFrame with TextArea content...\n");
    fflush(stdout);
    if (!g_textAreaHandle || !uiGetString) return;

    char text[4096] = "";
    uiGetString(g_inst, g_textAreaHandle, "text", text, sizeof(text), &g_gsLen);

    if (!g_winFrameHandle) {
        g_winFrameHandle = uiCreateWinFrame(
            g_inst, "TextArea Content", 60, 40, 500, 300, 1.0f, 1.0f);
        if (!g_winFrameHandle) {
            printf("FAIL: creating WinFrame\n"); fflush(stdout);
            return;
        }
        g_winFrameLabel = uiCreateLabel(g_inst, text, 14.0f, 10, 35, 480, 240, 1.0f, 1.0f);
        if (g_winFrameLabel) uiAddChildControl(g_inst, g_winFrameHandle, g_winFrameLabel);
        printf("OK: created WinFrame with Label\n"); fflush(stdout);
    } else {
        if (uiSetBool) uiSetBool(g_inst, g_winFrameHandle, "visible", 1);
        if (g_winFrameLabel && uiSetString)
            uiSetString(g_inst, g_winFrameLabel, "caption", text);
    }
    if (uiSetString) {
        uiSetString(g_inst, g_winFrameHandle, "title", text);
    }
}

// ===== Splitter callback =====
static void onSplitterMovedCb(void* ctl, const UIEventData* evt, void* userData) {
    (void)ctl; (void)evt; (void)userData;
    float r = 0.0f;
    if (uiGetFloat) uiGetFloat(g_inst, g_splitterHandle, "ratio", &r);
    printf("Splitter ratio: %.3f\n", r);
    fflush(stdout);
}

// ===== Load all C ABI function pointers from DLL =====
static bool loadAllProcs(HMODULE dll) {
    uiCreateInstance = (UICreateInstanceFn)GetProcAddress(dll, "UICornerstone_CreateInstance");
    uiSetViewport   = (UISetViewportFn)GetProcAddress(dll, "UICornerstone_SetViewport");
    uiProcessEvents = (UIProcessEventsFn)GetProcAddress(dll, "UICornerstone_ProcessEvents");
    uiUpdate        = (UIUpdateFn)GetProcAddress(dll, "UICornerstone_Update");
    uiClear         = (UIClearFn)GetProcAddress(dll, "UICornerstone_Clear");
    uiRender        = (UIRenderFn)GetProcAddress(dll, "UICornerstone_Render");
    uiPresent       = (UIPresentFn)GetProcAddress(dll, "UICornerstone_Present");
    uiIsQuit        = (UIIsQuitFn)GetProcAddress(dll, "UICornerstone_IsQuitRequested");
    uiDestroyInstance = (UIDestroyInstanceFn)GetProcAddress(dll, "UICornerstone_DestroyInstance");
    uiCreateButton     = (UICreateButtonFn)GetProcAddress(dll, "UICornerstone_CreateButton");
    uiCreateLabel      = (UICreateLabelFn)GetProcAddress(dll, "UICornerstone_CreateLabel");
    uiCreateCheckBox   = (UICreateCheckBoxFn)GetProcAddress(dll, "UICornerstone_CreateCheckBox");
    uiCreateEditBox    = (UICreateEditBoxFn)GetProcAddress(dll, "UICornerstone_CreateEditBox");
    uiCreateProgressBar = (UICreateProgressBarFn)GetProcAddress(dll, "UICornerstone_CreateProgressBar");
    uiCreatePanel      = (UICreatePanelFn)GetProcAddress(dll, "UICornerstone_CreatePanel");
    uiCreateTextArea   = (UICreateTextAreaFn)GetProcAddress(dll, "UICornerstone_CreateTextArea");
    uiCreateWinFrame   = (UICreateWinFrameFn)GetProcAddress(dll, "UICornerstone_CreateWinFrame");
    uiAddChildControl  = (UIAddChildControlFn)GetProcAddress(dll, "UICornerstone_AddChildControl");
    uiPushUIEvent      = (UIPushUIEventFn)GetProcAddress(dll, "UICornerstone_PushUIEvent");
    uiDestroyControl   = (UIDestroyControlFn)GetProcAddress(dll, "UICornerstone_DestroyControl");
    uiCreateImageButton  = (UICreateImageButtonFn)GetProcAddress(dll, "UICornerstone_CreateImageButton");
    uiCreateSlider       = (UICreateSliderFn)GetProcAddress(dll, "UICornerstone_CreateSlider");
    uiCreateColorPicker    = (UICreateColorPickerFn)GetProcAddress(dll, "UICornerstone_CreateColorPicker");
    uiCreateNumericUpDown  = (UICreateNumericUpDownFn)GetProcAddress(dll, "UICornerstone_CreateNumericUpDown");
    uiCreateSplitter           = (UICreateSplitterFn)GetProcAddress(dll, "UICornerstone_CreateSplitter");
    // New property API
    uiSetColor    = (UISetColorFn)GetProcAddress(dll, "UICornerstone_SetColor");
    uiSetBool     = (UISetBoolFn)GetProcAddress(dll, "UICornerstone_SetBool");
    uiSetFloat    = (UISetFloatFn)GetProcAddress(dll, "UICornerstone_SetFloat");
    uiSetInt      = (UISetIntFn)GetProcAddress(dll, "UICornerstone_SetInt");
    uiSetString   = (UISetStringFn)GetProcAddress(dll, "UICornerstone_SetString");
    uiSetPtr      = (UISetPtrFn)GetProcAddress(dll, "UICornerstone_SetPtr");
    uiGetString   = (UIGetStringFn)GetProcAddress(dll, "UICornerstone_GetString");
    uiGetFloat    = (UIGetFloatFn)GetProcAddress(dll, "UICornerstone_GetFloat");
    uiGetBool     = (UIGetBoolFn)GetProcAddress(dll, "UICornerstone_GetBool");
    uiSetCallback = (UISetCallbackFn)GetProcAddress(dll, "UICornerstone_SetCallback");
    uiEditBoxCanUndo = (UIEditBoxSimpleFn)GetProcAddress(dll, "UICornerstone_EditBoxCanUndo");
    uiEditBoxCanRedo = (UIEditBoxSimpleFn)GetProcAddress(dll, "UICornerstone_EditBoxCanRedo");
    uiEditBoxUndo = (UIEditBoxSimpleFn)GetProcAddress(dll, "UICornerstone_EditBoxUndo");
    uiEditBoxRedo = (UIEditBoxSimpleFn)GetProcAddress(dll, "UICornerstone_EditBoxRedo");
    uiEditBoxClearUndoHistory = (UIEditBoxSimpleFn)GetProcAddress(dll, "UICornerstone_EditBoxClearUndoHistory");
    uiEditBoxSaveHistoryState = (UIEditBoxSaveStateFn)GetProcAddress(dll, "UICornerstone_EditBoxSaveHistoryState");
    uiEditBoxRestoreHistoryState = (UIEditBoxRestoreStateFn)GetProcAddress(dll, "UICornerstone_EditBoxRestoreHistoryState");
    uiEditBoxDestroyHistoryState = (UIEditBoxDestroyStateFn)GetProcAddress(dll, "UICornerstone_EditBoxDestroyHistoryState");
    uiGetFocusedEditInfo = (UIGetFocusedEditInfoFn)GetProcAddress(dll, "UICornerstone_GetFocusedEditInfo");
    uiLoadLayout = (UILoadLayoutFn)GetProcAddress(dll, "UICornerstone_LoadLayout");
    uiFindControl = (UIFindControlFn)GetProcAddress(dll, "UICornerstone_FindControl");
    uiGetInt = (UIGetIntFn)GetProcAddress(dll, "UICornerstone_GetInt");
    uiEditBoxSetSelection = (UIEditBoxSetSelectionFn)GetProcAddress(dll, "UICornerstone_EditBoxSetSelection");
    return uiCreateInstance != nullptr;
}

// ===== Common functions =====
static bool initCABI(const UIBackendCallbacks* cbs, int viewportW, int viewportH) {
    UIInstanceConfig cfg = UI_INSTANCE_CONFIG_DEFAULT;
    cfg.windowTitle = "test_fromsource_cabi";
    cfg.windowWidth = viewportW;
    cfg.windowHeight = viewportH;
    g_inst = uiCreateInstance(cbs, &cfg);
    if (!g_inst) return false;
    uiSetViewport(g_inst, 0, 0, (float)viewportW, (float)viewportH);
    return true;
}

static void createAllControls() {
    if (uiCreateCheckBox) {
        g_checkHandle = uiCreateCheckBox(g_inst, "Check me", 20, 15, 180, 30, 1.0f, 1.0f);
        if (g_checkHandle) {
            printf("OK: created CheckBox\n");
            if (uiSetBool) uiSetBool(g_inst, g_checkHandle, "checked", 1);
        }
    }
    if (uiCreateLabel) {
        g_chkStatus = uiCreateLabel(g_inst, "CheckBox: Checked", 12.0f, 20, 50, 180, 16, 1.0f, 1.0f);
        if (g_chkStatus) printf("OK: created chkStatus\n");
    }

    if (uiCreateEditBox) {
        g_editHandle = uiCreateEditBox(g_inst, 220, 15, 560, 30, 1.0f, 1.0f);
        if (g_editHandle) {
            printf("OK: created EditBox\n");
            if (uiSetString) uiSetString(g_inst, g_editHandle, "text", "Type here...");
        }
    }
    if (uiCreateLabel) {
        g_edtStatus = uiCreateLabel(g_inst, "Edit: ", 12.0f, 220, 50, 560, 16, 1.0f, 1.0f);
        if (g_edtStatus) printf("OK: created edtStatus\n");
    }

    if (uiCreateProgressBar) {
        g_progressHandle = uiCreateProgressBar(g_inst, 20, 80, 760, 20, 1.0f, 1.0f);
        if (g_progressHandle) {
            printf("OK: created ProgressBar\n");
            if (uiSetColor) uiSetColor(g_inst, g_progressHandle, "background", UIColor{60, 60, 60, 255});
            if (uiSetFloat) uiSetFloat(g_inst, g_progressHandle, "value", 0.0f);
        }
    }
    if (uiCreateLabel) {
        g_prgStatus = uiCreateLabel(g_inst, "Progress: 0.0%", 12.0f, 20, 105, 230, 16, 1.0f, 1.0f);
        if (g_prgStatus) printf("OK: created prgStatus\n");
    }

    if (uiCreatePanel && uiCreateTextArea && uiAddChildControl) {
        g_panelHandle = uiCreatePanel(g_inst, 20, 135, 760, 220, 1.0f, 1.0f);
        if (g_panelHandle) {
            printf("OK: created Panel\n");
            if (uiSetColor) uiSetColor(g_inst, g_panelHandle, "background", UIColor{50, 55, 60, 255});
        }

        g_textAreaHandle = uiCreateTextArea(g_inst, 5, 5, 750, 160, 1.0f, 1.0f);
        if (g_textAreaHandle) {
            printf("OK: created TextArea\n");
            if (uiSetString) uiSetString(g_inst, g_textAreaHandle, "text",
                "Hello from TextArea!\nEdit me and click the button.");
            uiAddChildControl(g_inst, g_panelHandle, g_textAreaHandle);
            printf("OK: added TextArea to Panel\n");
        }

        if (uiCreateSlider) {
            g_sliderHandle = uiCreateSlider(g_inst, 20, 470, 300, 30, 0, 100, 50, 1.0f, 1.0f);
            if (g_sliderHandle) printf("OK: created Slider\n");
        }

        if (uiCreateColorPicker) {
            g_colorPickerHandle = uiCreateColorPicker(g_inst, 450, 470, 96, 24, "#FF6600", 1.0f, 1.0f);
            if (g_colorPickerHandle) {
                printf("OK: created ColorPicker\n");
                if (uiSetFloat)
                    uiSetFloat(g_inst, g_colorPickerHandle, "closed-swatch-size", 16.0f);
                if (uiSetInt)
                    uiSetInt(g_inst, g_colorPickerHandle, "closed-font-size", 12);
            }
        }

        if (uiCreateNumericUpDown) {
            g_nudHandle = uiCreateNumericUpDown(g_inst, 360, 470, 80, 32, 1.0f, 1.0f);
            if (g_nudHandle) {
                printf("OK: created NumericUpDown\n");
                if (uiSetFloat)
                    uiSetFloat(g_inst, g_nudHandle, "value", 50.0f);
            }
        }

        // ── Splitter test ──
        if (uiCreateSplitter && uiCreatePanel && uiAddChildControl) {
            g_spFirstPanel = uiCreatePanel(g_inst, 20, 370, 60, 30, 1.0f, 1.0f);
            if (g_spFirstPanel) {
                printf("OK: created splitter first panel\n");
                if (uiSetColor) uiSetColor(g_inst, g_spFirstPanel, "background", UIColor{60, 70, 80, 255});
            }
            g_spSecondPanel = uiCreatePanel(g_inst, 86, 370, 60, 30, 1.0f, 1.0f);
            if (g_spSecondPanel) {
                printf("OK: created splitter second panel\n");
                if (uiSetColor) uiSetColor(g_inst, g_spSecondPanel, "background", UIColor{80, 70, 60, 255});
            }
            g_splitterHandle = uiCreateSplitter(g_inst, 80, 370, 6, 30, 1, 1.0f, 1.0f);
            if (g_splitterHandle) {
                printf("OK: created Splitter\n");
                if (uiSetPtr) {
                    uiSetPtr(g_inst, g_splitterHandle, "first-linked", g_spFirstPanel);
                    uiSetPtr(g_inst, g_splitterHandle, "second-linked", g_spSecondPanel);
                }
                if (uiSetFloat) {
                    uiSetFloat(g_inst, g_splitterHandle, "first-min", 20.0f);
                    uiSetFloat(g_inst, g_splitterHandle, "second-min", 20.0f);
                }
                if (uiSetCallback)
                    uiSetCallback(g_inst, g_splitterHandle, "moved", onSplitterMovedCb, nullptr);
            }
        }

        if (uiCreateButton && uiSetString) {   // P0-31：ImageButton 已移除 → 状态图 Button 等价用例
            g_imgBtnHandle = uiCreateButton(g_inst, "", 5, 175, 200, 30, 1.0f, 1.0f);
            if (g_imgBtnHandle) {
                uiSetString(g_inst, g_imgBtnHandle, "normal-image", "assets/images/cross_up.png");
                uiSetString(g_inst, g_imgBtnHandle, "hover-image", "assets/images/cross_over.png");
                uiSetString(g_inst, g_imgBtnHandle, "pressed-image", "assets/images/cross_down.png");
                printf("OK: created state-image Button (ImageButton 等价)\n");
                if (uiSetCallback)
                    uiSetCallback(g_inst, g_imgBtnHandle, "click", onButtonClick, nullptr);
                uiAddChildControl(g_inst, g_panelHandle, g_imgBtnHandle);
            }
        }

        if (uiCreateButton && uiSetString) {
            g_aniBtnHandle = uiCreateButton(g_inst, "Ani Test", 210, 175, 200, 30, 1.0f, 1.0f);
            if (g_aniBtnHandle) {
                printf("OK: created Animation Button\n");
                uiSetString(g_inst, g_aniBtnHandle, "animation",
                    "assets/animations/rotateBtn/rotateBtn.jsonc");
                if (uiSetCallback)
                    uiSetCallback(g_inst, g_aniBtnHandle, "click", onButtonClick, nullptr);
                uiAddChildControl(g_inst, g_panelHandle, g_aniBtnHandle);
            }
        }

        if (uiCreateButton) {
            g_btnHandle = uiCreateButton(
                g_inst, "Read TextArea Content", 555, 175, 200, 30, 1.0f, 1.0f);
            if (g_btnHandle) {
                printf("OK: created Button (in Panel)\n");
                if (uiSetColor)
                    uiSetColor(g_inst, g_btnHandle, "background", UIColor{100, 149, 237, 255});
                if (uiSetCallback)
                    uiSetCallback(g_inst, g_btnHandle, "click", onButtonClick, nullptr);
                uiAddChildControl(g_inst, g_panelHandle, g_btnHandle);
                printf("OK: added Button to Panel\n");
            }
        }
    }
    fflush(stdout);
}

static void updateStatusLabels() {
    char buf[256];

    if (g_checkHandle && uiGetBool && g_chkStatus && uiSetString) {
        int st = 0;
        uiGetBool(g_inst, g_checkHandle, "checked", &st);
        const char* label = "Unchecked";
        if (st == 1) label = "Checked";
        snprintf(buf, sizeof(buf), "CheckBox: %s", label);
        uiSetString(g_inst, g_chkStatus, "caption", buf);
    }

    if (g_progressHandle && uiGetFloat && g_prgStatus && uiSetString) {
        float v = 0.0f;
        uiGetFloat(g_inst, g_progressHandle, "value", &v);
        snprintf(buf, sizeof(buf), "Progress: %.1f%%", v);
        uiSetString(g_inst, g_prgStatus, "caption", buf);
    }

    if (g_editHandle && uiGetString && g_edtStatus && uiSetString) {
        char text[4096] = "";
        uiGetString(g_inst, g_editHandle, "text", text, sizeof(text), &g_gsLen);
        size_t tlen = strlen(text);
        if (tlen > 32) {
            memcpy(buf, text, 32);
            buf[32] = '\0';
            snprintf(buf + 32, sizeof(buf) - 32, "...(%zu)", tlen);
        } else {
            snprintf(buf, sizeof(buf), "Edit: %s", text);
        }
        uiSetString(g_inst, g_edtStatus, "caption", buf);
    }

    if (g_sliderHandle && uiGetFloat) {
        float sv = 0.0f;
        uiGetFloat(g_inst, g_sliderHandle, "value", &sv);
    }

    if (g_nudHandle && uiGetFloat) {
        float nv = 0.0f;
        uiGetFloat(g_inst, g_nudHandle, "value", &nv);
    }

    if (g_colorPickerHandle && uiGetString) {
        char hex[16];
        uiGetString(g_inst, g_colorPickerHandle, "color", hex, sizeof(hex), &g_gsLen);
    }

    if (g_splitterHandle && uiGetFloat) {
        float sr = 0.0f;
        uiGetFloat(g_inst, g_splitterHandle, "ratio", &sr);
    }
}

static void doFrame() {
    g_frameCount++;

    if (g_progressHandle && uiSetFloat) {
        float p = ((g_frameCount % 120) / 120.0f) * 100.0f;
        uiSetFloat(g_inst, g_progressHandle, "value", p);
    }

    uiProcessEvents(g_inst);
    uiClear(g_inst);
    uiUpdate(g_inst, 1.0 / 60.0);

    updateStatusLabels();

    uiRender(g_inst);
}

// CR20261226001/26002：fromsource 集成同步事件泵（ProcessEvents 入队 → Update 派发）
static void fsPump() {
    uiProcessEvents(g_inst);
    uiUpdate(g_inst, 1.0 / 60.0);
    uiClear(g_inst);
    uiRender(g_inst);
    uiPresent(g_inst);
}
static void fsClick(float x, float y) {
    UIEvent ev; memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_MOUSE_MOVE;
    *reinterpret_cast<float*>(ev.data) = x;
    *reinterpret_cast<float*>(ev.data + 4) = y;
    uiPushUIEvent(g_inst, &ev); fsPump();
    memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_MOUSE_DOWN;
    *reinterpret_cast<float*>(ev.data) = x;
    *reinterpret_cast<float*>(ev.data + 4) = y;
    *reinterpret_cast<int*>(ev.data + 8) = 1;
    uiPushUIEvent(g_inst, &ev); fsPump();
    ev.type = UI_EVENT_MOUSE_UP;
    uiPushUIEvent(g_inst, &ev); fsPump();
}
static void fsText(const char* text) {
    UIEvent ev; memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_TEXT_INPUT;
    strncpy(reinterpret_cast<char*>(ev.data), text, UI_TEXT_MAX);
    uiPushUIEvent(g_inst, &ev); fsPump();
}
static void fsKey(int code, int mod) {
    UIEvent ev; memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_KEY_DOWN;
    UI_EVENT_KEY_CODE(&ev) = code;
    UI_EVENT_KEY_MOD(&ev) = (uint16_t)mod;
    uiPushUIEvent(g_inst, &ev); fsPump();
    ev.type = UI_EVENT_KEY_UP;
    uiPushUIEvent(g_inst, &ev); fsPump();
}
static std::string fsControlText(void* ctl) {
    char buf[256] = "";
    int len = 0;
    if (uiGetString && ctl) uiGetString(g_inst, ctl, "text", buf, sizeof(buf), &len);
    return std::string(buf);
}

static void shutdownApp() {
    if (g_inst && uiDestroyInstance) {
        uiDestroyInstance(g_inst);
        g_inst = nullptr;
    }
    if (g_uiDll) {
        FreeLibrary(g_uiDll);
        g_uiDll = nullptr;
    }
}

static int runTest(const char* shortName, const char* displayName) {
    printf("=== test_fromsource_%s: UICornerstone.dll + %s backend ===\n",
           shortName, displayName);

    g_uiDll = LoadLibraryA("UICornerstone.dll");
    if (!g_uiDll) { printf("FAIL: LoadLibrary\n"); return 1; }
    printf("OK: loaded UICornerstone.dll\n"); fflush(stdout);

    if (!loadAllProcs(g_uiDll)) {
        printf("FAIL: GetProcAddress\n");
        FreeLibrary(g_uiDll);
        return 1;
    }

    UIBackendCallbacks* callbacks = GetUIBackendCallbacks();
    if (!callbacks || !initCABI(callbacks, 800, 550)) {
        printf("FAIL: UICornerstone_CreateInstance\n");
        FreeLibrary(g_uiDll);
        return 1;
    }
    printf("OK: UICornerstone initialized (%s backend)\n", displayName);
    fflush(stdout);

    // CR20261226001/26002：DLL 模式 JSON 布局加载 EditBox/TextArea/CodeEditor + 基础撤销/焦点/Tab 缩进冒烟
    if (uiLoadLayout && uiFindControl && uiGetInt && uiEditBoxSetSelection) {
        const char* layoutJson = R"json({
          "version":"1.0",
          "controls":[
            {"type":"edit-box","id":"feb","rect":{"x":20,"y":20,"w":200,"h":30},"text":""},
            {"type":"text-area","id":"fta","rect":{"x":20,"y":60,"w":200,"h":80},"text":"","tab-indent":true,"tab-width":3},
            {"type":"code-editor","id":"fce","rect":{"x":20,"y":150,"w":200,"h":80},"text":"","tab-width":5}
          ]
        })json";
        if (!uiLoadLayout(g_inst, layoutJson)) { printf("FAIL: LoadLayout JSON smoke\n"); fflush(stdout); return 1; }
        fsPump(); fsPump();
        void* feb = uiFindControl(g_inst, "feb");
        void* fta = uiFindControl(g_inst, "fta");
        void* fce = uiFindControl(g_inst, "fce");
        if (!feb || !fta || !fce) { printf("FAIL: FindControl JSON smoke\n"); fflush(stdout); return 1; }
        int tw = 0, bi = 0;
        if (uiGetInt(g_inst, fta, "tab-width", &tw) != 1 || tw != 3 ||
            uiGetInt(g_inst, fce, "tab-width", &tw) != 1 || tw != 5 ||
            uiGetBool(g_inst, fta, "tab-indent", &bi) != 1 || bi != 1 ||
            uiGetBool(g_inst, fce, "tab-indent", &bi) != 1 || bi != 1) {
            printf("FAIL: JSON tab-indent/tab-width GetInt/GetBool smoke\n"); fflush(stdout); return 1;
        }
        // EditBox: click focus + text input + undo/redo + focus routing
        fsClick(40.0f, 30.0f);
        fsText("a");
        UIEditFocusInfo fi; memset(&fi, 0, sizeof(fi));
        if (fsControlText(feb) != "a" || uiEditBoxCanUndo(g_inst, feb) != 1 ||
            uiGetFocusedEditInfo(g_inst, &fi) != 1 || fi.control != feb || fi.editable != 1) {
            printf("FAIL: JSON EditBox focus/undo smoke\n"); fflush(stdout); return 1;
        }
        if (uiEditBoxUndo(g_inst, feb) != 1 || !fsControlText(feb).empty() ||
            uiEditBoxRedo(g_inst, feb) != 1 || fsControlText(feb) != "a") {
            printf("FAIL: JSON EditBox undo/redo smoke\n"); fflush(stdout); return 1;
        }
        // TextArea: focus + type "ab" + Tab (tab-width=3 → col2→3 补 1 空格)
        fsClick(40.0f, 80.0f);
        fsText("ab");
        fsKey(9, 0);
        if (fsControlText(fta) != "ab ") {
            printf("FAIL: JSON TextArea Tab indent smoke text=[%s]\n", fsControlText(fta).c_str()); fflush(stdout); return 1;
        }
        // CR20261227001：中文等宽显示列（TextArea tab-width=3: "中" col2 → 补 1 空格；CodeEditor tab-width=5: col2 → 补 3 空格）
        if (uiSetString) uiSetString(g_inst, fta, "text", "");
        fsClick(40.0f, 80.0f);
        fsText("\xE4\xB8\xAD");
        fsKey(9, 0);
        if (fsControlText(fta) != "\xE4\xB8\xAD ") {
            printf("FAIL: JSON TextArea CJK Tab smoke text=[%s]\n", fsControlText(fta).c_str()); fflush(stdout); return 1;
        }
        if (uiEditBoxUndo(g_inst, fta) != 1 || fsControlText(fta) != "\xE4\xB8\xAD") {
            printf("FAIL: JSON TextArea CJK Tab undo smoke text=[%s]\n", fsControlText(fta).c_str()); fflush(stdout); return 1;
        }
        if (uiSetString) uiSetString(g_inst, fce, "text", "");
        fsClick(40.0f, 180.0f);
        fsText("\xE4\xB8\xAD");
        fsKey(9, 0);
        if (fsControlText(fce) != "\xE4\xB8\xAD   ") {
            printf("FAIL: JSON CodeEditor CJK Tab smoke text=[%s]\n", fsControlText(fce).c_str()); fflush(stdout); return 1;
        }
        if (uiEditBoxUndo(g_inst, fce) != 1 || fsControlText(fce) != "\xE4\xB8\xAD") {
            printf("FAIL: JSON CodeEditor CJK Tab undo smoke text=[%s]\n", fsControlText(fce).c_str()); fflush(stdout); return 1;
        }
        printf("OK: fromsource JSON layout EditBox/TextArea/CodeEditor smoke (undo/redo/focus/Tab/CJK wide column)\n");
        fflush(stdout);
    }
    // CR20261228001：组件包/映射表 + JSON 布局 fromsource 冒烟
    {
        typedef UIComponentResultHandle (*UILoadPkgFn)(UIInstance, const char*, const char*, const char*);
        typedef UIComponentResultHandle (*UIBindMapFn)(UIInstance, const char*);
        typedef void (*UIFreeResFn)(UIComponentResultHandle);
        typedef int (*UIResIntFn)(UIComponentResultHandle);
        auto loadPkg = (UILoadPkgFn)GetProcAddress(g_uiDll, "UICornerstone_LoadComponentPackage");
        auto bindMap = (UIBindMapFn)GetProcAddress(g_uiDll, "UICornerstone_BindComponentMap");
        auto freeRes = (UIFreeResFn)GetProcAddress(g_uiDll, "UICornerstone_FreeComponentResult");
        auto getStatus = (UIResIntFn)GetProcAddress(g_uiDll, "UICornerstone_ComponentResult_GetStatus");
        const char* pkg = R"({"format":"cornerstone.components","version":1,
          "meta":{"id":"fromsource.pkg","version":"1.0.0"},
          "components":{"Card":{"template":{"type":"panel",
            "rect":{"x":0,"y":0,"w":120,"h":40},
            "children":[{"type":"label","id":"t","caption":"FS",
              "rect":{"x":0,"y":0,"w":120,"h":40}}]}}}})";
        const char* map = R"({"format":"cornerstone.component-map","version":1,
          "bindings":[{"package":"fromsource.pkg","packageVersion":"1.0.0","map":{"Card":"FS_Card"}}]})";
        if (!loadPkg || !bindMap || !freeRes || !getStatus) {
            printf("FAIL: CR20261228001 exports missing\n"); fflush(stdout); return 1;
        }
        UIComponentResultHandle hp = loadPkg(g_inst, pkg, nullptr, nullptr);
        int okPkg = hp && getStatus(hp) == 1;
        if (hp) freeRes(hp);
        UIComponentResultHandle hm = bindMap(g_inst, map);
        int okMap = hm && getStatus(hm) == 1;
        if (hm) freeRes(hm);
        const char* lay = R"({"controls":[{"type":"FS_Card","id":"fsCard","rect":{"x":0,"y":0,"w":120,"h":40}}]})";
        if (!okPkg || !okMap || !uiLoadLayout || !uiLoadLayout(g_inst, lay)) {
            printf("FAIL: fromsource component package/map layout smoke\n"); fflush(stdout); return 1;
        }
        if (uiFindControl && !uiFindControl(g_inst, "fsCard")) {
            printf("FAIL: fromsource mapped package control not found\n"); fflush(stdout); return 1;
        }
        printf("OK: fromsource component package/map LoadLayout smoke\n"); fflush(stdout);
    }
    // CR20261229002：ListView header-height=0 JSON 布局 + C ABI 命中/程序化列宽冒烟
    {
        typedef int (*UIListViewHitFn)(UIInstance, void*, float, float);
        typedef int (*UIListViewBeginFn)(UIInstance, void*, int, float);
        typedef float (*UIListViewUpdateFn)(UIInstance, void*, float);
        typedef int (*UIListViewEndFn)(UIInstance, void*, int);
        auto hitDiv = (UIListViewHitFn)GetProcAddress(g_uiDll, "UICornerstone_ListViewHitTestColumnDivider");
        auto beginRz = (UIListViewBeginFn)GetProcAddress(g_uiDll, "UICornerstone_ListViewBeginColumnResize");
        auto updateRz = (UIListViewUpdateFn)GetProcAddress(g_uiDll, "UICornerstone_ListViewUpdateColumnResize");
        auto endRz = (UIListViewEndFn)GetProcAddress(g_uiDll, "UICornerstone_ListViewEndColumnResize");
        const char* lvLayout = R"({
          "controls":[{
            "type":"list-view","id":"fsLv","rect":{"x":0,"y":0,"w":260,"h":120},
            "header-height":0,
            "columns":[{"title":"A","width":100},{"title":"B","width":120}],
            "rows":[{"id":"r0","cells":[{"text":"a"},{"text":"b"}]}]
          }]
        })";
        if (!uiLoadLayout || !uiFindControl || !uiGetFloat || !hitDiv || !beginRz || !updateRz || !endRz ||
            !uiLoadLayout(g_inst, lvLayout)) {
            printf("FAIL: CR20261229002 fromsource layout/exports\n"); fflush(stdout); return 1;
        }
        void* lv = uiFindControl(g_inst, "fsLv");
        float hv = -1.f;
        if (!lv || uiGetFloat(g_inst, lv, "header-height", &hv) != 1 || hv != 0.f ||
            hitDiv(g_inst, lv, 100.f, 0.f) != -1 ||
            beginRz(g_inst, lv, 0, 100.f) != 1 ||
            std::fabs(updateRz(g_inst, lv, 130.f) - 130.f) > 0.01f ||
            endRz(g_inst, lv, 1) != 1) {
            printf("FAIL: CR20261229002 fromsource header-height=0 smoke (hv=%f)\n", hv); fflush(stdout); return 1;
        }
        printf("OK: fromsource JSON list-view header-height=0 / programmatic resize smoke\n"); fflush(stdout);
    }
    createAllControls();
    printf("Starting frame loop...\n"); fflush(stdout);

    ULONGLONG autoT0 = GetTickCount64();
    while (!uiIsQuit(g_inst)) {
        if (g_autoSec > 0 && (GetTickCount64() - autoT0) >= (ULONGLONG)g_autoSec * 1000) {
            UIEvent ue; memset(&ue, 0, sizeof(ue)); ue.type = UI_EVENT_WINDOW_CLOSE;
            uiPushUIEvent(g_inst, &ue);
        }
        doFrame();
        uiPresent(g_inst);
    }

    printf("Done, %d frames\n", g_frameCount); fflush(stdout);
    shutdownApp();
    printf("test_fromsource_%s: done\n", shortName);
    return 0;
}

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "auto=", 5) == 0) g_autoSec = atoi(argv[i] + 5);
    }
    return runTest(BACKEND_SHORT_NAME, BACKEND_DISPLAY_NAME);
}
