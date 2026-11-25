// CR20261121001：声明式槽控件标准加载器
#include <cstdio>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "Button.h"
#include "CheckBox.h"
#include "ContextMenu.h"
#include "PlatformUtils.h"
#include "EditBox.h"
#include "Label.h"
#include "LayoutParser.h"
#include "ListView.h"
#include "Menu.h"
#include "StatusBar.h"
#include "TabControl.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TextRenderer.h"
#include "TreeView.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;
int g_statusClicks = 0;

void sendMouseEvent(Control* ctl, EventType type, float x, float y) {
    if (!ctl) return;
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) {
        ev->mousePos.x = x;
        ev->mousePos.y = y;
    } else {
        ev->mouseButton.button = MouseButton::Left;
        ev->mouseButton.x = x;
        ev->mouseButton.y = y;
    }
    ctl->handleEvent(ev);
}

void sendClick(Control* ctl, float x, float y) {
    sendMouseEvent(ctl, EventType::MouseDown, x, y);
    sendMouseEvent(ctl, EventType::MouseUp, x, y);
}

// 测试用 TextRenderer 代理：记录指定文本的绘制 x（其余调用全部转发真实 renderer）
class RecordingTextRenderer : public TextRenderer {
public:
    TextRenderer* real = nullptr;
    std::string target;
    std::vector<float> xs;

    SharedFont loadFont(const std::string& path, int size) override {
        return real ? real->loadFont(path, size) : SharedFont();
    }
    SharedFont loadFontFromMemory(const void* data, size_t len, int size) override {
        return real ? real->loadFontFromMemory(data, len, size) : SharedFont();
    }
    SharedFont loadFontWithText(const std::string& path, int size, const std::string& text) override {
        return real ? real->loadFontWithText(path, size, text) : SharedFont();
    }
    SharedFont loadFontFromMemoryWithText(const void* data, size_t len, int size, const std::string& text) override {
        return real ? real->loadFontFromMemoryWithText(data, len, size, text) : SharedFont();
    }
    int getFontCacheEntryCount() override { return real ? real->getFontCacheEntryCount() : 0; }
    int getFontHeight(Font* font) override { return real ? real->getFontHeight(font) : 0; }
    void* createText(Font* font, const std::string& text) override {
        return real ? real->createText(font, text) : nullptr;
    }
    void destroyText(void* text) override { if (real) real->destroyText(text); }
    SSize measureText(void* text) override { return real ? real->measureText(text) : SSize(); }
    void drawText(void* text, float x, float y, SColor color) override {
        if (real) real->drawText(text, x, y, color);
    }
    void setFontStyle(Font* font, int style) override { if (real) real->setFontStyle(font, style); }
    void drawText(void* text, float x, float y, float wrapWidth, SColor color) override {
        if (real) real->drawText(text, x, y, wrapWidth, color);
    }
    SSize measureText(Font* font, const std::string& text) override {
        return real ? real->measureText(font, text) : SSize();
    }
    void drawText(Font* font, const std::string& text, float x, float y, SColor color) override {
        if (text == target) xs.push_back(x);
        if (real) real->drawText(font, text, x, y, color);
    }
    void drawText(Font* font, const std::string& text, float x, float y, float wrapWidth, SColor color) override {
        if (text == target) xs.push_back(x);
        if (real) real->drawText(font, text, x, y, wrapWidth, color);
    }
};

float captureTextX(Control* host, const std::string& text) {
    if (!host) return -1.0f;
    TextRenderer* real = host->getTextRenderer();
    if (!real) return -1.0f;
    RecordingTextRenderer rec;
    rec.real = real;
    rec.target = text;
    host->setTextRenderer(&rec);
    host->draw();
    host->setTextRenderer(real);
    return rec.xs.empty() ? -1.0f : rec.xs.back();
}

void clickControlCenter(Control* host, Control* child) {
    if (!host || !child) return;
    const SRect r = child->getDrawRect();
    sendClick(host, r.left + r.width * 0.5f, r.top + r.height * 0.5f);
}

// 设备坐标：宿主绘制原点 + 宿主本地坐标 × 宿主缩放
void sendHostLocalDown(Control* host, float lx, float ly) {
    if (!host) return;
    const SRect dr = host->getDrawRect();
    sendMouseEvent(host, EventType::MouseDown,
                   dr.left + lx * host->getScaleXX(), dr.top + ly * host->getScaleYY());
}

