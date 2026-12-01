// CR20261126001：MenuItem 运行期 leadingControl（ContextMenu 直显配套）
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>

#include "Bench.h"
#include "CheckBox.h"
#include "ContextMenu.h"
#include "EditBox.h"
#include "Label.h"
#include "LeadingControlSlot.h"
#include "Menu.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "PropertyNames.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TreeView.h"
#include "UICornerstoneAPI.h"

using namespace std;

struct CR26001TestAccess {
    static LeadingControlSlot* slot(MenuItem& item) { return item.leading.get(); }
};

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

UIControlHandle borrowToDetached(UIInstance inst, UIControlHandle ctl) {
    if (!ctl) return nullptr;
    UICornerstone_RemoveChild(inst, UICornerstone_GetRoot(inst), ctl);
    return ctl;
}

UIControlHandle makeBorrowedCheckBox(UIInstance inst) {
    return borrowToDetached(inst, UICornerstone_CreateCheckBox(
        inst, "", 0.0f, 0.0f, 20.0f, 20.0f, 1.0f, 1.0f));
}

UIControlHandle makeBorrowedEditBox(UIInstance inst) {
    return borrowToDetached(inst, UICornerstone_CreateEditBox(
        inst, 0.0f, 0.0f, 80.0f, 24.0f, 1.0f, 1.0f));
}

UIControlHandle makeBorrowedPanel(UIInstance inst) {
    return borrowToDetached(inst, UICornerstone_CreatePanel(
        inst, 0.0f, 0.0f, 100.0f, 28.0f, 1.0f, 1.0f));
}

bool menuPanelRect(UIInstance inst, UIControlHandle menu, float& w, float& h) {
    float x = 0, y = 0;
    return UICornerstone_ContextMenuGetMenuPanelRect(inst, menu, &x, &y, &w, &h) != 0;
}

float getGap(UIInstance inst, UIControlHandle item, bool& ok) {
    float gap = -1.0f;
    ok = UICornerstone_GetFloat(inst, item, PropertyNames::kTreeItemLeadingGap, &gap) != 0;
    return gap;
}

void sendClick(Control* c, float x, float y) {
    auto down = make_shared<Event>(EventType::MouseDown);
    down->mouseButton.button = MouseButton::Left;
    down->mouseButton.x = x;
    down->mouseButton.y = y;
    c->handleEvent(down);
    auto up = make_shared<Event>(EventType::MouseUp);
    up->mouseButton.button = MouseButton::Left;
    up->mouseButton.x = x;
    up->mouseButton.y = y;
    c->handleEvent(up);
}

