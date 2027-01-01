// CR20261230002：内嵌受管滚动条部件（五宿主统一厚度/颜色/GetPtr/主题/独立 ScrollBar）
#define NOMINMAX
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>

#include "Bench.h"
#include "ComboBox.h"
#include "ControlBase.h"
#include "EmbeddedConfig.h"
#include "ListView.h"
#include "PartTypeRegistry.h"
#include "PlatformUtils.h"
#include "ScrollBar.h"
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

ControlImpl* ctl(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<ControlImpl*>(static_cast<Control*>(h)) : nullptr;
}

ControlImpl* barOf(ControlImpl* host, const char* key) {
    if (!host) return nullptr;
    void* p = nullptr;
    if (!host->getPtrProperty(key, p) || !p) return nullptr;
    return dynamic_cast<ControlImpl*>(static_cast<Control*>(p));
}

bool barThickness(ControlImpl* host, const char* key, float& out) {
    ControlImpl* b = barOf(host, key);
    return b && b->getFloatProperty(PropertyNames::kThickness, out);
}

bool nearf(float a, float b) { return std::fabs(a - b) < 0.01f; }

void sendWheel(ControlImpl* c, float scrollX, float scrollY) {
    if (!c) return;
    SRect dr = c->getDrawRect();
    auto ev = make_shared<Event>(EventType::MouseWheel);
    ev->mouseWheel = {dr.left + 10.f, dr.top + 40.f, scrollX, scrollY};
    c->handleEvent(ev);
}

void checkWheelBounds(const char* id, float expectV, float expectH, bool vVis, bool hVis,
                      const char* label) {
    ControlImpl* w = ctl(id);
    auto* vb = dynamic_cast<ScrollBar*>(barOf(w, PropertyNames::kScrollBarProp));
    auto* hb = dynamic_cast<ScrollBar*>(barOf(w, PropertyNames::kHScrollBarProp));
    CHECK(vb && hb && nearf(vb->getMaxValue(), expectV) && nearf(hb->getMaxValue(), expectH) &&
          vb->getVisible() == vVis && hb->getVisible() == hVis,
          label);
    if (!w || !vb || !hb) return;
    if (vVis) {
        sendWheel(w, 0.f, -10.f);
        sendWheel(w, 0.f, -10.f);   // 末端再次滚动不越界
        CHECK(nearf(vb->getValue(), expectV), (string(label) + " wheel vMax reaches end").c_str());
        sendWheel(w, 0.f, 10.f);
        sendWheel(w, 0.f, 10.f);
        CHECK(nearf(vb->getValue(), 0.f), (string(label) + " wheel vMin clamps 0").c_str());
    }
    if (hVis) {
        sendWheel(w, -10.f, 0.f);
        sendWheel(w, -10.f, 0.f);
        CHECK(nearf(hb->getValue(), expectH), (string(label) + " wheel hMax reaches end").c_str());
        sendWheel(w, 10.f, 0.f);
        sendWheel(w, 10.f, 0.f);
        CHECK(nearf(hb->getValue(), 0.f), (string(label) + " wheel hMin clamps 0").c_str());
    }
}