void clickHostLocal(Control* host, float lx, float ly) {
    if (!host) return;
    const SRect dr = host->getDrawRect();
    sendClick(host, dr.left + lx * host->getScaleXX(), dr.top + ly * host->getScaleYY());
}

void runChecks() {
    UIControlHandle hTree = UICornerstone_FindControl(g_uiInstance, "slotTree");
    UIControlHandle hList = UICornerstone_FindControl(g_uiInstance, "slotList");
    UIControlHandle hTab = UICornerstone_FindControl(g_uiInstance, "slotTab");
    UIControlHandle hBar = UICornerstone_FindControl(g_uiInstance, "slotBar");
    CHECK(hTree && hList && hTab && hBar, "hosts loaded");

    auto* tree = dynamic_cast<TreeView*>(static_cast<Control*>(hTree));
    auto* list = dynamic_cast<ListView*>(static_cast<Control*>(hList));
    auto* tab = dynamic_cast<TabControl*>(static_cast<Control*>(hTab));
    auto* bar = dynamic_cast<StatusBar*>(static_cast<Control*>(hBar));
    auto* treeEdit = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "treeEdit")));
    auto* treeLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "treeLead")));
    auto* rowLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "rowLead")));
    auto* colLead = dynamic_cast<Label*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "colLead")));
    auto* tabLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "tabLead")));
    auto* barLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "barLead")));
    auto* menuLead = dynamic_cast<Label*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "menuLead")));
    auto* cellCtl = dynamic_cast<Button*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "cellCtl")));
    auto* menuBar = dynamic_cast<MenuBar*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "slotMenu")));

    CHECK(tree && list && tab && bar, "host types");
    CHECK(treeEdit && treeLead, "tree slots found");
    CHECK(rowLead && colLead, "list row/column slots found");
    CHECK(tabLead && barLead, "tab/status slots found");
    CHECK(menuLead != nullptr, "menu leading slot found");
    CHECK(menuBar != nullptr, "menu bar loaded");
    CHECK(menuLead && dynamic_cast<MenuItem*>(menuLead->getParent()) != nullptr,
          "menu leading parented to menu item");
    if (list) {
        CHECK(cellCtl != nullptr, "list cell control found");
        CHECK(cellCtl && cellCtl->getParent() == list, "list fill cell control parented");
        CHECK(cellCtl && cellCtl->getRect().width > 60.0f, "list cellControls fill layout");
    }

    if (tree && treeEdit) {
        CHECK(treeEdit->getParent() == tree, "tree editor parented to tree");
        SRect r;
        CHECK(tree->getNodeRect("n1", r) && r.height > 29.0f, "tree rowHeight applied");
        CHECK(treeEdit->getRect().width > 20.0f, "tree editor layout width");
    }
    if (treeLead) CHECK(treeLead->getParent() != nullptr, "tree leading parented");
    if (list && rowLead && colLead) {
        CHECK(rowLead->getParent() == list, "list row leading parented");
        CHECK(colLead->getParent() == list, "list column leading parented");
    }
    if (tab && tabLead) {
        CHECK(tabLead->getParent() == tab, "tab leading parented");
        CHECK(tabLead->getRect().width > 0.0f, "tab leading rect");
    }
    if (bar && barLead) {
        CHECK(barLead->getParent() == bar, "status leading parented");
        CHECK(barLead->getRect().width > 0.0f, "status leading rect");
    }

    // Status：声明式槽抑制段 onClick、宿主不残留 Pressed；槽外点击触发
    if (bar && barLead) {
        g_statusClicks = 0;
        bar->setStatusItemOnClick("s1", [](shared_ptr<StatusItem>) { ++g_statusClicks; });
        auto* item = bar->getStatusItem("s1");
        if (item) {
            const SRect sr = barLead->getDrawRect();
            const float sx = sr.left + sr.width * 0.5f;
            const float sy = sr.top + sr.height * 0.5f;
            sendMouseEvent(bar, EventType::MouseDown, sx, sy);
            CHECK(bar->getState() != ControlState::Pressed, "status declarative slot does not press host");
            CHECK(g_statusClicks == 0, "status declarative slot suppresses item click");
            sendMouseEvent(bar, EventType::MouseUp, sx, sy);
            CHECK(bar->getState() != ControlState::Pressed, "status declarative slot releases host press");
            CHECK(g_statusClicks == 0, "status declarative slot suppresses item click on release");

            clickHostLocal(bar, item->hitRect.left + item->hitRect.width - 2.0f,
                           item->hitRect.top + item->hitRect.height * 0.5f);
            CHECK(g_statusClicks == 1, "status non-slot click triggers item onClick");

            // 段内按下、槽上抬起：宿主按下态必须复位
            sendHostLocalDown(bar, item->hitRect.left + item->hitRect.width - 2.0f,
                              item->hitRect.top + item->hitRect.height * 0.5f);
            CHECK(bar->getState() == ControlState::Pressed, "status non-slot press sets host Pressed");
            sendMouseEvent(bar, EventType::MouseUp, sx, sy);
            CHECK(bar->getState() != ControlState::Pressed, "status press released on slot MouseUp");
        }
    }

    // 列表列槽生命周期：删除列后槽必须析构
    if (list && !list->getColumns().empty()) {
        weak_ptr<Control> colWeak = list->getColumns()[0].leadingControl;
        CHECK(UICornerstone_ListViewRemoveColumn(g_uiInstance, hList, 0) == 1,
              "list removeColumn with slot");
        CHECK(colWeak.expired(), "list column slot destroyed on removeColumn");
    }

    // 点击声明式 tab 槽：先把当前页切到第 2 页，确保“未切换”不是同值假象；宿主不残留 Pressed
    if (tab && tabLead && tab->getTabCount() >= 2) {
        tab->setCurrentIndex(1);
        const SRect sr = tabLead->getDrawRect();
        const float sx = sr.left + sr.width * 0.5f;
        const float sy = sr.top + sr.height * 0.5f;
        sendMouseEvent(tab, EventType::MouseDown, sx, sy);
        CHECK(tab->getState() != ControlState::Pressed, "tab declarative slot does not press host");
        CHECK(tab->getCurrentIndex() == 1, "tab declarative slot suppresses tab switch");
        sendMouseEvent(tab, EventType::MouseUp, sx, sy);
        CHECK(tab->getState() != ControlState::Pressed, "tab declarative slot releases host press");
        CHECK(tab->getCurrentIndex() == 1, "tab declarative slot suppresses switch on release");
    }

    // legacy CABI 槽：派发但不抑制，且只派发一次；宿主 Pressed 正常置位/复位
    if (tab && tab->getTabCount() >= 2) {
        auto tabSlot = tab->getTabs()[0].leadingControl;
        auto cb = dynamic_pointer_cast<CheckBox>(tabSlot);
        if (cb) {
            tab->setTabLeadingControl(0, tabSlot);   // 同槽重设 → legacy（interactive=false）
            int changes = 0;
            cb->setOnCheckChanged([&](shared_ptr<CheckBox>, CheckState, CheckState) { ++changes; });
            CheckState beforeState = cb->getCheckState();
            tab->setCurrentIndex(1);
            const SRect sr = cb->getDrawRect();
            const float sx = sr.left + sr.width * 0.5f;
            const float sy = sr.top + sr.height * 0.5f;
            sendMouseEvent(tab, EventType::MouseDown, sx, sy);
            CHECK(tab->getState() == ControlState::Pressed, "legacy tab slot presses host");
            CHECK(tab->getCurrentIndex() == 0, "legacy tab slot does not suppress switch");
            sendMouseEvent(tab, EventType::MouseUp, sx, sy);
            CHECK(tab->getState() != ControlState::Pressed, "legacy tab slot releases host press");
            CHECK(changes == 1, "legacy tab slot dispatched once");
            CHECK(cb->getCheckState() != beforeState, "legacy tab slot toggles once");
            cb->setOnCheckChanged(nullptr);

            // 页签上按下、槽上抬起：宿主按下态必须复位
            const SRect tr = tab->getTabs()[0].tabRect;
            const SRect dr = tab->getDrawRect();
            tab->setCurrentIndex(1);
            sendMouseEvent(tab, EventType::MouseDown,
                           dr.left + (tr.left + tr.width - 6.0f) * tab->getScaleXX(),
                           dr.top + (tr.top + tr.height * 0.5f) * tab->getScaleYY());
            CHECK(tab->getState() == ControlState::Pressed, "tab non-slot press sets host Pressed");
            sendMouseEvent(tab, EventType::MouseUp, sx, sy);
            CHECK(tab->getState() != ControlState::Pressed, "tab press released on slot MouseUp");
        }
    }

    // legacy Status 槽：段点击照常触发，槽只派发一次；宿主 Pressed 正常置位/复位
    if (bar) {
        auto* item = bar->getStatusItem("s1");
        auto barSlot = item ? item->leadingControl : shared_ptr<Control>();
        auto cb = dynamic_pointer_cast<CheckBox>(barSlot);
        if (cb) {
            bar->setStatusItemLeadingControl("s1", barSlot);   // 同槽重设 → legacy
            int changes = 0;
            cb->setOnCheckChanged([&](shared_ptr<CheckBox>, CheckState, CheckState) { ++changes; });
            CheckState beforeState = cb->getCheckState();
            g_statusClicks = 0;
            const SRect sr = cb->getDrawRect();
            const float sx = sr.left + sr.width * 0.5f;
            const float sy = sr.top + sr.height * 0.5f;
            sendMouseEvent(bar, EventType::MouseDown, sx, sy);
            CHECK(bar->getState() == ControlState::Pressed, "legacy status slot presses host");
            CHECK(g_statusClicks == 1, "legacy status slot does not suppress item click");
            sendMouseEvent(bar, EventType::MouseUp, sx, sy);
            CHECK(bar->getState() != ControlState::Pressed, "legacy status slot releases host press");
            CHECK(changes == 1, "legacy status slot dispatched once");
            CHECK(cb->getCheckState() != beforeState, "legacy status slot toggles once");
            cb->setOnCheckChanged(nullptr);
        }
    }

    // Menu 前置槽：点击槽只派发子控件，不触发 item onClick / 不关闭菜单
    if (menuBar && menuLead) {
        auto* menuItem = dynamic_cast<MenuItem*>(menuLead->getParent());
        if (menuItem) {
            int clicks = 0;
            menuItem->setOnClick([&](shared_ptr<MenuItem>) { ++clicks; });
            menuBar->enterMenuMode(0);
            auto panel = menuBar->getMenuPanel(0);
            if (panel) panel->recalculateSize();
            menuItem->draw();
            CHECK(menuLead->getRect().width > 0.0f, "menu slot laid out when menu open");
            clickControlCenter(menuItem, menuLead);
            CHECK(clicks == 0, "menu slot click does not fire item onClick");
            CHECK(menuBar->isInMenuMode(), "menu slot click keeps menu open");
            menuItem->setOnClick(nullptr);
            menuBar->exitMenuMode();
        }
    }

    // 行/页签/段删除后的槽析构
    if (list && list->getRowCount() > 0) {
        weak_ptr<Control> rowWeak = list->getRowLeadingControl(0);
        list->setRowLeadingControl(0, nullptr);
        CHECK(rowWeak.expired(), "list row slot destroyed on clear");
    }
    if (tab && tab->getTabCount() > 0) {
        weak_ptr<Control> tabWeak = tab->getTabs()[0].leadingControl;
        tab->removeTab(0);
        CHECK(tabWeak.expired(), "tab slot destroyed on removeTab");
    }
    if (bar && bar->getStatusItem("s1")) {
        weak_ptr<Control> barWeak = bar->getStatusItem("s1")->leadingControl;
        bar->removeStatusItem("s1");
        CHECK(barWeak.expired(), "status slot destroyed on removeStatusItem");
    }

    // 独立 context-menu 前置槽（CR20261121001 联调补充）
    {
        const char* cmJson = R"({"controls":[{"type":"context-menu","id":"cmSlot","items":[{"caption":"Item","leadingControl":{"type":"check-box","id":"cmLead","checked":true}}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, cmJson) == 1, "context menu slot layout");
        auto* cm = dynamic_cast<ContextMenu*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "cmSlot")));
        auto* cmLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "cmLead")));
        CHECK(cm && cmLead, "context menu slot found");
        CHECK(cmLead && dynamic_cast<MenuItem*>(cmLead->getParent()) != nullptr,
              "context menu slot parented to item");
        if (cm && cmLead) {
            auto panel = cm->getMenuPanel();
            if (panel && !panel->getItems().empty()) {
                panel->recalculateSize();
                panel->getItems()[0]->draw();
                CHECK(cmLead->getRect().width > 0.0f, "context menu slot laid out");
            }
        }
    }

    // 缩放：tab/status 宽度与槽自身显示宽一致，不重复乘宿主 scale；缩放后命中正确
    {
        const char* tabA = R"({"controls":[{"type":"tab-control","id":"scaleTabA","rect":{"x":0,"y":0,"w":300,"h":120},"scale":{"x":1.5,"y":1.5},"tabs":[{"title":"T","leadingControl":{"type":"check-box","id":"scaleSlotA","scale":{"x":1,"y":1}}}]}]})";
        const char* tabB = R"({"controls":[{"type":"tab-control","id":"scaleTabB","rect":{"x":0,"y":0,"w":300,"h":120},"scale":{"x":1.5,"y":1.5},"tabs":[{"title":"T","leadingControl":{"type":"check-box","id":"scaleSlotB","scale":{"x":2,"y":2}}}]}]})";
        const char* tabHit = R"({"controls":[{"type":"tab-control","id":"scaleTabHit","rect":{"x":0,"y":0,"w":300,"h":120},"scale":{"x":1.5,"y":1.5},"tabs":[{"title":"A","leadingControl":{"type":"check-box","id":"scaleSlotHit","scale":{"x":2,"y":2}}},{"title":"B"}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, tabA) == 1, "scale tab layout A");
        auto* ta = dynamic_cast<TabControl*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleTabA")));
        auto* la = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleSlotA")));
        float w1 = ta ? ta->getTabs()[0].tabRect.width : 0.0f;
        float slotW = la ? la->getRect().width : 0.0f;
        float textA = captureTextX(ta, "T");

        CHECK(UICornerstone_LoadLayout(g_uiInstance, tabB) == 1, "scale tab layout B");
        auto* tb = dynamic_cast<TabControl*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleTabB")));
        float w2 = tb ? tb->getTabs()[0].tabRect.width : 0.0f;
        float textB = captureTextX(tb, "T");
        CHECK(slotW > 0.0f && std::fabs((w2 - w1) - slotW) < 1.0f,
              "tab width uses slot own scale once (no host double scale)");
        CHECK(textA > 0.0f && textB > 0.0f && std::fabs((textB - textA) - slotW * 1.5f) < 1.0f,
              "tab text x uses slot own scale once (no host double scale)");

        CHECK(UICornerstone_LoadLayout(g_uiInstance, tabHit) == 1, "scale tab hit layout");
        auto* th = dynamic_cast<TabControl*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleTabHit")));
        auto* sh = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleSlotHit")));
        if (th && sh) {
            clickControlCenter(th, sh);
            CHECK(th->getCurrentIndex() == 0, "scaled tab slot hit suppresses switch");
            const SRect dr = th->getDrawRect();
            const SRect& tr = th->getTabs()[1].tabRect;
            sendClick(th, dr.left + (tr.left + tr.width * 0.5f) * th->getScaleXX(),
                      dr.top + (tr.top + tr.height * 0.5f) * th->getScaleYY());
            CHECK(th->getCurrentIndex() == 1, "scaled tab non-slot click switches");
        }
    }

    {
        const char* barA = R"({"controls":[{"type":"status-bar","id":"scaleBarA","rect":{"x":0,"y":0,"w":400,"h":32},"scale":{"x":1.5,"y":1.5},"items":[{"id":"s","text":"S","leadingControl":{"type":"check-box","id":"scaleBarSlotA","scale":{"x":1,"y":1}}}]}]})";
        const char* barB = R"({"controls":[{"type":"status-bar","id":"scaleBarB","rect":{"x":0,"y":0,"w":400,"h":32},"scale":{"x":1.5,"y":1.5},"items":[{"id":"s","text":"S","leadingControl":{"type":"check-box","id":"scaleBarSlotB","scale":{"x":2,"y":2}}}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, barA) == 1, "scale status layout A");
        auto* ba = dynamic_cast<StatusBar*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarA")));
        auto* sa = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarSlotA")));
        float bw1 = (ba && ba->getStatusItem("s")) ? ba->getStatusItem("s")->hitRect.width : 0.0f;
        float bslotW = sa ? sa->getRect().width : 0.0f;
        float btextA = captureTextX(ba, "S");

        CHECK(UICornerstone_LoadLayout(g_uiInstance, barB) == 1, "scale status layout B");
        auto* bb = dynamic_cast<StatusBar*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarB")));
        auto* sb = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarSlotB")));
        float bw2 = (bb && bb->getStatusItem("s")) ? bb->getStatusItem("s")->hitRect.width : 0.0f;
        float btextB = captureTextX(bb, "S");
        CHECK(bslotW > 0.0f && std::fabs((bw2 - bw1) - bslotW) < 1.0f,
              "status width uses slot own scale once (no host double scale)");
        CHECK(btextA > 0.0f && btextB > 0.0f && std::fabs((btextB - btextA) - bslotW * 1.5f) < 1.0f,
              "status text x uses slot own scale once (no host double scale)");
        if (bb && sb && bb->getStatusItem("s")) {
            g_statusClicks = 0;
            bb->setStatusItemOnClick("s", [](shared_ptr<StatusItem>) { ++g_statusClicks; });
            clickControlCenter(bb, sb);
            CHECK(g_statusClicks == 0, "scaled status slot hit suppresses item click");
            auto* item = bb->getStatusItem("s");
            clickHostLocal(bb, item->hitRect.left + item->hitRect.width - 2.0f,
                           item->hitRect.top + item->hitRect.height * 0.5f);
            CHECK(g_statusClicks == 1, "scaled status non-slot click triggers item onClick");
        }
    }

    // 解析器深度：持久设置、根级单次覆盖、非法值忽略
    {
        LayoutParser p;
        p.setMaxParseDepth(3);
        CHECK(p.parseLayout(R"({"controls":[{"type":"panel","id":"pd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"pd2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"pd3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"pd4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})") != nullptr,
              "parser persistent depth layout");
        CHECK(p.findControlById("pd3") && !p.findControlById("pd4"),
              "setMaxParseDepth persistent=3");

        p.parseLayout(R"({"max-nest-depth":2,"controls":[{"type":"panel","id":"od1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"od2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"od3","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]})");
        CHECK(p.findControlById("od2") && !p.findControlById("od3"),
              "JSON max-nest-depth overrides once");

        p.parseLayout(R"({"controls":[{"type":"panel","id":"rd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"rd2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"rd3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"rd4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})");
        CHECK(p.findControlById("rd3") && !p.findControlById("rd4"),
              "JSON depth override restored after parse");

        p.parseLayout(R"({"max-nest-depth":0,"controls":[{"type":"panel","id":"id1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"id2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"id3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"id4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})");
        CHECK(p.findControlById("id3") && !p.findControlById("id4"),
              "invalid JSON max-nest-depth ignored");

        p.setMaxParseDepth(0);
        p.parseLayout(R"({"controls":[{"type":"panel","id":"jd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"jd2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"jd3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"jd4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})");
        CHECK(p.findControlById("jd3") && !p.findControlById("jd4"),
              "invalid setMaxParseDepth ignored");

        // caption-label 是属性对象，不占控件递归深度（深度上限处仍可解析）
        p.setMaxParseDepth(2);
        p.parseLayout(R"({"controls":[{"type":"panel","id":"cd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"label","id":"cd2","rect":{"x":0,"y":0,"w":10,"h":10},"caption":"x","caption-label":{"alignment":"mid-left","line-height":20,"shadow":{"blur":8}}}]}]})");
        CHECK(p.findControlById("cd2") != nullptr,
              "caption-label does not consume parse depth");
    }

    // 端到端：根级 max-nest-depth 3，第 4 层跳过
    {
        const char* deep = R"({"max-nest-depth":3,"controls":[{"type":"panel","id":"d1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"d2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"d3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"d4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, deep) == 1, "depth layout loaded");
        CHECK(UICornerstone_FindControl(g_uiInstance, "d3") != nullptr, "depth 3 present");
        CHECK(UICornerstone_FindControl(g_uiInstance, "d4") == nullptr, "depth 4 skipped");
    }

    printf("---- CR20261121001 slot controls: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class SlotControlsApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_slot_controls");
        BENCH->setOnInitial([](shared_ptr<Bench>) {
            UICornerstone_LoadLayoutFromFile(g_uiInstance,
                (Platform::GetBasePath() + "layouts/cr_slot_controls.json").c_str());
        });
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
    return TestRunMain<SlotControlsApp>(argc, argv);
}