void runChecks() {
    // ── ContextMenu：挂载 / 读回 / 尺寸 / gap ──
    UIControlHandle menu = UICornerstone_CreateContextMenu(g_uiInstance, 100, 100, 10, 10, 1, 1);
    CHECK(menu != nullptr, "CreateContextMenu");
    UIControlHandle item1 = UICornerstone_ContextMenuAddItemEx(g_uiInstance, menu, "复制", "Ctrl+C");
    UIControlHandle item2 = UICornerstone_ContextMenuAddItemEx(g_uiInstance, menu, "打开", nullptr);
    CHECK(item1 && item2, "ContextMenuAddItemEx");

    UICornerstone_ContextMenuSyncSize(g_uiInstance, menu);
    float w0 = 0, h0 = 0;
    CHECK(menuPanelRect(g_uiInstance, menu, w0, h0), "menu panel rect baseline");
    float w1 = 0, h1 = 0;

    UIControlHandle cb1 = makeBorrowedCheckBox(g_uiInstance);
    UIControlHandle cb3 = nullptr;
    CHECK(cb1 != nullptr, "borrowed checkbox 1");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, cb1) == 1,
          "MenuItemSetLeadingControl attach");
    void* got = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, &got) == 1
          && got == reinterpret_cast<void*>(cb1), "GetPtr item-leading-control");

    bool gapOk = false;
    CHECK(getGap(g_uiInstance, item1, gapOk) == 6.0f && gapOk, "item-leading-gap default 6");
    CHECK(menuPanelRect(g_uiInstance, menu, w1, h1) && w1 > w0 + 1.0f,
          "menu panel width grows with slot");

    CHECK(UICornerstone_MenuItemSetLeadingGap(g_uiInstance, item1, 12.0f) == 1,
          "MenuItemSetLeadingGap set");
    CHECK(getGap(g_uiInstance, item1, gapOk) == 12.0f && gapOk, "item-leading-gap readback 12");
    float w2 = 0, h2 = 0;
    CHECK(menuPanelRect(g_uiInstance, menu, w2, h2) && w2 >= w1,
          "menu panel width includes gap");

    // ── 替换 / 旧槽 parent=nullptr / 同指针幂等 ──
    UIControlHandle cb2 = makeBorrowedCheckBox(g_uiInstance);
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, cb2) == 1,
          "replace leading");
    CHECK(reinterpret_cast<Control*>(cb1)->getParent() == nullptr,
          "old leading parent cleared");
    CHECK(reinterpret_cast<Control*>(cb2)->getParent() != nullptr,
          "new leading attached");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, cb2) == 1,
          "same pointer idempotent");

    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, nullptr) == 1,
          "clear leading");
    void* none = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, &none) == 0,
          "GetPtr after clear");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, cb2) == 1,
          "reattach after detach");

    // ── 通用属性路径与专用 ABI 一致；不能绕过父/实例校验 ──
    CHECK(UICornerstone_SetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, nullptr) == 1,
          "SetPtr clear");
    CHECK(UICornerstone_SetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, cb2) == 1,
          "SetPtr attach");
    CHECK(UICornerstone_GetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, &got) == 1
          && got == reinterpret_cast<void*>(cb2), "SetPtr/GetPtr consistency");

    UIControlHandle parented = UICornerstone_CreateCheckBox(
        g_uiInstance, "", 0, 0, 20, 20, 1, 1);   // 仍在 bench 根
    CHECK(parented != nullptr, "parented checkbox");
    CHECK(UICornerstone_SetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, parented) == 0,
          "SetPtr rejects already-parented leading");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, parented) == 0,
          "ABI rejects already-parented leading");
    CHECK(UICornerstone_SetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl,
          reinterpret_cast<void*>(static_cast<uintptr_t>(1))) == 0,
          "SetPtr rejects invalid leading handle");
    UICornerstone_DestroyControl(g_uiInstance, parented);

    CHECK(UICornerstone_MenuItemSetLeadingGap(g_uiInstance, item1, -1.0f) == 0,
          "negative gap rejected");
    CHECK(UICornerstone_MenuItemSetLeadingGap(g_uiInstance, item1,
          std::numeric_limits<float>::quiet_NaN()) == 0, "NaN gap rejected");
    CHECK(UICornerstone_MenuItemSetLeadingGap(g_uiInstance, item1,
          std::numeric_limits<float>::infinity()) == 0, "Inf gap rejected");
    CHECK(getGap(g_uiInstance, item1, gapOk) == 12.0f && gapOk,
          "invalid gap keeps previous value");

    // ── separator 拒绝 ──
    UIControlHandle sep = UICornerstone_CreateMenuItem(g_uiInstance, "sep", 1, 1, 1);
    CHECK(sep != nullptr, "CreateMenuItem separator");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, sep, cb2) == 0,
          "separator rejects leading");
    CHECK(UICornerstone_MenuItemSetLeadingGap(g_uiInstance, sep, 8.0f) == 0,
          "separator rejects gap");
    UICornerstone_DestroyControl(g_uiInstance, sep);

    // ── B2-R1a：dirty state（m_attached=false + parent==item） ──
    auto* itemImpl = dynamic_cast<MenuItem*>(static_cast<Control*>(item1));
    CHECK(itemImpl != nullptr, "item impl");
    if (itemImpl) {
        auto* slot = CR26001TestAccess::slot(*itemImpl);
        CHECK(slot && slot->isAttached(), "slot initially attached");
        if (slot) {
            slot->detachFrom(nullptr);   // 构造 dirty：parent 仍为 item，m_attached=false
            CHECK(!slot->isAttached() && reinterpret_cast<Control*>(cb2)->getParent() != nullptr,
                  "dirty state constructed");
            cb3 = makeBorrowedCheckBox(g_uiInstance);
            CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, cb3) == 1,
                  "replace from dirty state");
            CHECK(reinterpret_cast<Control*>(cb2)->getParent() == nullptr,
                  "dirty old slot removed by parent criterion");
            CHECK(reinterpret_cast<Control*>(cb3)->getParent() != nullptr,
                  "new slot attached after dirty replace");
        }
    }

    // ── P2：dirty state 下焦点在槽子树也要清理（parent=null） ──
    {
        UIControlHandle panel = makeBorrowedPanel(g_uiInstance);
        UIControlHandle edit = makeBorrowedEditBox(g_uiInstance);
        CHECK(panel && edit, "focus fixture");
        UICornerstone_AddChildControl(g_uiInstance, panel, edit);
        CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, panel) == 1,
              "attach panel leading");
        auto* editImpl = dynamic_cast<EditBox*>(static_cast<Control*>(edit));
        if (editImpl) {
            editImpl->setFocusable(true);
            editImpl->setFocused(true);
        }
        CHECK(editImpl && UICornerstone_Debug_IsControlFocused(g_uiInstance, edit) == 1,
              "focus child of leading");
        if (itemImpl) {
            auto* slot = CR26001TestAccess::slot(*itemImpl);
            if (slot) slot->detachFrom(nullptr);   // dirty + focus cleanup independent of parent
        }
        CHECK(UICornerstone_Debug_IsControlFocused(g_uiInstance, edit) == 0,
              "focus cleared on dirty detach");
        CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item1, nullptr) == 1,
              "clear panel leading");
        UICornerstone_DestroyControl(g_uiInstance, edit);
        UICornerstone_DestroyControl(g_uiInstance, panel);
    }

    // ── 点击槽：不触发 item onClick ──
    auto* menuImpl = dynamic_cast<ContextMenu*>(static_cast<Control*>(menu));
    int clicks = 0;
    if (itemImpl) itemImpl->setOnClick([&](shared_ptr<MenuItem>) { ++clicks; });
    if (menuImpl) {
        menuImpl->show(200.0f, 200.0f);
        menuImpl->draw();
    }
    if (itemImpl) {
        itemImpl->draw();
        auto lead = itemImpl->getLeadingControl();
        if (lead) {
            const SRect r = lead->getDrawRect();
            sendClick(itemImpl, r.left + r.width * 0.5f, r.top + r.height * 0.5f);
        }
    }
    CHECK(clicks == 0, "click leading does not fire item onClick");
    if (menuImpl) menuImpl->close();
    if (itemImpl) itemImpl->setOnClick(nullptr);

    // ── 销毁 ContextMenu：借用槽仍存活且 parent=nullptr ──
    UIControlHandle menu2 = UICornerstone_CreateContextMenu(g_uiInstance, 300, 300, 10, 10, 1, 1);
    UIControlHandle item3 = UICornerstone_ContextMenuAddItemEx(g_uiInstance, menu2, "Destroy", nullptr);
    UIControlHandle cb4 = makeBorrowedCheckBox(g_uiInstance);
    CHECK(menu2 && item3 && cb4, "destroy fixture");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, item3, cb4) == 1,
          "attach before destroy");
    UICornerstone_DestroyControl(g_uiInstance, menu2);
    // C ABI ContextMenu 由 popupPool 保活；显式移除池项以触发析构
    auto* menuCtrl = reinterpret_cast<Control*>(menu2);
    auto& pool = g_uiInstance->popupPool;
    pool.erase(std::remove_if(pool.begin(), pool.end(),
        [menuCtrl](const shared_ptr<Popup>& p) { return p.get() == menuCtrl; }), pool.end());
    CHECK(reinterpret_cast<Control*>(cb4)->getParent() == nullptr,
          "menu destroy clears borrowed leading parent");
    CHECK(UICornerstone_Debug_ValidateHandle(g_uiInstance, cb4) == 1,
          "borrowed leading survives menu destroy");
    UICornerstone_DestroyControl(g_uiInstance, cb4);

    // ── MenuBar 路径：先挂槽后 AddItem；MenuPanel 属性兼容 ──
    UIControlHandle bar = UICornerstone_CreateMenuBar(g_uiInstance, 0, 0, 400, 28, 1, 1);
    UIControlHandle panel = UICornerstone_CreateMenuPanel(g_uiInstance, 1, 1);
    UIControlHandle menuItem = UICornerstone_CreateMenuItem(g_uiInstance, "菜单项", 0, 1, 1);
    UIControlHandle cbMenu = makeBorrowedCheckBox(g_uiInstance);
    CHECK(bar && panel && menuItem && cbMenu, "menu bar fixture");
    CHECK(UICornerstone_MenuItemSetLeadingControl(g_uiInstance, menuItem, cbMenu) == 1,
          "MenuBar item leading before AddItem");
    UICornerstone_MenuPanelAddItem(g_uiInstance, panel, menuItem);
    UICornerstone_MenuBarAddMenu(g_uiInstance, bar, "文件", panel);
    CHECK(reinterpret_cast<Control*>(menuItem)->getParent() == reinterpret_cast<Control*>(panel),
          "MenuItem parent after MenuPanelAddItem");
    CHECK(UICornerstone_GetPtr(g_uiInstance, menuItem, PropertyNames::kTreeItemLeadingControl, &got) == 1
          && got == reinterpret_cast<void*>(cbMenu), "MenuBar item GetPtr");

    CHECK(UICornerstone_SetString(g_uiInstance, menuItem, PropertyNames::kTreeItemId, "mi") == 1,
          "set item-id");
    CHECK(UICornerstone_SetString(g_uiInstance, panel, PropertyNames::kTreeItemId, "mi") == 1,
          "set panel target id");
    UIControlHandle cbProp = makeBorrowedCheckBox(g_uiInstance);
    CHECK(UICornerstone_SetPtr(g_uiInstance, panel, PropertyNames::kTreeItemLeadingControl, cbProp) == 1,
          "MenuPanel property attach");
    CHECK(UICornerstone_GetPtr(g_uiInstance, panel, PropertyNames::kTreeItemLeadingControl, &got) == 1
          && got == reinterpret_cast<void*>(cbProp), "MenuPanel property GetPtr");
    CHECK(UICornerstone_SetFloat(g_uiInstance, menuItem, PropertyNames::kTreeItemLeadingGap, 9.0f) == 1,
          "MenuBar gap property");
    CHECK(getGap(g_uiInstance, menuItem, gapOk) == 9.0f && gapOk,
          "MenuBar gap property readback 9");
    CHECK(UICornerstone_SetFloat(g_uiInstance, panel, PropertyNames::kTreeItemLeadingGap, -1.0f) == 0,
          "MenuPanel negative gap returns 0");
    CHECK(UICornerstone_SetPtr(g_uiInstance, panel, PropertyNames::kTreeItemLeadingControl,
          reinterpret_cast<void*>(static_cast<uintptr_t>(1))) == 0,
          "MenuPanel SetPtr value precheck");
    CHECK(UICornerstone_SetPtr(g_uiInstance, panel, PropertyNames::kTreeItemLeadingControl, nullptr) == 1,
          "MenuPanel property clear");

    // ── T24：TreeView item-leading-control value 预校验回归 ──
    UIControlHandle tree = UICornerstone_CreateTreeView(g_uiInstance, 0, 0, 300, 200, 1, 1);
    CHECK(tree != nullptr, "CreateTreeView");
    UICornerstone_TreeViewAddNode(g_uiInstance, tree, "", "n1", "节点", 1);
    UICornerstone_SetString(g_uiInstance, tree, PropertyNames::kTreeItemId, "n1");
    UIControlHandle cbTree = makeBorrowedCheckBox(g_uiInstance);
    CHECK(UICornerstone_SetPtr(g_uiInstance, tree, PropertyNames::kTreeItemLeadingControl, cbTree) == 1,
          "TreeView same-instance leading attach");
    CHECK(UICornerstone_GetPtr(g_uiInstance, tree, PropertyNames::kTreeItemLeadingControl, &got) == 1
          && got == reinterpret_cast<void*>(cbTree), "TreeView leading GetPtr");

    CHECK(UICornerstone_SetPtr(g_uiInstance, tree, PropertyNames::kTreeItemLeadingControl,
          reinterpret_cast<void*>(static_cast<uintptr_t>(1))) == 0,
          "TreeView invalid leading rejected");

    // ── Parser 声明式槽：运行期替换/解除 ──
    UICornerstone_SetPtr(g_uiInstance, tree, PropertyNames::kTreeItemLeadingControl, nullptr);
    UICornerstone_MenuItemSetLeadingControl(g_uiInstance, menuItem, nullptr);
    UICornerstone_SetPtr(g_uiInstance, item1, PropertyNames::kTreeItemLeadingControl, nullptr);
    if (cb3) UICornerstone_DestroyControl(g_uiInstance, cb3);
    if (cb2) UICornerstone_DestroyControl(g_uiInstance, cb2);
    if (cb1) UICornerstone_DestroyControl(g_uiInstance, cb1);
    if (cbMenu) UICornerstone_DestroyControl(g_uiInstance, cbMenu);
    if (cbProp) UICornerstone_DestroyControl(g_uiInstance, cbProp);
    if (cbTree) UICornerstone_DestroyControl(g_uiInstance, cbTree);

    const char* layout = R"({"controls":[{"type":"context-menu","id":"ctx","items":[{"caption":"Decl","leadingControl":{"type":"check-box","id":"declLead","checked":true}}]}]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "declarative context-menu layout");
    UIControlHandle ctx = UICornerstone_FindControl(g_uiInstance, "ctx");
    auto* ctxImpl = dynamic_cast<ContextMenu*>(static_cast<Control*>(ctx));
    CHECK(ctx && ctxImpl, "declarative context-menu found");
    if (ctxImpl && ctxImpl->getMenuPanel() && !ctxImpl->getMenuPanel()->getItems().empty()) {
        auto declItem = ctxImpl->getMenuPanel()->getItems()[0];
        CHECK(declItem->getLeadingControl() != nullptr, "declarative item leading parsed");
        UIControlHandle cbDecl = makeBorrowedCheckBox(g_uiInstance);
        CHECK(declItem->trySetBorrowedLeadingControl(reinterpret_cast<Control*>(cbDecl), nullptr),
              "declarative item runtime replace");
        CHECK(declItem->getLeadingControl().get() == reinterpret_cast<Control*>(cbDecl),
              "declarative item leading after replace");
        CHECK(declItem->trySetBorrowedLeadingControl(nullptr, nullptr),
              "declarative item runtime clear");
        if (cbDecl) UICornerstone_DestroyControl(g_uiInstance, cbDecl);
    }

    printf("---- CR20261126001 menu item leading: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class MenuItemLeadingApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_menu_item_leading");
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

int main(int argc, char* argv[]) {
    return TestRunMain<MenuItemLeadingApp>(argc, argv);
}
