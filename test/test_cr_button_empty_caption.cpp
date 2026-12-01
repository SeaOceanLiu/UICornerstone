// CR20261127003：Button 空 caption 懒创建/复用内嵌 caption-label
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "Label.h"
#include "LayoutParser.h"
#include "ListView.h"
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

bool g_done = false;
int g_frame = 0;

Button* buttonOf(UIControlHandle h) {
    return dynamic_cast<Button*>(static_cast<Control*>(h));
}
Label* labelOf(UIControlHandle h) {
    return dynamic_cast<Label*>(static_cast<Control*>(h));
}
UIControlHandle ptrOf(UIControlHandle h, const char* key = PropertyNames::kCaptionLabel) {
    void* p = nullptr;
    if (!UICornerstone_GetPtr(g_uiInstance, h, key, &p)) return nullptr;
    return reinterpret_cast<UIControlHandle>(p);
}
string strProp(UIControlHandle h, const char* key) {
    char buf[512];
    int len = 0;
    buf[0] = '\0';
    if (!UICornerstone_GetString(g_uiInstance, h, key, buf, (int)sizeof(buf), &len)) return "<fail>";
    return string(buf, (len >= 0 && len < (int)sizeof(buf)) ? (size_t)len : strlen(buf));
}
string enumProp(UIControlHandle h, const char* key) {
    char buf[128];
    buf[0] = '\0';
    if (!UICornerstone_GetEnum(g_uiInstance, h, key, buf, (int)sizeof(buf))) return "<fail>";
    return string(buf);
}
bool colorIs(UIControlHandle h, const char* key, int r, int g, int b, int a) {
    UIColor c{};
    if (!UICornerstone_GetColor(g_uiInstance, h, key, &c)) return false;
    return c.r == r && c.g == g && c.b == b && c.a == a;
}
shared_ptr<Event> mouseEvent(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) {
        ev->mousePos = {x, y};
    } else {
        ev->mouseButton = {x, y, MouseButton::Left};
    }
    return ev;
}

