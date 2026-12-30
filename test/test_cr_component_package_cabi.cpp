// CR20261228001：实例级组件包/映射表独立 C ABI 测试（DLL 动态解析，支持 auto=<秒>）
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include "../../include/UICornerstoneAPI.h"

extern "C" UIBackendCallbacks* GetUIBackendCallbacks(void);

typedef UIInstance (*UICreateInstanceFn)(const UIBackendCallbacks*, const UIInstanceConfig*);
typedef void       (*UIDestroyInstanceFn)(UIInstance);
typedef UIInstance (*UICreateViewportFn)(UIInstance, UIRect);
typedef int        (*UILoadLayoutFn)(UIInstance, const char*);
typedef UIControlHandle (*UIFindControlFn)(UIInstance, const char*);
typedef void       (*UIProcessEventsFn)(UIInstance);
typedef void       (*UIUpdateFn)(UIInstance, double);
typedef void       (*UIClearFn)(UIInstance);
typedef void       (*UIRenderFn)(UIInstance);
typedef void       (*UIPresentFn)(UIInstance);
typedef int        (*UIIsQuitRequestedFn)(UIInstance);
typedef void       (*UIPushUIEventFn)(UIInstance, const UIEvent*);
typedef UIComponentResultHandle (*UILoadPackageFn)(UIInstance, const char*, const char*, const char*);
typedef UIComponentResultHandle (*UILoadPackageFileFn)(UIInstance, const char*, const char*, const char*);
typedef UIComponentResultHandle (*UIBindMapFn)(UIInstance, const char*);
typedef UIComponentResultHandle (*UIBindMapFileFn)(UIInstance, const char*);
typedef void (*UIFreeResultFn)(UIComponentResultHandle);
typedef int (*UIGetStatusFn)(UIComponentResultHandle);
typedef int (*UIGetCodeFn)(UIComponentResultHandle);
typedef int (*UIGetIdemFn)(UIComponentResultHandle);
typedef const char* (*UIGetStrFn)(UIComponentResultHandle, int);
typedef int (*UIGetBindCountFn)(UIComponentResultHandle);
typedef const UIComponentBindingInfo* (*UIGetBindFn)(UIComponentResultHandle, int);
typedef int (*UIGetDiagCountFn)(UIComponentResultHandle);
typedef const UIComponentDiagnostic* (*UIGetDiagFn)(UIComponentResultHandle, int);

static UICreateInstanceFn uiCreateInstance = nullptr;
static UIDestroyInstanceFn uiDestroyInstance = nullptr;
static UICreateViewportFn uiCreateViewport = nullptr;
static UILoadLayoutFn uiLoadLayout = nullptr;
static UIFindControlFn uiFindControl = nullptr;
static UIProcessEventsFn uiProcessEvents = nullptr;
static UIUpdateFn uiUpdate = nullptr;
static UIClearFn uiClear = nullptr;
static UIRenderFn uiRender = nullptr;
static UIPresentFn uiPresent = nullptr;
static UIIsQuitRequestedFn uiIsQuitRequested = nullptr;
static UIPushUIEventFn uiPushUIEvent = nullptr;
static UILoadPackageFn uiLoadPackage = nullptr;
static UILoadPackageFileFn uiLoadPackageFile = nullptr;
static UIBindMapFn uiBindMap = nullptr;
static UIBindMapFileFn uiBindMapFile = nullptr;
static UIFreeResultFn uiFreeResult = nullptr;
static UIGetStatusFn uiGetStatus = nullptr;
static UIGetCodeFn uiGetCode = nullptr;
static UIGetIdemFn uiGetIdem = nullptr;
static UIGetStrFn uiGetStr = nullptr;
static UIGetBindCountFn uiGetBindCount = nullptr;
static UIGetBindFn uiGetBind = nullptr;
static UIGetDiagCountFn uiGetDiagCount = nullptr;
static UIGetDiagFn uiGetDiag = nullptr;