void runChecks() {
    // 注册表/字段
    string err;
    CHECK(PartTypeRegistry::selfCheck(&err), "part-types selfCheck");
    const PartTypeSpec* ps = PartTypeRegistry::find("part-scroll-bar");
    CHECK(ps && ps->controlType == ControlType::ScrollBar && !ps->root && ps->child && ps->propertyMap,
          "part-scroll-bar registry spec");
    CHECK(ps && PartTypeRegistry::hasField(*ps, "thickness") &&
          PartTypeRegistry::hasField(*ps, "track") &&
          PartTypeRegistry::hasField(*ps, "thumb") &&
          PartTypeRegistry::hasField(*ps, "thumb-hover") &&
          PartTypeRegistry::hasField(*ps, "thumb-pressed") &&
          !PartTypeRegistry::hasField(*ps, "scrollbar-thickness"),
          "part-scroll-bar fields limited to thickness + 4 colors");
    const PartTypeSpec* taSpec = PartTypeRegistry::find("text-area");
    const PartTypeSpec* ceSpec = PartTypeRegistry::find("code-editor");
    CHECK(taSpec && !PartTypeRegistry::hasField(*taSpec, "scrollbar-thickness") &&
          ceSpec && !PartTypeRegistry::hasField(*ceSpec, "scrollbar-thickness"),
          "text-area/code-editor no host scrollbar-thickness in part-types");
    CHECK(embeddedDescriptorSnapshot().size() == 14, "embedded M2 descriptors total 14");

    const char* layout = R"({"controls":[
      {"type":"tree-view","id":"tv","rect":{"x":10,"y":10,"w":220,"h":120},
       "items":[{"id":"a","label":"A"},{"id":"b","label":"B"}],
       "scroll-bar":{"thickness":8,"track":"#112233FF","thumb":"#445566FF"},
       "h-scroll-bar":{"track":"#778899FF","thumb":"#AABBCCFF"}},
      {"type":"list-view","id":"lv","rect":{"x":240,"y":10,"w":220,"h":120},
       "mode":"multi","row-height":20,"columns":[{"title":"A","width":300}],
       "rows":[{"id":"r1","cells":["x"]},{"id":"r2","cells":["y"]},
                {"id":"r3","cells":["z"]},{"id":"r4","cells":["w"]},
                {"id":"r5","cells":["v"],"leadingControl":{"type":"label","id":"lvRowLead","caption":"L"}},
                {"id":"r6","cells":["u"]},{"id":"r7","cells":["t"]},{"id":"r8","cells":["s"]}],
       "scroll-bar":{"thickness":9},
       "h-scroll-bar":{"track":"#123456FF"}},
      {"type":"combo-box","id":"cb","rect":{"x":10,"y":140,"w":180,"h":28},
       "items":[{"label":"a","value":"a"}],"list-scroll-bar":{"thickness":7,"track":"#123456FF"}},
      {"type":"text-area","id":"ta","rect":{"x":240,"y":140,"w":220,"h":120},
       "text":"a\nb\nc\nd\ne\nf\ng\nh\ni\nj","word-wrap":false,
       "scroll-bar":{"thickness":10},"h-scroll-bar":{"track":"#223344FF"}},
      {"type":"code-editor","id":"ce","rect":{"x":470,"y":10,"w":220,"h":120},
       "text":"a\nb\nc\nd\ne\nf\ng\nh\ni\nj",
       "scroll-bar":{"thickness":11},"h-scroll-bar":{"track":"#334455FF"}},
      {"type":"scroll-bar","id":"sb","rect":{"x":470,"y":140,"w":16,"h":120},
       "orientation":"vertical","value":0,"range":{"min":0,"max":100},
       "page-size":30,"step-size":5,"thickness":18},
      {"type":"text-area","id":"ta2","rect":{"x":10,"y":300,"w":220,"h":120},"text":"a\nb"},
      {"type":"text-area","id":"ta3","rect":{"x":240,"y":300,"w":220,"h":120},"text":"a\nb","scroll-bar":{"thickness":8}},
      {"type":"tree-view","id":"tvDef","rect":{"x":10,"y":440,"w":180,"h":80},"items":[{"id":"n","label":"N"}]},
      {"type":"list-view","id":"lvDef","rect":{"x":210,"y":440,"w":180,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":80}],"rows":[{"id":"r","cells":["x"]}]},
      {"type":"combo-box","id":"cbDef","rect":{"x":410,"y":440,"w":160,"h":28},"items":[{"label":"a","value":"a"}]},
      {"type":"text-area","id":"taDef","rect":{"x":590,"y":440,"w":180,"h":80},"text":"a"},
      {"type":"code-editor","id":"ceDef","rect":{"x":10,"y":540,"w":180,"h":80},"text":"a"},
      {"type":"list-view","id":"lvWDefBoth","rect":{"x":10,"y":640,"w":160,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":300}],"rows":[{"id":"r1","cells":["x"]},{"id":"r2","cells":["x"]},{"id":"r3","cells":["x"]},{"id":"r4","cells":["x"]},{"id":"r5","cells":["x"]},{"id":"r6","cells":["x"]},{"id":"r7","cells":["x"]},{"id":"r8","cells":["x"]},{"id":"r9","cells":["x"]},{"id":"r10","cells":["x"]},{"id":"r11","cells":["x"]},{"id":"r12","cells":["x"]}]},
      {"type":"list-view","id":"lvWDefV","rect":{"x":200,"y":640,"w":160,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":100}],"rows":[{"id":"r1","cells":["x"]},{"id":"r2","cells":["x"]},{"id":"r3","cells":["x"]},{"id":"r4","cells":["x"]},{"id":"r5","cells":["x"]},{"id":"r6","cells":["x"]},{"id":"r7","cells":["x"]},{"id":"r8","cells":["x"]},{"id":"r9","cells":["x"]},{"id":"r10","cells":["x"]},{"id":"r11","cells":["x"]},{"id":"r12","cells":["x"]}]},
      {"type":"list-view","id":"lvWDefH","rect":{"x":390,"y":640,"w":160,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":300}],"rows":[{"id":"r1","cells":["x"]}]},
      {"type":"list-view","id":"lvW8Both","rect":{"x":10,"y":740,"w":160,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":300}],"rows":[{"id":"r1","cells":["x"]},{"id":"r2","cells":["x"]},{"id":"r3","cells":["x"]},{"id":"r4","cells":["x"]},{"id":"r5","cells":["x"]},{"id":"r6","cells":["x"]},{"id":"r7","cells":["x"]},{"id":"r8","cells":["x"]},{"id":"r9","cells":["x"]},{"id":"r10","cells":["x"]},{"id":"r11","cells":["x"]},{"id":"r12","cells":["x"]}],"scroll-bar":{"thickness":8}},
      {"type":"list-view","id":"lvW8V","rect":{"x":200,"y":740,"w":160,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":100}],"rows":[{"id":"r1","cells":["x"]},{"id":"r2","cells":["x"]},{"id":"r3","cells":["x"]},{"id":"r4","cells":["x"]},{"id":"r5","cells":["x"]},{"id":"r6","cells":["x"]},{"id":"r7","cells":["x"]},{"id":"r8","cells":["x"]},{"id":"r9","cells":["x"]},{"id":"r10","cells":["x"]},{"id":"r11","cells":["x"]},{"id":"r12","cells":["x"]}],"scroll-bar":{"thickness":8}},
      {"type":"list-view","id":"lvW8H","rect":{"x":390,"y":740,"w":160,"h":80},"mode":"multi","row-height":20,"columns":[{"title":"A","width":300}],"rows":[{"id":"r1","cells":["x"]}],"scroll-bar":{"thickness":8}}
    ]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "load embedded scrollbar layout");

    ControlImpl* tv = ctl("tv");
    ControlImpl* lv = ctl("lv");
    ControlImpl* cb = ctl("cb");
    ControlImpl* ta = ctl("ta");
    ControlImpl* ce = ctl("ce");
    ControlImpl* sb = ctl("sb");
    ControlImpl* ta2 = ctl("ta2");
    ControlImpl* ta3 = ctl("ta3");
    ControlImpl* tvDef = ctl("tvDef");
    ControlImpl* lvDef = ctl("lvDef");
    ControlImpl* cbDef = ctl("cbDef");
    ControlImpl* taDef = ctl("taDef");
    ControlImpl* ceDef = ctl("ceDef");
    CHECK(tv && lv && cb && ta && ce && sb && ta2 && ta3 && tvDef && lvDef && cbDef && taDef && ceDef,
          "all host controls found");

    float th = 0.0f;
    CHECK(barThickness(tvDef, PropertyNames::kScrollBarProp, th) && std::fabs(th - 16.0f) < 0.01f,
          "tree-view default thickness 16");
    CHECK(barThickness(lvDef, PropertyNames::kScrollBarProp, th) && std::fabs(th - 14.0f) < 0.01f,
          "list-view default thickness 14");
    CHECK(barThickness(cbDef, PropertyNames::kListScrollBar, th) && std::fabs(th - 16.0f) < 0.01f,
          "combo-box default thickness 16");
    CHECK(barThickness(taDef, PropertyNames::kScrollBarProp, th) && std::fabs(th - 16.0f) < 0.01f,
          "text-area default thickness 16");
    CHECK(barThickness(ceDef, PropertyNames::kScrollBarProp, th) && std::fabs(th - 16.0f) < 0.01f,
          "code-editor default thickness 16");
    CHECK(barThickness(tv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 8.0f) < 0.01f &&
          barOf(tv, PropertyNames::kHScrollBarProp) != nullptr, "tree-view GetPtr + thickness 8");
    CHECK(barThickness(lv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 9.0f) < 0.01f &&
          barOf(lv, PropertyNames::kHScrollBarProp) != nullptr, "list-view GetPtr + thickness 9");
    CHECK(barThickness(cb, PropertyNames::kListScrollBar, th) && std::fabs(th - 7.0f) < 0.01f,
          "combo-box GetPtr list-scroll-bar + thickness 7");
    CHECK(barThickness(ta, PropertyNames::kScrollBarProp, th) && std::fabs(th - 10.0f) < 0.01f &&
          barOf(ta, PropertyNames::kHScrollBarProp) != nullptr, "text-area GetPtr + thickness 10");
    CHECK(barThickness(ce, PropertyNames::kScrollBarProp, th) && std::fabs(th - 11.0f) < 0.01f &&
          barOf(ce, PropertyNames::kHScrollBarProp) != nullptr, "code-editor GetPtr + thickness 11");

    ControlImpl* tvBar = barOf(tv, PropertyNames::kScrollBarProp);
    SColor c;
    CHECK(tvBar && tvBar->getColorProperty(PropertyNames::kTrack, c) && hx(c) == "#112233FF" &&
          tvBar->getColorProperty(PropertyNames::kThumb, c) && hx(c) == "#445566FF",
          "tree-view embedded bar colors");
    ControlImpl* tvHBar = barOf(tv, PropertyNames::kHScrollBarProp);
    CHECK(tvHBar && tvHBar->getColorProperty(PropertyNames::kTrack, c) && hx(c) == "#778899FF" &&
          tvHBar->getColorProperty(PropertyNames::kThumb, c) && hx(c) == "#AABBCCFF",
          "tree-view h-scroll-bar colors");

    // GetPtr 直控厚度/非法值/颜色
    UIControlHandle tvBarHandle = tvBar ? reinterpret_cast<UIControlHandle>(static_cast<Control*>(tvBar)) : nullptr;
    CHECK(tvBar && UICornerstone_SetFloat(g_uiInstance, tvBarHandle, "thickness", 12.0f) == 1,
          "GetPtr SetFloat thickness 12");
    CHECK(barThickness(tv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 12.0f) < 0.01f,
          "GetPtr thickness readback 12");
    CHECK(tvBar->setFloatProperty(PropertyNames::kThickness, 0.0f) == 0 &&
          tvBar->setFloatProperty(PropertyNames::kThickness, -3.0f) == 0 &&
          tvBar->setFloatProperty(PropertyNames::kThickness, std::numeric_limits<float>::quiet_NaN()) == 0,
          "invalid thickness ignored");
    CHECK(barThickness(tv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 12.0f) < 0.01f,
          "thickness remains 12 after invalid");
    float scThick = 0.0f;
    CHECK(tvBar->getFloatProperty("scrollbar-thickness", scThick) == 0, "bar get scrollbar-thickness fails");
    CHECK(tvBar->setFloatProperty("scrollbar-thickness", 5.0f) == 0, "bar set scrollbar-thickness fails");
    CHECK(ta->setFloatProperty("scrollbar-thickness", 5.0f) == 0 &&
          ta->getFloatProperty("scrollbar-thickness", scThick) == 0, "text-area old key fails");
    CHECK(tv->setFloatProperty("scrollbar-thickness", 5.0f) == 0 &&
          tv->getFloatProperty("scrollbar-thickness", scThick) == 0, "tree-view old key fails");
    CHECK(lv->setFloatProperty("scrollbar-thickness", 5.0f) == 0 &&
          lv->getFloatProperty("scrollbar-thickness", scThick) == 0, "list-view old key fails");
    CHECK(cb->setFloatProperty("scrollbar-thickness", 5.0f) == 0 &&
          cb->getFloatProperty("scrollbar-thickness", scThick) == 0, "combo-box old key fails");
    CHECK(ce->setFloatProperty("scrollbar-thickness", 5.0f) == 0 &&
          ce->getFloatProperty("scrollbar-thickness", scThick) == 0, "code-editor old key fails");
    UIColor trackCol{1, 2, 3, 255};
    CHECK(UICornerstone_SetColor(g_uiInstance, tvBarHandle, "track", trackCol) == 1 &&
          tvBar->getColorProperty(PropertyNames::kTrack, c) && hx(c) == "#010203FF",
          "GetPtr bar color set");

    // ComboBox 首次打开前 GetPtr 归属（C ABI 校验）
    UIControlHandle cbHandle = UICornerstone_FindControl(g_uiInstance, "cb");
    void* cbBarPtr = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, cbHandle, "list-scroll-bar", &cbBarPtr) == 1 && cbBarPtr,
          "C ABI combo GetPtr before first open");
    CHECK(UICornerstone_SetFloat(g_uiInstance, reinterpret_cast<UIControlHandle>(static_cast<Control*>(cbBarPtr)), "thickness", 6.0f) == 1,
          "C ABI combo bar SetFloat before first open");
    CHECK(barThickness(cb, PropertyNames::kListScrollBar, th) && std::fabs(th - 6.0f) < 0.01f,
          "combo bar thickness 6 after C ABI set");

    // CR20261230002 检视修复：ListView 行子控件越出数据视口/压滚动条带时隐藏
    if (auto* lvCtl = dynamic_cast<ListView*>(lv)) lvCtl->update();
    Control* lvRowLead = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "lvRowLead"));
    CHECK(lvRowLead && !lvRowLead->getVisible(),
          "list-view row child over scrollbar band clipped/hidden");

    // CR20261230002 检视修复：ComboBox 无滚动条时隐藏条仍保留生效厚度读回
    if (auto* cbCtl = dynamic_cast<ComboBox*>(cb)) {
        cbCtl->openPopupForTest();
        auto sbBar = cbCtl->getListScrollBar();
        float tb = 0.0f;
        CHECK(sbBar && !sbBar->getVisible() &&
              sbBar->getFloatProperty(PropertyNames::kThickness, tb) && std::fabs(tb - 6.0f) < 0.01f &&
              std::fabs(sbBar->getRect().width - 6.0f) < 0.01f,
              "combo hidden list bar keeps effective thickness 6");
        cbCtl->closePopupForTest();
    }

    // ListView MouseWheel 范围回归：默认 14 / 内嵌 8，仅竖 / 仅横 / 双显
    CHECK(ctl("lvWDefBoth") && ctl("lvWDefV") && ctl("lvWDefH") &&
          ctl("lvW8Both") && ctl("lvW8V") && ctl("lvW8H"),
          "listview wheel regression controls found");
    checkWheelBounds("lvWDefBoth", 202.f, 154.f, true, true, "default14 both wheel range 202/154");
    checkWheelBounds("lvWDefV", 188.f, 0.f, true, false, "default14 vOnly wheel range 188/0");
    checkWheelBounds("lvWDefH", 0.f, 140.f, false, true, "default14 hOnly wheel range 0/140");
    checkWheelBounds("lvW8Both", 196.f, 148.f, true, true, "embedded8 both wheel range 196/148");
    checkWheelBounds("lvW8V", 188.f, 0.f, true, false, "embedded8 vOnly wheel range 188/0");
    checkWheelBounds("lvW8H", 0.f, 140.f, false, true, "embedded8 hOnly wheel range 0/140");

    // 独立 ScrollBar：仅 thickness
    if (sb) {
        float v = 0.0f;
        CHECK(sb->getFloatProperty(PropertyNames::kThickness, v) && std::fabs(v - 18.0f) < 0.01f,
              "standalone scroll-bar thickness 18");
        CHECK(sb->setFloatProperty(PropertyNames::kThickness, 20.0f) == 1 &&
              sb->getFloatProperty(PropertyNames::kThickness, v) && std::fabs(v - 20.0f) < 0.01f,
              "standalone scroll-bar thickness set 20");
        CHECK(sb->setFloatProperty("scrollbar-thickness", 8.0f) == 0 &&
              sb->getFloatProperty("scrollbar-thickness", v) == 0,
              "standalone scroll-bar old key fails");
        CHECK(std::fabs(sb->getRect().width - 20.0f) < 0.01f, "standalone vertical thickness updates rect width");
    }

    // 主题：显式 > 主题；class 精确命中；默认/主题未声明保持
    const char* themeA = R"({"styles":[
        {"selector":"scroll-bar","declarations":{"thickness":"15"}},
        {"selector":"scroll-bar.textarea-scrollbar","declarations":{"thickness":"6"}},
        {"selector":"scroll-bar.listview-scrollbar","declarations":{"thickness":"5"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeA) == 1, "apply scrollbar theme A");
    CHECK(barThickness(tv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 12.0f) < 0.01f,
          "explicit tree thickness survives theme");
    CHECK(barThickness(lv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 9.0f) < 0.01f,
          "explicit list thickness survives theme");
    CHECK(barThickness(ta, PropertyNames::kScrollBarProp, th) && std::fabs(th - 10.0f) < 0.01f,
          "explicit text-area thickness survives class theme");
    CHECK(barThickness(ce, PropertyNames::kScrollBarProp, th) && std::fabs(th - 11.0f) < 0.01f,
          "explicit code-editor thickness survives theme");
    CHECK(barThickness(cb, PropertyNames::kListScrollBar, th) && std::fabs(th - 6.0f) < 0.01f,
          "explicit combo thickness survives theme");
    CHECK(tvBar && tvBar->getColorProperty(PropertyNames::kTrack, c) && hx(c) == "#010203FF",
          "explicit bar color survives theme");

    // 无显式厚度的宿主继承主题 class（ta2 无显式 -> 6；ta3 显式 8 -> 保持 8）
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeA) == 1, "re-apply scrollbar theme A for ta2/ta3");
    CHECK(barThickness(ta2, PropertyNames::kScrollBarProp, th) && std::fabs(th - 6.0f) < 0.01f,
          "theme class textarea-scrollbar thickness 6 on ta2");
    CHECK(barThickness(ta3, PropertyNames::kScrollBarProp, th) && std::fabs(th - 8.0f) < 0.01f,
          "explicit embedded thickness 8 survives late theme on ta3");
    const char* themeB = R"({"styles":[
        {"selector":"scroll-bar","declarations":{"thickness":"14"}},
        {"selector":"scroll-bar.listview-scrollbar","declarations":{"thickness":"4"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeB) == 1, "apply scrollbar theme B");
    CHECK(barThickness(ta2, PropertyNames::kScrollBarProp, th) && std::fabs(th - 14.0f) < 0.01f,
          "theme B generic thickness 14 on ta2");
    CHECK(barThickness(ta3, PropertyNames::kScrollBarProp, th) && std::fabs(th - 8.0f) < 0.01f,
          "explicit embedded thickness still 8 on ta3");
    CHECK(barThickness(lv, PropertyNames::kScrollBarProp, th) && std::fabs(th - 9.0f) < 0.01f,
          "explicit list thickness still 9");
    // 默认厚度（新实例无主题时 16；ListView 14 由主题未声明时保留）
    printf("== CR20261230002 embedded scrollbar checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class EmbScrollApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_embedded_scrollbar"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(16, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (!g_done) { g_done = true; runChecks(); }
        ++g_frame;
    }
    void onQuit() override {
        printf("---- CR20261230002 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<EmbScrollApp>(argc, argv);
}
