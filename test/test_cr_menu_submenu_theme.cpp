// CR20261230004：MenuPanel 递归属性/挂接继承/菜单感知主题遍历/ContextMenu chrome 抑制
#define NOMINMAX
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "ContextMenu.h"
#include "Label.h"
#include "ControlBase.h"
#include "Menu.h"
#include "PropertyNames.h"
#include "ThemeStyle.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

string hx(const SColor& c) { return c.toHex(true); }

bool panelColor(MenuPanel* p, const char* prop, const char* expected) {
    SColor c;
    return p && p->getColorProperty(prop, c) && hx(c) == expected;
}

bool feq(float a, float b) { return std::fabs(a - b) < 0.01f; }

void runChecks() {
    auto bar = make_shared<MenuBar>(nullptr, 1.0f, 1.0f);
    BENCH->addControl(bar);
    bar->create();

    auto mainPanel = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    auto subPanel = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    auto subSubPanel = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    auto fileItem = make_shared<MenuItem>(mainPanel.get());
    fileItem->setCaption("File");
    fileItem->setShortcut("Ctrl+F");
    fileItem->setItemId("act");
    mainPanel->addItem(fileItem);
    auto actSub = make_shared<MenuItem>(subPanel.get());
    actSub->setCaption("Action");
    actSub->setShortcut("Ctrl+A");
    actSub->setItemId("act");
    subPanel->addItem(actSub);
    auto actSubSub = make_shared<MenuItem>(subSubPanel.get());
    actSubSub->setCaption("Deep");
    actSubSub->setItemId("act");
    subSubPanel->addItem(actSubSub);
    auto otherSub = make_shared<MenuItem>(subPanel.get());
    otherSub->setCaption("Other");
    otherSub->setItemId("other");
    subPanel->addItem(otherSub);

    // 挂接子菜单（sub 在 fileItem 加入 main 后再挂接 => 立即继承）
    fileItem->setSubMenu(subPanel);
    actSub->setSubMenu(subSubPanel);
    bar->addMenu("File", mainPanel);

    // 1. 父面板递归颜色传播
    mainPanel->setColorProperty(PropertyNames::kBackground, SColor(0x10, 0x20, 0x30, 255));
    mainPanel->setColorProperty(PropertyNames::kStateHover, SColor(0x40, 0x50, 0x60, 255));
    mainPanel->setColorProperty(PropertyNames::kStateDisabled, SColor(0x70, 0x80, 0x90, 255));
    mainPanel->setColorProperty(PropertyNames::kBorder, SColor(1, 2, 3, 255));
    mainPanel->setColorProperty(PropertyNames::kText, SColor(0xAB, 0xCD, 0xEF, 255));
    mainPanel->setColorProperty(PropertyNames::kTextHover, SColor(0xFF, 0xFF, 0xFF, 255));
    mainPanel->setColorProperty(PropertyNames::kTextDisabled, SColor(0x33, 0x44, 0x55, 255));
    CHECK(panelColor(mainPanel.get(), PropertyNames::kBackground, "#102030FF") &&
          panelColor(subPanel.get(), PropertyNames::kBackground, "#102030FF") &&
          panelColor(subSubPanel.get(), PropertyNames::kBackground, "#102030FF"),
          "background recursively propagates to nested submenus");
    CHECK(panelColor(subPanel.get(), PropertyNames::kStateHover, "#405060FF") &&
          panelColor(subSubPanel.get(), PropertyNames::kText, "#ABCDEFFF") &&
          panelColor(subSubPanel.get(), PropertyNames::kTextDisabled, "#334455FF"),
          "hover/text/border colors recursively propagate");

    // StateColor object path
    mainPanel->setBackgroundStateColor(StateColor(SColor(10, 10, 10, 255), SColor(20, 20, 20, 255),
                                                  SColor(30, 30, 30, 255), SColor(40, 40, 40, 255)));
    CHECK(panelColor(subSubPanel.get(), PropertyNames::kBackground, "#0A0A0AFF") &&
          panelColor(subSubPanel.get(), PropertyNames::kStateHover, "#141414FF") &&
          panelColor(subSubPanel.get(), PropertyNames::kStateDisabled, "#282828FF"),
          "StateColor background path recursively propagates");

    // Box shadow / legacy shadow recursion
    mainPanel->setFloatProperty(PropertyNames::kBoxShadowOffsetX, 5.0f);
    mainPanel->setFloatProperty(PropertyNames::kBoxShadowRadius, 9.0f);
    mainPanel->setColorProperty(PropertyNames::kBoxShadowColor, SColor(1, 1, 1, 255));
    float fx = 0.0f;
    CHECK(subSubPanel->getFloatProperty(PropertyNames::kBoxShadowOffsetX, fx) && feq(fx, 5.0f) &&
          subSubPanel->getFloatProperty(PropertyNames::kBoxShadowRadius, fx) && feq(fx, 9.0f) &&
          panelColor(subSubPanel.get(), PropertyNames::kBoxShadowColor, "#010101FF"),
          "box-shadow fields recursively propagate");
    mainPanel->setLegacyShadowRadius(12.0f, true);
    CHECK(subSubPanel->getFloatProperty(PropertyNames::kShadowRadius, fx) && feq(fx, 12.0f),
          "legacy shadow radius propagates");
    mainPanel->setBoolProperty(PropertyNames::kShadow, 1);
    int bv = 0;
    CHECK(subSubPanel->getBoolProperty(PropertyNames::kShadow, bv) && bv == 1, "shadow bool propagates");
    mainPanel->setBoolProperty(PropertyNames::kBorderVisible, 1);
    CHECK(subSubPanel->getBoolProperty(PropertyNames::kBorderVisible, bv) && bv == 1,
          "border-visible propagates");

    // 2. item 级按 id 递归（本地不存在不修改后代）
    mainPanel->setStringProperty(PropertyNames::kTreeItemId, "act");
    CHECK(mainPanel->setColorProperty(PropertyNames::kItemText, SColor(0x11, 0x22, 0x33, 255)) == 1,
          "item-text local id present returns 1");
    CHECK(hx(actSub->getTextStateColor().getNormal()) == "#112233FF" &&
          hx(actSubSub->getTextStateColor().getNormal()) == "#112233FF",
          "item-text recursively applies to descendant same id");
    CHECK(hx(otherSub->getTextStateColor().getNormal()) != "#112233FF",
          "different id item not modified");
    mainPanel->setColorProperty(PropertyNames::kItemBackground, SColor(0x44, 0x55, 0x66, 255));
    CHECK(actSub->hasBackground() && hx(actSub->getBackgroundColor()) == "#445566FF" &&
          actSubSub->hasBackground() && hx(actSubSub->getBackgroundColor()) == "#445566FF",
          "item-background recursive");
    mainPanel->setStringProperty(PropertyNames::kTreeItemId, "missing");
    CHECK(mainPanel->setColorProperty(PropertyNames::kItemText, SColor(0xAA, 0xBB, 0xCC, 255)) == 0,
          "local missing item id returns 0");
    CHECK(hx(actSub->getTextStateColor().getNormal()) == "#112233FF",
          "local missing item id leaves descendants unchanged");

    // StateColor item path
    mainPanel->setStringProperty(PropertyNames::kTreeItemId, "act");
    StateColor sc(SColor(1, 1, 1, 255), SColor(2, 2, 2, 255), SColor(3, 3, 3, 255), SColor(4, 4, 4, 255));
    CHECK(mainPanel->setStateColorProperty(PropertyNames::kItemText, sc) == 1, "item StateColor set");
    StateColor subState = actSubSub->getTextStateColor();
    CHECK(hx(subState.getHover()) == "#020202FF",
          "item StateColor recursively applies");

    // 3. 字体/行高比递归 + 同值下发
    mainPanel->setFontSize(17.0f);
    mainPanel->setItemHeightRatio(2.0f);
    mainPanel->setFontName(FontName::MapleMono_NF_CN_Regular);
    CHECK(feq(subPanel->getFontSize(), 17.0f) && feq(subSubPanel->getFontSize(), 17.0f) &&
          feq(subSubPanel->getItemHeightRatio(), 2.0f) &&
          subSubPanel->getFontName() == FontName::MapleMono_NF_CN_Regular,
          "font size/name/ratio propagate recursively");
    subPanel->setFontSize(11.0f);
    subPanel->setItemHeightRatio(1.2f);
    mainPanel->setFontSize(17.0f);      // same as parent -> still propagate
    mainPanel->setItemHeightRatio(2.0f);
    CHECK(feq(subPanel->getFontSize(), 17.0f) && feq(subSubPanel->getFontSize(), 17.0f) &&
          feq(subPanel->getItemHeightRatio(), 2.0f),
          "parent same-value font/ratio re-syncs subtree");
    // MenuBar 同值下发
    bar->setFontSize(15.0f);
    bar->setItemHeightRatio(1.6f);
    subPanel->setFontSize(9.0f);
    subPanel->setItemHeightRatio(1.1f);
    bar->setFontSize(15.0f);
    bar->setItemHeightRatio(1.6f);
    CHECK(feq(subPanel->getFontSize(), 15.0f) && feq(mainPanel->getFontSize(), 15.0f) &&
          feq(subPanel->getItemHeightRatio(), 1.6f),
          "MenuBar same-value font/ratio re-syncs all panels");

    // 4. 动态挂接（主题已应用后）继承 + 主题
    // 4b. 控件级 contextMenu 隐藏期主题可达 + menuPool 游离子菜单可达
    auto cmHost = make_shared<Label>(nullptr, SRect(320, 10, 120, 24));
    BENCH->addControl(cmHost);
    cmHost->create();
    auto hiddenCm = make_shared<ContextMenu>(nullptr, 1.0f, 1.0f);
    hiddenCm->addItem("HiddenCtx");
    cmHost->setContextMenu(hiddenCm);
    auto orphanItem = make_shared<MenuItem>(nullptr, MenuItemType::Normal, 1.0f, 1.0f);
    orphanItem->setCaption("Orphan");
    auto orphanSub = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    auto orphanChild = make_shared<MenuItem>(orphanSub.get());
    orphanChild->setCaption("OrphanChild");
    orphanSub->addItem(orphanChild);
    orphanItem->setSubMenu(orphanSub);
    if (g_uiInstance) g_uiInstance->menuPool.push_back(orphanItem);

    const char* themeA = R"({"styles":[
      {"selector":"menu-bar","declarations":{"background":"#101010","text-color":"#E0E0E0","font-size":"15"}},
      {"selector":"menu-panel","declarations":{"background":"#F5F5F5","border-color":"#222222","text-color":"#111111","border-visible":true,"font-size":"18"}},
      {"selector":"menu-panel:hover","declarations":{"background":"#EEEEEE","text-color":"#222222"}},
      {"selector":"popup","declarations":{"border-visible":true,"background":"#FF0000"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeA) == 1, "apply menu theme A");
    CHECK(panelColor(hiddenCm->getMenuPanel().get(), PropertyNames::kBackground, "#F5F5F5FF"),
          "hidden control-level contextMenu themed via host traversal");
    CHECK(panelColor(orphanSub.get(), PropertyNames::kBackground, "#F5F5F5FF") &&
          panelColor(orphanSub.get(), PropertyNames::kText, "#111111FF"),
          "menuPool orphan MenuItem submenu themed");
    CHECK(panelColor(mainPanel.get(), PropertyNames::kBackground, "#F5F5F5FF") &&
          panelColor(subPanel.get(), PropertyNames::kBackground, "#F5F5F5FF") &&
          panelColor(subSubPanel.get(), PropertyNames::kBackground, "#F5F5F5FF"),
          "theme applies to MenuBar panel and nested submenus");
    CHECK(panelColor(subSubPanel.get(), PropertyNames::kText, "#111111FF") &&
          panelColor(subPanel.get(), PropertyNames::kStateHover, "#EEEEEEFF"),
          "theme menu-panel/hover applies to nested submenus");
    CHECK(feq(bar->getFontSize(), 15.0f) && feq(mainPanel->getFontSize(), 18.0f) &&
          feq(subPanel->getFontSize(), 18.0f) && feq(subSubPanel->getFontSize(), 18.0f),
          "theme menu-bar/menu-panel font-size applies recursively");
    auto dynSub = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    auto dynItem = make_shared<MenuItem>(dynSub.get());
    dynItem->setCaption("Dyn");
    dynItem->setItemId("dyn");
    dynSub->addItem(dynItem);
    auto dynHost = make_shared<MenuItem>(mainPanel.get());
    dynHost->setCaption("Dynamic");
    mainPanel->addItem(dynHost);
    dynHost->setSubMenu(dynSub);
    CHECK(panelColor(dynSub.get(), PropertyNames::kBackground, "#F5F5F5FF") &&
          panelColor(dynSub.get(), PropertyNames::kBorder, "#222222FF") &&
          panelColor(dynSub.get(), PropertyNames::kText, "#111111FF"),
          "dynamic submenu attached after theme inherits parent style");

    // 5. 设置面板递归 + 主题切换（缓存子菜单脱离打开链仍可达）
    mainPanel->setColorProperty(PropertyNames::kBackground, SColor(0x12, 0x34, 0x56, 255));
    CHECK(panelColor(dynSub.get(), PropertyNames::kBackground, "#123456FF"),
          "dynamic submenu receives later parent color update");
    const char* themeB = R"({"styles":[
      {"selector":"menu-panel","declarations":{"background":"#202020","text-color":"#FAFAFA"}},
      {"selector":"popup","declarations":{"border-visible":true,"background":"#00FF00"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeB) == 1, "apply menu theme B");
    CHECK(panelColor(mainPanel.get(), PropertyNames::kBackground, "#202020FF") &&
          panelColor(subPanel.get(), PropertyNames::kBackground, "#202020FF") &&
          panelColor(subSubPanel.get(), PropertyNames::kBackground, "#202020FF") &&
          panelColor(dynSub.get(), PropertyNames::kBackground, "#202020FF"),
          "theme switch updates cached nested submenus");
    if (g_uiInstance && g_uiInstance->themeRuntime) {
        subSubPanel->setColorProperty(PropertyNames::kBackground, SColor(1, 2, 3, 255));
        g_uiInstance->themeRuntime->applyControl(mainPanel.get());
        CHECK(panelColor(subSubPanel.get(), PropertyNames::kBackground, "#202020FF"),
              "applyControl on MenuPanel root re-applies theme to nested submenus");
    }

    // 6. ContextMenu: C++ independent show applies theme then chrome suppression;
    //    open-state theme switch keeps chrome suppressed
    auto cm = make_shared<ContextMenu>(nullptr, 1.0f, 1.0f);
    auto cmSub = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    cm->addItem("Copy");
    cm->addSeparator();
    cm->addItem("More");
    auto cmSubItem = make_shared<MenuItem>(cmSub.get());
    cmSubItem->setCaption("Nested");
    cmSub->addItem(cmSubItem);
    cm->getMenuPanel()->getItems()[2]->setSubMenu(cmSub);
    cm->syncSize();
    cm->show(20.0f, 20.0f);
    CHECK(cm->getTransparent() && !cm->getBorderVisible() && !cm->getShowFocusRing(),
          "ContextMenu show keeps chrome suppression after theme");
    CHECK(panelColor(cm->getMenuPanel().get(), PropertyNames::kBackground, "#202020FF") &&
          panelColor(cmSub.get(), PropertyNames::kBackground, "#202020FF"),
          "ContextMenu show applies theme to panel/submenu");
    const char* themeC = R"({"styles":[
      {"selector":"menu-panel","declarations":{"background":"#AABBCC","text-color":"#010203"}},
      {"selector":"popup","declarations":{"border-visible":true,"background":"#0000FF","show-focus-ring":true}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeC) == 1, "apply menu theme C while ContextMenu open");
    CHECK(cm->getTransparent() && !cm->getBorderVisible() && !cm->getShowFocusRing(),
          "ContextMenu chrome remains suppressed after open-state theme switch");
    CHECK(panelColor(cm->getMenuPanel().get(), PropertyNames::kBackground, "#AABBCCFF") &&
          panelColor(cmSub.get(), PropertyNames::kBackground, "#AABBCCFF"),
          "ContextMenu content updated on open-state theme switch");
    cm->close();
    // Hide-state switch then show -> stale cache updates
    const char* themeD = R"({"styles":[
      {"selector":"menu-panel","declarations":{"background":"#445566","text-color":"#DDEEFF"}},
      {"selector":"popup","declarations":{"border-visible":true,"background":"#FF00FF"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeD) == 1, "apply menu theme D while ContextMenu hidden");
    cm->show(30.0f, 30.0f);
    CHECK(cm->getTransparent() && !cm->getBorderVisible() && !cm->getShowFocusRing() &&
          panelColor(cm->getMenuPanel().get(), PropertyNames::kBackground, "#445566FF") &&
          panelColor(cmSub.get(), PropertyNames::kBackground, "#445566FF"),
          "ContextMenu hidden-state theme switch applied on next show");
    cm->close();

    // 7. LayoutParser 嵌套菜单路径 + 菜单感知主题遍历（子菜单/子菜单项）
    const char* parsedLayout = R"({"theme":{"styles":[
      {"selector":"menu-bar","declarations":{"background":"#202226","text-color":"#DDE3EE"}},
      {"selector":"menu-panel","declarations":{"background":"#445566","text-color":"#DDEEFF","font-size":"17"}}
    ]},"controls":[{"type":"panel","id":"menuLpRoot","rect":{"x":0,"y":0,"w":480,"h":220},
      "children":[{"type":"menu-bar","id":"menuLpBar","rect":{"x":0,"y":0,"w":480,"h":28},
        "manual-position":true,"bar-height":28,
        "menus":[{"caption":"File","items":[{"caption":"Recent","items":[{"caption":"a.cs"}]}]}]}]}]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, parsedLayout) == 1, "LayoutParser nested menu layout loads");
    MenuBar* parsedBar = nullptr;
    if (Control* rootCtl = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "menuLpRoot"))) {
        if (auto* rootImpl = dynamic_cast<ControlImpl*>(rootCtl)) {
            for (auto& ch : rootImpl->getChildren()) {
                if (auto* mb = dynamic_cast<MenuBar*>(ch.get())) { parsedBar = mb; break; }
            }
        }
    }
    if (!parsedBar) {
        if (Control* h = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "menuLpBar")))
            parsedBar = dynamic_cast<MenuBar*>(h);
    }
    auto parsedPanel = parsedBar ? parsedBar->getMenuPanel(0) : nullptr;
    auto parsedSub = (parsedPanel && !parsedPanel->getItems().empty())
        ? parsedPanel->getItems()[0]->getSubMenu() : nullptr;
    CHECK(parsedPanel && parsedSub &&
          panelColor(parsedPanel.get(), PropertyNames::kBackground, "#445566FF") &&
          panelColor(parsedSub.get(), PropertyNames::kBackground, "#445566FF") &&
          panelColor(parsedSub.get(), PropertyNames::kText, "#DDEEFFFF") &&
          feq(parsedSub->getFontSize(), 17.0f),
          "LayoutParser nested submenu theme traversal + font-size");

    printf("== CR20261230004 menu submenu theme checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class MenuThemeApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_menu_submenu_theme"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(16, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        ++g_frame;
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {
        printf("---- CR20261230004 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<MenuThemeApp>(argc, argv);
}