static HMODULE g_dll = nullptr;
static UIInstance g_inst = nullptr;
static int g_autoSec = 0;
static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (cond) { ++g_pass; printf("PASS: %s\n", msg); } \
    else { ++g_fail; printf("FAIL: %s\n", msg); } \
    fflush(stdout); \
} while (0)

static bool resolveAll(HMODULE dll) {
#define R(var, sym) *(void**)&ui##var = (void*)GetProcAddress(dll, "UICornerstone_" #sym)
    R(CreateInstance, CreateInstance); R(DestroyInstance, DestroyInstance); R(CreateViewport, CreateViewport);
    R(LoadLayout, LoadLayout); R(FindControl, FindControl); R(ProcessEvents, ProcessEvents);
    R(Update, Update); R(Clear, Clear); R(Render, Render); R(Present, Present);
    R(IsQuitRequested, IsQuitRequested); R(PushUIEvent, PushUIEvent);
    R(LoadPackage, LoadComponentPackage); R(LoadPackageFile, LoadComponentPackageFromFile);
    R(BindMap, BindComponentMap); R(BindMapFile, BindComponentMapFromFile);
    R(FreeResult, FreeComponentResult);
    R(GetStatus, ComponentResult_GetStatus); R(GetCode, ComponentResult_GetErrorCode);
    R(GetIdem, ComponentResult_GetIdempotent); R(GetStr, ComponentResult_GetString);
    R(GetBindCount, ComponentResult_GetBindingCount); R(GetBind, ComponentResult_GetBinding);
    R(GetDiagCount, ComponentResult_GetDiagnosticCount); R(GetDiag, ComponentResult_GetDiagnostic);
#undef R
    return uiCreateInstance && uiDestroyInstance && uiCreateViewport &&
           uiLoadLayout && uiFindControl && uiProcessEvents && uiUpdate &&
           uiClear && uiRender && uiPresent && uiIsQuitRequested && uiPushUIEvent &&
           uiLoadPackage && uiLoadPackageFile && uiBindMap && uiBindMapFile &&
           uiFreeResult && uiGetStatus && uiGetCode && uiGetIdem && uiGetStr &&
           uiGetBindCount && uiGetBind && uiGetDiagCount && uiGetDiag;
}

static const char* kPkgA = R"JSON({
 "format":"cornerstone.components","version":1,
 "meta":{"id":"cabi.pkg","version":"1.0.0"},
 "components":{
  "Badge":{
   "props":{"text":{"type":"string","default":"Badge"}},
   "parts":{"txt":{"id":"txt","schema":"label","include":["caption"]}},
   "template":{"type":"panel","rect":{"x":0,"y":0,"w":120,"h":30},
    "children":[{"type":"label","id":"txt","caption":"{{text}}",
      "rect":{"x":0,"y":0,"w":120,"h":30}}]}
  },
  "Card":{
   "template":{"type":"panel","rect":{"x":0,"y":0,"w":240,"h":50},
    "children":[{"type":"Badge","id":"badge","text":"Card","rect":{"x":0,"y":0,"w":240,"h":50}}]}
  }
 }
})JSON";

static const char* kMap = R"JSON({
 "format":"cornerstone.component-map","version":1,
 "bindings":[{"package":"cabi.pkg","packageVersion":"1.0.0",
   "map":{"Card":"App_Card","Badge":"App_Badge"}}]
})JSON";