void runChecks() {
    // T1/T16/T12：空 caption GetPtr 懒创建、幂等、C++ 查询无副作用
    UIControlHandle btn = UICornerstone_CreateButton(g_uiInstance, "", 20, 20, 180, 36, 1, 1);
    CHECK(btn != nullptr, "T1 CreateButton empty");
    auto* b1 = buttonOf(btn);
    CHECK(b1 != nullptr && b1->getCaptionLabel() == nullptr,
          "T12 getCaptionLabel is pure query (null before GetPtr)");

    UIControlHandle cap = ptrOf(btn);
    CHECK(cap != nullptr, "T1 GetPtr(caption-label) lazily creates");
    CHECK(labelOf(cap) != nullptr, "T1 handle is a Label");
    CHECK(ptrOf(btn) == cap, "T16 GetPtr idempotent (same handle)");
    CHECK(UICornerstone_SetString(g_uiInstance, btn, "caption", "") == 1, "T16 setCaption empty accepted");
    CHECK(ptrOf(btn) == cap, "T16 setCaption(\"\") keeps Label");

    // T2：直设内嵌属性 → 改 caption → 读回保持
    CHECK(UICornerstone_SetEnum(g_uiInstance, cap, "align", "top-left") == 1, "T2 SetEnum align");
    CHECK(UICornerstone_SetInt(g_uiInstance, cap, "font-size", 22) == 1, "T2 SetInt font-size");
    CHECK(UICornerstone_SetInt(g_uiInstance, cap, "line-height", 30) == 1, "T2 SetInt line-height");
    UIColor red{255, 0, 0, 255};
    CHECK(UICornerstone_SetColor(g_uiInstance, cap, "text", red) == 1, "T2 SetColor text");
    CHECK(enumProp(cap, "align") == "top-left", "T2 align readback");
    int iv = 0;
    CHECK(UICornerstone_GetInt(g_uiInstance, cap, "font-size", &iv) == 1 && iv == 22, "T2 font-size readback");
    CHECK(UICornerstone_GetInt(g_uiInstance, cap, "line-height", &iv) == 1 && iv == 30, "T2 line-height readback");
    CHECK(colorIs(cap, "text", 255, 0, 0, 255), "T2 text color readback");

    CHECK(UICornerstone_SetString(g_uiInstance, btn, "caption", "Hello") == 1, "T2 set caption Hello");
    CHECK(strProp(btn, "caption") == "Hello", "T2 caption readback");
    CHECK(ptrOf(btn) == cap, "T2 caption change keeps handle");
    CHECK(enumProp(cap, "align") == "top-left", "T2 align survives caption change");
    CHECK(UICornerstone_GetInt(g_uiInstance, cap, "font-size", &iv) == 1 && iv == 22,
          "T2 font-size survives caption change");
    CHECK(UICornerstone_GetInt(g_uiInstance, cap, "line-height", &iv) == 1 && iv == 30,
          "T2 line-height survives caption change");
    CHECK(colorIs(cap, "text", 255, 0, 0, 255), "T2 color survives caption change");

    // T3：清空文本不销毁 Label，属性保持
    CHECK(UICornerstone_SetString(g_uiInstance, btn, "caption", "") == 1, "T3 clear caption");
    CHECK(strProp(btn, "caption").empty(), "T3 caption empty readback");
    CHECK(ptrOf(btn) == cap, "T3 empty keeps same Label");
    CHECK(enumProp(cap, "align") == "top-left", "T3 align survives clear");
    CHECK(UICornerstone_GetInt(g_uiInstance, cap, "font-size", &iv) == 1 && iv == 22,
          "T3 font-size survives clear");

    // T11/T17：句柄直写 caption → Button 实时读回；nullptr 显式移除后可再懒创建
    CHECK(UICornerstone_SetString(g_uiInstance, cap, "caption", "direct") == 1, "T11 direct Label caption");
    CHECK(strProp(btn, "caption") == "direct", "T11 Button reads live Label caption");
    CHECK(b1 != nullptr && b1->getCaption() == "direct", "T11 getCaption live");
    b1->setCaptionLabel(nullptr);
    CHECK(b1->getCaptionLabel() == nullptr, "T17 setCaptionLabel(nullptr) removes");
    CHECK(b1->getCaption() == "direct", "T17 last caption preserved");
    UIControlHandle capRebuilt = ptrOf(btn);
    CHECK(capRebuilt != nullptr && labelOf(capRebuilt) != nullptr, "T17 GetPtr recreates after nullptr");
    CHECK(labelOf(capRebuilt)->getCaption() == "direct", "T17 recreated Label keeps caption text");

    // T7：懒创建快照宿主字体/颜色/阴影；创建后宿主 setter 继续同步
    UIControlHandle btnTheme = UICornerstone_CreateButton(g_uiInstance, "", 220, 20, 180, 36, 1, 1);
    CHECK(btnTheme != nullptr, "T7 create host-snapshot button");
    CHECK(UICornerstone_SetInt(g_uiInstance, btnTheme, "font-size", 20) == 1, "T7 host font-size 20");
    UIColor green{0, 200, 0, 255};
    CHECK(UICornerstone_SetColor(g_uiInstance, btnTheme, "text", green) == 1, "T7 host text color");
    CHECK(UICornerstone_SetFloat(g_uiInstance, btnTheme, "shadow-offset-x", 3.0f) == 1, "T7 host shadow offset");
    CHECK(UICornerstone_SetBool(g_uiInstance, btnTheme, "shadow", 1) == 1, "T7 host shadow enable");
    UIControlHandle capTheme = ptrOf(btnTheme);
    CHECK(capTheme != nullptr, "T7 GetPtr creates with host snapshot");
    CHECK(UICornerstone_GetInt(g_uiInstance, capTheme, "font-size", &iv) == 1 && iv == 20,
          "T7 lazy Label font-size = host");
    CHECK(colorIs(capTheme, "text", 0, 200, 0, 255), "T7 lazy Label text color = host");
    float fv = 0;
    CHECK(UICornerstone_GetFloat(g_uiInstance, capTheme, "shadow-offset-x", &fv) == 1 && std::fabs(fv - 3.0f) < 0.01f,
          "T7 lazy Label shadow offset = host");
    int bv = 0;
    CHECK(UICornerstone_GetBool(g_uiInstance, capTheme, "shadow", &bv) == 1 && bv == 1,
          "T7 lazy Label shadow enable = host");
    CHECK(UICornerstone_SetInt(g_uiInstance, btnTheme, "font-size", 24) == 1, "T7 host font-size 24");
    CHECK(UICornerstone_GetInt(g_uiInstance, capTheme, "font-size", &iv) == 1 && iv == 24,
          "T7 existing Label follows host setter");

    // T8/T9：content-padding 内矩形、缩放、空热区、点击
    UIControlHandle btnLayout = UICornerstone_CreateButton(g_uiInstance, "", 20, 80, 200, 40, 2, 2);
    CHECK(btnLayout != nullptr, "T8 create layout button");
    CHECK(UICornerstone_SetContentPadding(g_uiInstance, btnLayout, 10, 5, 10, 5) == 1,
          "T8 set content padding");
    UIControlHandle capLayout = ptrOf(btnLayout);
    auto* layoutLabel = labelOf(capLayout);
    CHECK(layoutLabel != nullptr, "T8 layout label exists");
    if (layoutLabel) {
        SRect lr = layoutLabel->getRect();
        CHECK(std::fabs(lr.left - 10.0f) < 0.01f && std::fabs(lr.top - 5.0f) < 0.01f &&
              std::fabs(lr.width - 180.0f) < 0.01f && std::fabs(lr.height - 30.0f) < 0.01f,
              "T8 lazy Label uses content-padding rect");
        CHECK(layoutLabel->getHotRect().width == 0.0f, "T9 empty Label hotRect width zero");
    }
    auto* layoutBtn = buttonOf(btnLayout);
    CHECK(layoutBtn != nullptr && layoutBtn->getCaptionRect().width == 0.0f,
          "T8 getCaptionRect empty -> zero");
    CHECK(layoutBtn != nullptr && layoutBtn->getCaptionRect().height == 0.0f,
          "T8 getCaptionRect empty height zero");

    int clicks = 0;
    if (layoutBtn) {
        layoutBtn->setOnClick([&clicks](shared_ptr<Button>) { ++clicks; });
        SRect r = layoutBtn->getDrawRect();
        const float cx = r.left + r.width * 0.5f;
        const float cy = r.top + r.height * 0.5f;
        BENCH->handleEvent(mouseEvent(EventType::MouseMove, cx, cy));
        CHECK(layoutBtn->getState() == ControlState::Hover, "T9 hover with empty Label");
        BENCH->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        CHECK(layoutBtn->getState() == ControlState::Pressed, "T9 pressed with empty Label");
        BENCH->handleEvent(mouseEvent(EventType::MouseUp, cx, cy));
        CHECK(clicks == 1, "T9 click consumed by Button (empty Label does not block)");
        CHECK(layoutBtn->getState() == ControlState::Normal, "T9 release restores normal");

        CHECK(UICornerstone_SetString(g_uiInstance, btnLayout, "caption", "Hi") == 1, "T8 set caption Hi");
        CHECK(layoutBtn->getCaptionRect().width > 0.0f, "T8 non-empty getCaptionRect non-zero");
        CHECK(layoutLabel && std::fabs(layoutLabel->getScaleXX() - 2.0f) < 0.01f &&
              std::fabs(layoutLabel->getScaleYY() - 2.0f) < 0.01f,
              "T8 Label follows Button composite scale");
    }

    // T1b：复刻 slot_canvas_probe.csd 的 ListView cellControl 空 caption Button
    const char* listJson = R"({"controls":[{"type":"list-view","id":"cr27003_lv",
      "rect":{"x":420,"y":20,"w":320,"h":140},
      "columns":[{"title":"A","width":160},{"title":"B","width":160}],
      "rows":[{"id":"lr1","cells":["Alpha","1"]},
              {"id":"lr2","cells":["Beta","2"],"cellControls":[
                {"col":1,"layout":"leading","control":{"type":"button","caption":"",
                 "colors":{"background":{"normal":"#FF0000FF","hover":"#FF00FFFF"}}}}]}]}]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, listJson) == 1, "T1b load ListView cellControls layout");
    UIControlHandle lv = UICornerstone_FindControl(g_uiInstance, "cr27003_lv");
    CHECK(lv != nullptr, "T1b ListView found");
    UIControlHandle cellBtn = lv ? UICornerstone_ListViewGetCellControl(g_uiInstance, lv, 1, 1) : nullptr;
    CHECK(cellBtn != nullptr, "T1b empty-caption cell Button found");
    UIControlHandle cellCap = cellBtn ? ptrOf(cellBtn) : nullptr;
    CHECK(cellCap != nullptr && labelOf(cellCap) != nullptr, "T1b cell Button caption-label valid");

    // T4/T4b/T4c/T5：JSON 路径（空 caption、顶层回退、宿主字体/颜色转发）
    const char* jsonT4 = R"({"controls":[
      {"type":"button","id":"cr27003_t4","rect":{"x":20,"y":140,"w":180,"h":36},
       "caption":"","caption-label":{"caption":"","alignment":"top-left","font":{"size":20},"line-height":24}},
      {"type":"button","id":"cr27003_t4b","rect":{"x":220,"y":140,"w":180,"h":36},
       "caption":"Host","caption-label":{"alignment":"top-left","font":{"size":20}}},
      {"type":"button","id":"cr27003_t4b2","rect":{"x":420,"y":140,"w":180,"h":36},
       "caption":"Host","caption-label":{"caption":""}},
      {"type":"button","id":"cr27003_t4c","rect":{"x":20,"y":190,"w":180,"h":36},
       "caption":"","font-size":22,"colors":{"text":"#FF0000FF"},"caption-label":{"alignment":"top-left"}},
      {"type":"button","id":"cr27003_t4c2","rect":{"x":220,"y":190,"w":180,"h":36},
       "caption":"","font-size":22,"colors":{"text":"#FF0000FF"},
       "caption-label":{"font":{"size":18},"colors":{"text":"#00FF00FF"}}},
      {"type":"button","id":"cr27003_t4d","rect":{"x":420,"y":190,"w":180,"h":36},
       "caption":"","font":{"name":"maplemono-nf-cn-regular","size":22},
       "caption-label":{"alignment":"top-left"}},
      {"type":"button","id":"cr27003_t5","rect":{"x":620,"y":140,"w":180,"h":36},"caption":"X"}
    ]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, jsonT4) == 1, "T4 load JSON layouts");
    UIControlHandle j4 = UICornerstone_FindControl(g_uiInstance, "cr27003_t4");
    UIControlHandle j4cap = j4 ? ptrOf(j4) : nullptr;
    CHECK(j4cap != nullptr, "T4 empty caption + caption-label Label exists");
    CHECK(j4cap && labelOf(j4cap)->getCaption().empty(), "T4 empty caption kept");
    CHECK(j4cap && labelOf(j4cap)->getAlignmentMode() == AlignmentMode::AM_TOP_LEFT,
          "T4 alignment applied");
    CHECK(j4cap && labelOf(j4cap)->getFontSize() == 20, "T4 font-size applied");
    CHECK(j4cap && labelOf(j4cap)->getLineHeight() == 24, "T4 line-height applied");

    UIControlHandle j4b = UICornerstone_FindControl(g_uiInstance, "cr27003_t4b");
    UIControlHandle j4bcap = j4b ? ptrOf(j4b) : nullptr;
    CHECK(j4bcap && labelOf(j4bcap)->getCaption() == "Host", "T4b missing inner caption falls back to host");
    UIControlHandle j4b2 = UICornerstone_FindControl(g_uiInstance, "cr27003_t4b2");
    UIControlHandle j4b2cap = j4b2 ? ptrOf(j4b2) : nullptr;
    CHECK(j4b2cap && labelOf(j4b2cap)->getCaption().empty(), "T4b explicit empty inner caption wins");

    UIControlHandle j4c = UICornerstone_FindControl(g_uiInstance, "cr27003_t4c");
    UIControlHandle j4ccap = j4c ? ptrOf(j4c) : nullptr;
    CHECK(j4ccap && labelOf(j4ccap)->getFontSize() == 22, "T4c host font-size forwarded");
    CHECK(j4ccap && colorIs(j4ccap, "text", 255, 0, 0, 255), "T4c host text color forwarded");
    UIControlHandle j4c2 = UICornerstone_FindControl(g_uiInstance, "cr27003_t4c2");
    UIControlHandle j4c2cap = j4c2 ? ptrOf(j4c2) : nullptr;
    CHECK(j4c2cap && labelOf(j4c2cap)->getFontSize() == 18, "T4c inner font-size wins");
    CHECK(j4c2cap && colorIs(j4c2cap, "text", 0, 255, 0, 255), "T4c inner color wins");
    UIControlHandle j4d = UICornerstone_FindControl(g_uiInstance, "cr27003_t4d");
    UIControlHandle j4dcap = j4d ? ptrOf(j4d) : nullptr;
    CHECK(j4dcap && labelOf(j4dcap)->getFontName() == FontName::MapleMono_NF_CN_Regular,
          "T4c host font name forwarded");

    UIControlHandle j5 = UICornerstone_FindControl(g_uiInstance, "cr27003_t5");
    UIControlHandle j5cap = j5 ? ptrOf(j5) : nullptr;
    CHECK(j5cap && labelOf(j5cap)->getCaption() == "X", "T5 non-empty caption creates Label");
    CHECK(j5 && ptrOf(j5) == j5cap, "T5 GetPtr reuses auto-created Label");

    // T6：parser 两阶段（未挂树 → addControl）+ setRect 后 Label 字段/矩形保持
    LayoutParser parser;
    auto root = parser.parseLayout(R"({"controls":[{"type":"button","id":"cr27003_t6",
      "rect":{"x":0,"y":0,"w":180,"h":36},"caption":"",
      "caption-label":{"alignment":"bottom-right","font":{"size":19},"line-height":27}}]})");
    CHECK(root != nullptr, "T6 parse layout");
    if (root) {
        BENCH->addControl(root);
        auto t6 = dynamic_pointer_cast<Button>(parser.findControlById("cr27003_t6"));
        CHECK(t6 != nullptr, "T6 parsed Button found");
        if (t6) {
            void* hp = nullptr;
            CHECK(t6->getPtrProperty(PropertyNames::kCaptionLabel, hp) == 1 && hp != nullptr,
                  "T6 caption-label after context attach");
            auto* t6cap = dynamic_cast<Label*>(static_cast<Control*>(hp));
            CHECK(t6cap && t6cap->getAlignmentMode() == AlignmentMode::AM_BOTTOM_RIGHT &&
                  t6cap->getFontSize() == 19 && t6cap->getLineHeight() == 27,
                  "T6 fields survive recreate");
            t6->setRect(SRect(40, 40, 220, 44));
            CHECK(t6cap && std::fabs(t6cap->getRect().width - 220.0f) < 0.01f &&
                  std::fabs(t6cap->getRect().height - 44.0f) < 0.01f,
                  "T6 label rect follows setRect");
        }
    }

    // T10：读回字段 → 组装等价 JSON → 再加载比较
    if (j4cap) {
        const string align = enumProp(j4cap, "align");
        int fs = 0, lh = 0;
        UICornerstone_GetInt(g_uiInstance, j4cap, "font-size", &fs);
        UICornerstone_GetInt(g_uiInstance, j4cap, "line-height", &lh);
        UIColor c{};
        UICornerstone_GetColor(g_uiInstance, j4cap, "text", &c);
        char roundJson[768];
        snprintf(roundJson, sizeof(roundJson),
                 "{\"controls\":[{\"type\":\"button\",\"id\":\"cr27003_t10\","
                 "\"rect\":{\"x\":0,\"y\":0,\"w\":180,\"h\":36},\"caption\":\"\","
                 "\"caption-label\":{\"caption\":\"\",\"alignment\":\"%s\","
                 "\"font\":{\"size\":%d},\"line-height\":%d,"
                 "\"colors\":{\"text\":\"#%02X%02X%02X%02X\"}}}]}",
                 align.c_str(), fs, lh, c.r, c.g, c.b, c.a);
        CHECK(UICornerstone_LoadLayout(g_uiInstance, roundJson) == 1, "T10 reload readback JSON");
        UIControlHandle j10 = UICornerstone_FindControl(g_uiInstance, "cr27003_t10");
        UIControlHandle j10cap = j10 ? ptrOf(j10) : nullptr;
        CHECK(j10cap && labelOf(j10cap)->getAlignmentMode() == AlignmentMode::AM_TOP_LEFT &&
              labelOf(j10cap)->getFontSize() == 20 && labelOf(j10cap)->getLineHeight() == 24,
              "T10 readback values round-trip");
    }

    printf("---- CR20261127003 button empty caption: pass=%d fail=%d ----\n", g_pass, g_fail);
}

} // namespace

class ButtonEmptyCaptionApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_button_empty_caption");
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
    return TestRunMain<ButtonEmptyCaptionApp>(argc, argv);
}
