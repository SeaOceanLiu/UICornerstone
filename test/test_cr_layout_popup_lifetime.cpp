// CR20261211001：布局 Popup 族生命周期保活/重载/显式销毁
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "ContextMenu.h"
#include "ControlBase.h"
#include "FocusManager.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

int g_frame = 0;
bool g_done = false;

static const char* kPanel = R"({"type":"panel","id":"root","rect":{"x":0,"y":0,"w":400,"h":300}})";
static const char* kDialog = R"({"type":"dialog","id":"dlgL","rect":{"x":0,"y":0,"w":320,"h":180},"confirm-button":{"text":"OK"},"cancel-button":{"text":"Cancel"}})";
static const char* kPopup = R"({"type":"popup","id":"popL","rect":{"x":0,"y":0,"w":240,"h":140}})";
static const char* kConfirm = R"({"type":"confirm-popup","id":"cpL","rect":{"x":0,"y":0,"w":240,"h":140}})";
static const char* kContext = R"({"type":"context-menu","id":"cmL","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"Copy"},{"caption":"Paste"}]})";
static const char* kChildDialog = R"({"type":"dialog","id":"dlgChild","rect":{"x":10,"y":10,"w":240,"h":140},"confirm-button":{"text":"OK"},"cancel-button":{"text":"Cancel"}})";

static string layoutDialog() {
    return string("{\"controls\":[") + kDialog + "," + kPanel + "]}";
}

static string layoutDialogsArray() {
    return string("{\"controls\":[") + kPanel + "],\"dialogs\":[" + kDialog + "]}";
}

static string layoutRootWithChildDialog() {
    return string("{\"controls\":[{\"type\":\"panel\",\"id\":\"root\",\"rect\":{\"x\":0,\"y\":0,\"w\":400,\"h\":300},\"children\":[") +
           kChildDialog + "]}]}";
}

static string layoutRootWithNestedPanelDialog() {
    return string("{\"controls\":[{\"type\":\"panel\",\"id\":\"root\",\"rect\":{\"x\":0,\"y\":0,\"w\":400,\"h\":300},\"children\":["
                  "{\"type\":\"panel\",\"id\":\"sub\",\"rect\":{\"x\":0,\"y\":0,\"w\":300,\"h\":200},\"children\":[") +
           kChildDialog + "]}]}]}";
}

static string layoutHostWithEmbeddedMenu() {
    return R"({"controls":[{"type":"panel","id":"root","rect":{"x":0,"y":0,"w":400,"h":300},"children":[
        {"type":"label","id":"cmHost","rect":{"x":20,"y":20,"w":200,"h":40},"caption":"right click",
         "context-menu":{"items":[{"caption":"Copy"},{"caption":"Paste"}]}}]}]})";
}

static shared_ptr<ContextMenu> embeddedMenu(UIControlHandle host) {
    auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(host));
    return impl ? impl->getContextMenu() : nullptr;
}

static UIControlHandle hFor(const char* id) {
    return UICornerstone_FindControl(g_uiInstance, id);
}

static bool idEquals(UIControlHandle h, const char* id) {
    const char* got = UICornerstone_GetControlId(g_uiInstance, h);
    return got && strcmp(got, id) == 0;
}

static void closeVisible(UIControlHandle h) {
    if (h) UICornerstone_SetBool(g_uiInstance, h, "visible", 0);
}

static void pushKey(int code) {
    UIEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_KEY_DOWN;
    UI_EVENT_KEY_CODE(&ev) = code;
    UICornerstone_PushUIEvent(g_uiInstance, &ev);
    UICornerstone_ProcessEvents(g_uiInstance);
}