static const char* kLayout = R"JSON({
 "controls":[
  {"type":"App_Card","id":"c1","rect":{"x":0,"y":0,"w":240,"h":50}},
  {"type":"Badge","id":"b1","rect":{"x":0,"y":60,"w":120,"h":30}}
 ]
})JSON";

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "auto=", 5) == 0) g_autoSec = std::atoi(argv[i] + 5);
        else printf("WARN: unknown argument ignored: %s\n", argv[i]);
    }
    printf("=== test_cr_component_package_cabi ===\n");
    g_dll = LoadLibraryA("UICornerstone.dll");
    if (!g_dll) { printf("FAIL: LoadLibrary(UICornerstone.dll)\n"); return 1; }
    if (!resolveAll(g_dll)) { printf("FAIL: missing exports\n"); FreeLibrary(g_dll); return 1; }
    UIBackendCallbacks* callbacks = GetUIBackendCallbacks();
    if (!callbacks) { printf("FAIL: GetUIBackendCallbacks\n"); FreeLibrary(g_dll); return 1; }
    UIInstanceConfig cfg = UI_INSTANCE_CONFIG_DEFAULT;
    cfg.windowTitle = "test_cr_component_package_cabi";
    cfg.windowWidth = 640;
    cfg.windowHeight = 400;
    g_inst = uiCreateInstance(callbacks, &cfg);
    if (!g_inst) { printf("FAIL: CreateInstance\n"); FreeLibrary(g_dll); return 1; }

    // package load / result accessors / idempotent
    UIComponentResultHandle h = uiLoadPackage(g_inst, kPkgA, nullptr, nullptr);
    CHECK(h && uiGetStatus(h) == 1 && uiGetCode(h) == 0 && uiGetIdem(h) == 0,
          "CABI package load success");
    CHECK(std::string(uiGetStr(h, UI_COMPONENT_RESULT_PACKAGE)) == "cabi.pkg" &&
          std::string(uiGetStr(h, UI_COMPONENT_RESULT_PACKAGE_VERSION)) == "1.0.0" &&
          std::strlen(uiGetStr(h, UI_COMPONENT_RESULT_CONTENT_HASH)) == 64,
          "CABI result effective identity/hash");
    CHECK(uiGetBindCount(h) == 2 && uiGetBind(h, 0) && uiGetBind(h, 1) &&
          std::string(uiGetBind(h, 0)->targetName) == "Badge" &&
          std::string(uiGetBind(h, 1)->targetName) == "Card" &&
          uiGetBind(h, 0)->isDefault == 1,
          "CABI default binding report");
    uiFreeResult(h);
    h = uiLoadPackage(g_inst, kPkgA, nullptr, nullptr);
    CHECK(h && uiGetStatus(h) == 1 && uiGetIdem(h) == 1 &&
          uiGetBindCount(h) == 0 && uiGetDiagCount(h) == 0,
          "CABI idempotent repeat empty added");
    uiFreeResult(h);

    // map alias + layout
    h = uiBindMap(g_inst, kMap);
    CHECK(h && uiGetStatus(h) == 1 && uiGetBindCount(h) == 2,
          "CABI map bind success");
    uiFreeResult(h);
    CHECK(uiLoadLayout(g_inst, kLayout) == 1, "CABI layout load");
    CHECK(uiFindControl(g_inst, "c1") != nullptr &&
          uiFindControl(g_inst, "c1__badge__txt") != nullptr &&
          uiFindControl(g_inst, "b1__txt") != nullptr,
          "CABI layout resolves mapped alias and default binding");

    // failure diagnostics + duplicate key + NULL safe
    const char* badDup = R"({"format":"cornerstone.components","version":1,"meta":{"id":"x","version":"1"},"components":{"A":{"template":{"type":"panel"}},"A":{"template":{"type":"panel"}}}})";
    h = uiLoadPackage(g_inst, badDup, nullptr, nullptr);
    CHECK(h && uiGetStatus(h) == 0 &&
          uiGetCode(h) == UI_COMPONENT_ERR_JSON_DUPLICATE_KEY &&
          uiGetDiagCount(h) >= 1 && uiGetDiag(h, 0) &&
          uiGetDiag(h, 0)->severity == UI_COMPONENT_DIAG_ERROR &&
          std::string(uiGetStr(h, UI_COMPONENT_RESULT_PACKAGE)) == "",
          "CABI duplicate key failure diagnostics");
    uiFreeResult(h);
    CHECK(uiGetStatus(nullptr) == 0 && uiGetStr(nullptr, 0) == nullptr &&
          uiGetBind(nullptr, 0) == nullptr && uiGetDiag(nullptr, 0) == nullptr,
          "CABI NULL result accessors safe");
    uiFreeResult(nullptr);

    // file API
    {
        const char* path = "cr20261228001_cabi_tmp.ccomp.json";
        FILE* f = std::fopen(path, "wb");
        if (f) { std::fwrite(kPkgA, 1, std::strlen(kPkgA), f); std::fclose(f); }
        h = uiLoadPackageFile(g_inst, path, nullptr, nullptr);
        CHECK(h && uiGetStatus(h) == 1 &&
              std::string(uiGetStr(h, UI_COMPONENT_RESULT_PACKAGE)) == "cabi.pkg",
              "CABI package FromFile (same key idempotent)");
        uiFreeResult(h);
        std::remove(path);
        h = uiLoadPackageFile(g_inst, "missing_cabi_xyz.json", nullptr, nullptr);
        CHECK(h && uiGetStatus(h) == 0 && uiGetCode(h) == UI_COMPONENT_ERR_IO,
              "CABI FromFile missing -> IO");
        uiFreeResult(h);
        const char* mapPath = "cr20261228001_cabi_tmp.ccompmap.json";
        FILE* mf = std::fopen(mapPath, "wb");
        if (mf) { std::fwrite(kMap, 1, std::strlen(kMap), mf); std::fclose(mf); }
        h = uiBindMapFile(g_inst, mapPath);
        CHECK(h && uiGetStatus(h) == 1 && uiGetIdem(h) == 1 && uiGetBindCount(h) == 0,
              "CABI map FromFile (same map idempotent)");
        uiFreeResult(h);
        std::remove(mapPath);
        h = uiBindMapFile(g_inst, "missing_cabi_map_xyz.json");
        CHECK(h && uiGetStatus(h) == 0 && uiGetCode(h) == UI_COMPONENT_ERR_IO,
              "CABI map FromFile missing -> IO");
        uiFreeResult(h);
    }

    // thread restriction
    {
        UIComponentResultHandle th = nullptr;
        std::thread t([&]() { th = uiLoadPackage(g_inst, kPkgA, nullptr, nullptr); });
        t.join();
        CHECK(th && uiGetStatus(th) == 0 &&
              uiGetCode(th) == UI_COMPONENT_ERR_WRONG_THREAD,
              "CABI non-UI thread rejected");
        uiFreeResult(th);
    }

    // viewport isolation
    {
        UIRect rect{0, 0, 320, 200};
        UIInstance vp = uiCreateViewport(g_inst, rect);
        CHECK(vp != nullptr, "CABI create viewport");
        if (vp) {
            const char* lay = R"({"controls":[{"type":"Card","id":"vpc","rect":{"x":0,"y":0,"w":100,"h":30}}]})";
            uiLoadLayout(vp, lay);
            CHECK(uiFindControl(vp, "vpc") == nullptr,
                  "CABI viewport no package inheritance");
            UIComponentResultHandle hvp = uiLoadPackage(vp, kPkgA, nullptr, nullptr);
            CHECK(hvp && uiGetStatus(hvp) == 1, "CABI viewport own package load");
            uiFreeResult(hvp);
            uiLoadLayout(vp, lay);
            CHECK(uiFindControl(vp, "vpc") != nullptr,
                  "CABI viewport own binding resolves");
        }
    }

    printf("== test_cr_component_package_cabi: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);

    ULONGLONG t0 = GetTickCount64();
    while (!uiIsQuitRequested(g_inst)) {
        if (g_autoSec > 0 && (GetTickCount64() - t0) >= (ULONGLONG)g_autoSec * 1000) {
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
    FreeLibrary(g_dll);
    g_dll = nullptr;
    return g_fail ? 1 : 0;
}