static void runChecks() {
    // L1：controls 路径 Dialog close/reopen，句柄保持
    {
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialog().c_str()) == 1,
              "L1 load dialog controls");
        UIControlHandle h = hFor("dlgL");
        CHECK(h != nullptr, "L1 dialog found");
        if (h) {
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L1 open");
            closeVisible(h);
            CHECK(idEquals(h, "dlgL"), "L1 handle valid after close");
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L1 reopen");
            closeVisible(h);
        }
    }

    // L2：controls 路径 Popup / ConfirmPopup
    {
        string json = string("{\"controls\":[") + kPopup + "," + kConfirm + "," + kPanel + "]}";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, json.c_str()) == 1, "L2 load popup family");
        for (const char* id : {"popL", "cpL"}) {
            UIControlHandle h = hFor(id);
            CHECK(h != nullptr, "L2 popup found");
            if (!h) continue;
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L2 open");
            closeVisible(h);
            CHECK(idEquals(h, id), "L2 handle valid after close");
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L2 reopen");
            closeVisible(h);
        }
    }

    // L2b：controls 顶层独立 ContextMenu
    {
        string json = string("{\"controls\":[") + kContext + "," + kPanel + "]}";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, json.c_str()) == 1, "L2b load context menu");
        UIControlHandle h = hFor("cmL");
        CHECK(h != nullptr, "L2b context menu found");
        if (h) {
            CHECK(UICornerstone_ContextMenuShow(g_uiInstance, h, 100, 100) == 1, "L2b show");
            UICornerstone_ProcessEvents(g_uiInstance);
            CHECK(UICornerstone_ContextMenuClose(g_uiInstance, h) == 1, "L2b close");
            CHECK(idEquals(h, "cmL"), "L2b handle valid after close");
            CHECK(UICornerstone_ContextMenuShow(g_uiInstance, h, 120, 120) == 1, "L2b show again");
            UICornerstone_ContextMenuClose(g_uiInstance, h);
        }
    }

    // L2c：控件 contextMenu 属性的内嵌菜单，show 后 reload
    {
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutHostWithEmbeddedMenu().c_str()) == 1,
              "L2c load embedded context menu");
        UIControlHandle host = hFor("cmHost");
        auto menu = embeddedMenu(host);
        CHECK(host && menu, "L2c embedded menu found");
        if (menu) {
            auto mh = reinterpret_cast<UIControlHandle>(menu.get());
            menu->show(100, 100);
            CHECK(menu->isPopupVisible(), "L2c embedded menu show");
            CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialogsArray().c_str()) == 1,
                  "L2c reload with visible embedded menu");
            CHECK(UICornerstone_Debug_ValidateHandle(g_uiInstance, mh) == 0,
                  "L2c old embedded menu detached after reload");
            pushKey(27);
            pushKey(9);
            CHECK(g_uiInstance->focusManager &&
                      g_uiInstance->focusManager->getCurrentFocused() == nullptr,
                  "L2c focus clear after embedded menu reload");
        }
    }

    // L3：dialogs 数组路径
    {
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialogsArray().c_str()) == 1,
              "L3 load dialogs array");
        UIControlHandle h = hFor("dlgL");
        CHECK(h != nullptr, "L3 dialog found");
        if (h) {
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L3 open");
            closeVisible(h);
            CHECK(idEquals(h, "dlgL"), "L3 handle valid after close");
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L3 reopen");
            closeVisible(h);
        }
    }

    // L4：ESC 触发 cancel action，action 内 close
    {
        auto action = [](UIControlHandle ctl, void*) {
            if (ctl) UICornerstone_SetBool(g_uiInstance, ctl, "visible", 0);
        };
        UICornerstone_RegisterAction(g_uiInstance, "onCancelClose", action, nullptr);
        string json = R"({"controls":[{"type":"dialog","id":"dlgCb","rect":{"x":0,"y":0,"w":320,"h":180},"events":{"onCancel":"onCancelClose"}},{"type":"panel","id":"root","rect":{"x":0,"y":0,"w":400,"h":300}}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, json.c_str()) == 1, "L4 load callback dialog");
        UIControlHandle h = hFor("dlgCb");
        CHECK(h != nullptr, "L4 dialog found");
        if (h) {
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "visible", 1) == 1, "L4 open");
            pushKey(27);   // Escape
            CHECK(idEquals(h, "dlgCb"), "L4 handle valid after callback close");
            closeVisible(h);
        }
    }

    // L5：close 后 DestroyControl；L5b/L5c root 子树
    {
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialog().c_str()) == 1, "L5 load");
        UIControlHandle h = hFor("dlgL");
        CHECK(h != nullptr, "L5 dialog found");
        if (h) {
            closeVisible(h);
            UICornerstone_DestroyControl(g_uiInstance, h);
            CHECK(hFor("dlgL") == nullptr, "L5 id removed after destroy");
            CHECK(!idEquals(h, "dlgL"), "L5 stale handle safely invalid");
        }

        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutRootWithChildDialog().c_str()) == 1,
              "L5b load root with child dialog");
        UIControlHandle root = hFor("root");
        UIControlHandle child = hFor("dlgChild");
        CHECK(root && child, "L5b root/child found");
        if (root && child) {
            UICornerstone_DestroyControl(g_uiInstance, child);
            CHECK(hFor("dlgChild") == nullptr, "L5b child popup id removed");
            CHECK(hFor("root") != nullptr, "L5b root remains");
            UICornerstone_DestroyControl(g_uiInstance, root);
        }

        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutRootWithChildDialog().c_str()) == 1,
              "L5c load root with child dialog");
        root = hFor("root");
        child = hFor("dlgChild");
        CHECK(root && child, "L5c root/child found");
        if (root && child) {
            UICornerstone_DestroyControl(g_uiInstance, root);
            CHECK(hFor("root") == nullptr && hFor("dlgChild") == nullptr,
                  "L5c root subtree ids removed");
            CHECK(!idEquals(child, "dlgChild"), "L5c child stale handle safely invalid");
        }

        // L5d：销毁包含 Popup 的 Panel 子树
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutRootWithNestedPanelDialog().c_str()) == 1,
              "L5d load nested panel popup");
        UIControlHandle sub = hFor("sub");
        UIControlHandle deep = hFor("dlgChild");
        CHECK(sub && deep, "L5d sub/deep popup found");
        if (sub && deep) {
            UICornerstone_DestroyControl(g_uiInstance, sub);
            CHECK(hFor("sub") == nullptr && hFor("dlgChild") == nullptr,
                  "L5d nested subtree popup ids removed");
            CHECK(hFor("root") != nullptr, "L5d sibling root remains");
            UICornerstone_DestroyControl(g_uiInstance, hFor("root"));
        }

        // L5e：销毁包含 visible 内嵌 ContextMenu 的 root
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutHostWithEmbeddedMenu().c_str()) == 1,
              "L5e load embedded menu root");
        UIControlHandle host = hFor("cmHost");
        auto menu = embeddedMenu(host);
        CHECK(host && menu, "L5e host/menu found");
        if (host && menu) {
            auto mh = reinterpret_cast<UIControlHandle>(menu.get());
            menu->show(100, 100);
            CHECK(menu->isPopupVisible(), "L5e embedded menu visible");
            UIControlHandle root = hFor("root");
            if (root) UICornerstone_DestroyControl(g_uiInstance, root);
            CHECK(hFor("root") == nullptr && hFor("cmHost") == nullptr,
                  "L5e root/host ids removed");
            CHECK(UICornerstone_Debug_ValidateHandle(g_uiInstance, mh) == 0,
                  "L5e embedded menu handle invalid after root destroy");
        }
    }

    // L6：重复 LoadLayout；L6b 解析失败保留旧布局；L6c visible reload/focus；L6d menuPool
    {
        UIControlHandle manualPanel = UICornerstone_CreateMenuPanel(g_uiInstance, 1.0f, 1.0f);
        CHECK(manualPanel != nullptr, "L6d manual menu panel created");

        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialog().c_str()) == 1, "L6 first load");
        UIControlHandle first = hFor("dlgL");
        CHECK(first != nullptr, "L6 first dialog");
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialog().c_str()) == 1, "L6 second load");
        UIControlHandle second = hFor("dlgL");
        CHECK(second != nullptr && second != first, "L6 id rebound to new layout");
        CHECK(!idEquals(first, "dlgL"), "L6 old handle safely invalid");

        CHECK(UICornerstone_LoadLayout(g_uiInstance, "{ invalid") == 0, "L6b parse failure");
        CHECK(hFor("dlgL") == second, "L6b old dialog survives parse failure");
        if (second) {
            CHECK(UICornerstone_SetBool(g_uiInstance, second, "visible", 1) == 1,
                  "L6b old dialog opens after parse failure");
            closeVisible(second);
        }

        if (second) {
            UIControlHandle edit = UICornerstone_CreateEditBox(g_uiInstance, 20, 20, 200, 28, 1.0f, 1.0f);
            CHECK(edit != nullptr, "L6c content edit created");
            if (edit) {
                CHECK(UICornerstone_SetPtr(g_uiInstance, second, "content", edit) == 1,
                      "L6c dialog content set");
            }
            CHECK(UICornerstone_SetBool(g_uiInstance, second, "visible", 1) == 1,
                  "L6c visible reload open");
            CHECK(g_uiInstance->focusManager &&
                      g_uiInstance->focusManager->getCurrentFocused() != nullptr,
                  "L6c focus exists before reload");
            CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialogsArray().c_str()) == 1,
                  "L6c visible reload");
            CHECK(!g_uiInstance->focusManager ||
                      g_uiInstance->focusManager->getCurrentFocused() == nullptr,
                  "L6c focus cleared after visible reload");
            pushKey(27);
            pushKey(9);
            CHECK(hFor("dlgL") != nullptr, "L6c new dialog handle after visible reload");
        }

        CHECK(UICornerstone_Debug_ValidateHandle(g_uiInstance, manualPanel) == 1,
              "L6d manual menu panel survives reload");
        UICornerstone_DestroyControl(g_uiInstance, manualPanel);

        // L6e：可见内嵌菜单 reload 后焦点/边界清理
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutHostWithEmbeddedMenu().c_str()) == 1,
              "L6e load embedded menu");
        UIControlHandle host = hFor("cmHost");
        auto menu = embeddedMenu(host);
        CHECK(host && menu, "L6e embedded menu found");
        if (menu) {
            auto mh = reinterpret_cast<UIControlHandle>(menu.get());
            menu->show(100, 100);
            CHECK(menu->isPopupVisible(), "L6e embedded menu visible");
            CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutDialogsArray().c_str()) == 1,
                  "L6e reload with visible embedded menu");
            CHECK(g_uiInstance->focusManager &&
                      g_uiInstance->focusManager->getCurrentFocused() == nullptr,
                  "L6e focus clear after embedded menu reload");
            pushKey(27);
            pushKey(9);
        }
    }

    printf("== CR20261211001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class Cr11001App : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_layout_popup_lifetime");
        BENCH->setOnInitial([](shared_ptr<Bench>) {});
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
        ++g_frame;
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(24, 24, 28));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<Cr11001App, 800, 600>(argc, argv);
}
