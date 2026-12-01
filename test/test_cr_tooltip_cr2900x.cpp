// CR20261129001/002/003：Tooltip 合成、主题 padding、控件级 tooltip + Provider
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "Label.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "Tooltip.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

shared_ptr<Label> g_label;
shared_ptr<Label> g_disabled;
shared_ptr<Button> g_button;
string g_jsonTip;
shared_ptr<Label> g_jsonLabel;

int g_providerCalls = 0;
int g_providerMode = 0;   // 0=keep 1=replace -1=suppress

int ProviderCb(void*, UIControlHandle, const char* key, const char* defText, char* out, int cap) {
    ++g_providerCalls;
    (void)key;
    if (g_providerMode > 0) {
        string s = string("P:") + (defText ? defText : "");
        if (cap <= 0) return (int)s.size() + 1;
        if (cap < (int)s.size() + 1) return (int)s.size() + 1;
        memcpy(out, s.c_str(), s.size() + 1);
        return (int)s.size();
    }
    if (g_providerMode < 0) return -1;
    return 0;
}

int g_reenterSetResult = -1;
int g_reenterDismissResult = -1;
int ReenterCb(void*, UIControlHandle, const char*, const char*, char*, int) {
    g_reenterSetResult = UICornerstone_SetTooltipProvider(g_uiInstance, nullptr, nullptr);
    g_reenterDismissResult = UICornerstone_DismissTooltip(g_uiInstance);
    return 0;
}

// CR20261129004：延迟 Dismiss / 离开再进入 / Replace 刷新
int g_dismissCalls = 0;
int DismissCb(void*, UIControlHandle, const char*, const char*, char*, int) {
    ++g_dismissCalls;
    UICornerstone_DismissTooltip(g_uiInstance);
    return 0;
}
int g_replaceCalls = 0;
int ReplaceCounterCb(void*, UIControlHandle, const char*, const char*, char* out, int cap) {
    ++g_replaceCalls;
    std::string s = "R" + std::to_string(g_replaceCalls);
    if (cap <= 0) return (int)s.size() + 1;
    if (cap < (int)s.size() + 1) return (int)s.size() + 1;
    memcpy(out, s.c_str(), s.size() + 1);
    return (int)s.size();
}

void setup() {
    UICornerstone_SetTooltipDelay(g_uiInstance, 0);
    UICornerstone_SetTooltipMaxWidth(g_uiInstance, 200.0f);

    g_label = make_shared<Label>(nullptr, SRect(20, 20, 120, 24));
    g_label->setFontSize(18);
    g_label->setEnableExpand(false);
    g_label->setCaption("截断提示文本示例");
    BENCH->addControl(g_label);
    g_label->create();

    g_button = make_shared<Button>(nullptr, SRect(20, 60, 120, 32));
    g_button->setCaption("这是一个很长很长会被截断的按钮标题");
    BENCH->addControl(g_button);
    g_button->create();
    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_button.get()), "tooltip", "BTN-TIP");

    g_disabled = make_shared<Label>(nullptr, SRect(20, 100, 120, 24));
    g_disabled->setFontSize(18);
    g_disabled->setEnableExpand(false);
    g_disabled->setCaption("禁用控件的显式提示仍然显示");
    BENCH->addControl(g_disabled);
    g_disabled->create();
    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_disabled.get()), "tooltip", "DIS-TIP");
    g_disabled->setEnable(false);

    // JSON 布局 tooltip 键
    const char* layout = R"({"controls":[
        {"type":"label","id":"lbl_json","rect":{"x":20,"y":140,"w":120,"h":24},
         "caption":"JSON-CAPTION","font-size":18,"tooltip":"JSON-TIP"}
    ]})";
    int lr = UICornerstone_LoadLayout(g_uiInstance, layout);
    for (auto& ch : BENCH->getChildren()) {
        auto* lb = dynamic_cast<Label*>(ch.get());
    }
    for (auto& ch : BENCH->getChildren()) {
        auto* lb = dynamic_cast<Label*>(ch.get());
        if (lb && lb->getCaption() == "JSON-CAPTION") {
            g_jsonLabel = dynamic_pointer_cast<Label>(ch);
            break;
        }
    }
    char jbuf[64] = {0};
    int jlen = 0;
    if (g_jsonLabel &&
        UICornerstone_GetString(g_uiInstance, static_cast<Control*>(g_jsonLabel.get()),
                                "tooltip", jbuf, (int)sizeof(jbuf), &jlen))
        g_jsonTip = jbuf;
}

void applyTheme(const char* paddingDecl) {
    string json = string("{\"styles\":[{\"selector\":\".tooltip\",\"declarations\":{\"padding\":") +
                   paddingDecl + "}}]}";
    UICornerstone_ApplyTheme(g_uiInstance, json.c_str());
}

void applyThemeFontOnly(int size) {
    string json = string("{\"styles\":[{\"selector\":\".tooltip\",\"declarations\":{\"font-size\":") +
                   std::to_string(size) + "}}]}";
    UICornerstone_ApplyTheme(g_uiInstance, json.c_str());
}

void hoverLabel() {
    SRect r = g_label->getDrawRect();
    UICornerstone_Debug_SetMousePosition(g_uiInstance, r.left + 10.0f, r.top + 10.0f);
}

void runChecks() {
    auto* tip = g_uiInstance->tooltip.get();
    CHECK(tip != nullptr, "tooltip manager exists");
    if (!tip) return;

    // ── 29003-A：自动截断 → 显式压制 → 清空回退 ──
    hoverLabel();
    BENCH->draw();
    CHECK(tip->isVisible(), "A1 auto truncation tooltip shows");
    CHECK(tip->getVisibleText() == "截断提示文本示例", "A2 auto text is full caption");

    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "LBL-TIP");
    char tbuf[64] = {0};
    int tlen = 0;
    CHECK(UICornerstone_GetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip",
                                  tbuf, (int)sizeof(tbuf), &tlen) &&
          string(tbuf) == "LBL-TIP", "A3 SetString/GetString tooltip");
    BENCH->draw();
    CHECK(tip->isVisible() && tip->getVisibleText() == "LBL-TIP", "A4 explicit suppresses auto");

    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "");
    BENCH->draw();
    CHECK(tip->isVisible() && tip->getVisibleText() != "LBL-TIP", "A5 empty falls back to auto");

    // ── 29003-B：Provider Keep/Replace/Suppress + 缓存 ──
    CHECK(UICornerstone_SetTooltipProvider(g_uiInstance, &ProviderCb, nullptr) == 1, "B1 provider set");
    g_providerCalls = 0;
    g_providerMode = 0;
    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "KEEP-TIP");
    BENCH->draw();
    CHECK(tip->isVisible() && tip->getVisibleText() == "KEEP-TIP", "B2 keep uses default");
    const int callsAfterFirst = g_providerCalls;
    BENCH->draw();
    CHECK(g_providerCalls == callsAfterFirst, "B3 provider same candidate cached");

    g_providerMode = 1;
    g_providerCalls = 0;
    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "REP-TIP");
    BENCH->draw();
    CHECK(tip->isVisible() && tip->getVisibleText() == "P:REP-TIP", "B4 replace text");
    CHECK(g_providerCalls == 1, "B5 replace called once");

    g_providerMode = -1;
    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "SUP-TIP");
    BENCH->draw();
    CHECK(!tip->isVisible(), "B6 suppress hides");

    CHECK(UICornerstone_SetTooltipProvider(g_uiInstance, nullptr, nullptr) == 1, "B7 provider clear");
    BENCH->draw();
    CHECK(tip->isVisible() && tip->getVisibleText() == "SUP-TIP", "B8 clear restores static");

    // ── 29003-C：disabled / 内部 caption / JSON ──
    {
        SRect r = g_disabled->getDrawRect();
        UICornerstone_Debug_SetMousePosition(g_uiInstance, r.left + 5.0f, r.top + 5.0f);
        BENCH->draw();
        CHECK(tip->isVisible() && tip->getVisibleText() == "DIS-TIP", "C1 disabled shows explicit tooltip");
    }
    {
        SRect r = g_button->getDrawRect();
        UICornerstone_Debug_SetMousePosition(g_uiInstance, r.left + 20.0f, r.top + 10.0f);
        BENCH->draw();
        CHECK(tip->isVisible() && tip->getVisibleText() == "BTN-TIP", "C2 internal caption does not override host");
    }
    CHECK(g_jsonTip == "JSON-TIP", "C3 JSON tooltip parsed");
    {
        CHECK(g_jsonLabel != nullptr, "C4 json control found");
        if (g_jsonLabel) {
            SRect jr = g_jsonLabel->getDrawRect();
            UICornerstone_Debug_SetMousePosition(g_uiInstance, jr.left + 5.0f, jr.top + 5.0f);
            BENCH->draw();
            CHECK(tip->isVisible() && tip->getVisibleText() == "JSON-TIP", "C5 JSON tooltip shows");
        }
    }

    // ── 29003-D：Provider 重入 ──
    {
        UICornerstone_SetTooltipProvider(g_uiInstance, &ReenterCb, nullptr);
        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "REENTER-TIP");
        hoverLabel();
        BENCH->draw();
        CHECK(g_reenterSetResult == 0, "D1 SetTooltipProvider in callback rejected");
        CHECK(g_reenterDismissResult == 1, "D2 Dismiss in callback accepted");
        CHECK(!tip->isVisible(), "D3 pending dismiss applied, current frame hidden");
        UICornerstone_SetTooltipProvider(g_uiInstance, nullptr, nullptr);
    }

    // ── 29002：主题 padding（默认 / 0 / "16 12" / 对象 / 3 值忽略） ──
    {
        hoverLabel();
        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "");
        BENCH->draw();
        CHECK(tip->isVisible(), "P1 visible before theme");
        const float wDef = tip->getOverlayRect().width;
        const float hDef = tip->getOverlayRect().height;

        applyTheme("0");
        BENCH->draw();
        CHECK(tip->isVisible(), "P2 visible after padding:0");
        const float w0 = tip->getOverlayRect().width, h0 = tip->getOverlayRect().height;
        CHECK(wDef - w0 >= 14.0f && wDef - w0 <= 18.0f, "P3 padding:0 removes ~16px width");
        CHECK(hDef - h0 >= 10.0f && hDef - h0 <= 14.0f, "P4 padding:0 removes ~12px height");

        applyTheme("\"12 16\"");   // v h → 上下 12、左右 16
        BENCH->draw();
        CHECK(std::fabs((tip->getOverlayRect().width - wDef) - 16.0f) < 2.0f, "P5 2-value v h width +16");
        CHECK(std::fabs((tip->getOverlayRect().height - hDef) - 12.0f) < 2.0f, "P6 2-value v h height +12");

        applyTheme("{\"left\":16,\"top\":8,\"right\":16,\"bottom\":8}");
        BENCH->draw();
        CHECK(std::fabs((tip->getOverlayRect().width - wDef) - 16.0f) < 2.0f, "P7 object padding width");
        CHECK(std::fabs((tip->getOverlayRect().height - hDef) - 4.0f) < 2.0f, "P8 object padding height");

        applyTheme("\"1 2 3\"");
        BENCH->draw();
        CHECK(std::fabs(tip->getOverlayRect().width - wDef) < 2.0f,
              "P9 3-value ignored -> default baseline (CR29004 reset)");

        applyTheme("\"6 8\"");   // v h → 上下 6、左右 8（默认）
        BENCH->draw();
        CHECK(std::fabs(tip->getOverlayRect().width - wDef) < 2.0f, "P10 default padding restored");
    }

    // ── 29001：A1 根级帧号门控 ──
    {
        hoverLabel();
        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "");
        BENCH->draw();
        CHECK(tip->isVisible(), "R1 tooltip visible");
        tip->drawOverlay();
        CHECK(tip->wasDrawnThisFrame(), "R2 drawn this frame");

        ++g_uiInstance->rootFrame;   // 模拟 Present（本帧未再 Render）
        tip->drawOverlay();
        CHECK(!tip->wasDrawnThisFrame(), "R3 no stale draw after frame advance");

        BENCH->draw();
        tip->drawOverlay();
        CHECK(tip->wasDrawnThisFrame(), "R4 re-render restores draw");

        BENCH->setVisible(false);
        BENCH->draw();
        CHECK(!tip->isVisible(), "R5 hidden bench hides tooltip");
        BENCH->setVisible(true);
        BENCH->draw();
        CHECK(tip->isVisible(), "R6 restore shows again");
    }

    // ── 29004-E：Provider 延迟 Dismiss / 离开再进入 / Replace 刷新 / 极端 padding ──
    {
        UICornerstone_SetTooltipProvider(g_uiInstance, &DismissCb, nullptr);
        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "DISM-TIP");
        g_dismissCalls = 0;
        UICornerstone_Debug_SetMousePosition(g_uiInstance, 900.0f, 700.0f);
        BENCH->draw();
        hoverLabel();
        BENCH->draw();
        CHECK(g_dismissCalls == 1 && !tip->isVisible(), "E1 provider dismiss hides current frame");
        BENCH->draw();
        CHECK(!tip->isVisible(), "E2 next frame still hidden (dismissedKey)");
        CHECK(g_dismissCalls == 1, "E3 no re-call while still hovered");
        UICornerstone_Debug_SetMousePosition(g_uiInstance, 900.0f, 700.0f);
        BENCH->draw();
        hoverLabel();
        BENCH->draw();
        CHECK(g_dismissCalls == 2, "E4 leave and re-enter re-calls provider");
        CHECK(!tip->isVisible(), "E5 dismiss applies again after re-enter");
        UICornerstone_SetTooltipProvider(g_uiInstance, nullptr, nullptr);

        g_providerMode = -1;
        g_providerCalls = 0;
        UICornerstone_SetTooltipProvider(g_uiInstance, &ProviderCb, nullptr);
        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "SUP2-TIP");
        UICornerstone_Debug_SetMousePosition(g_uiInstance, 900.0f, 700.0f);
        BENCH->draw();
        hoverLabel();
        BENCH->draw();
        CHECK(g_providerCalls == 1 && !tip->isVisible(), "E6 suppress hides");
        UICornerstone_Debug_SetMousePosition(g_uiInstance, 900.0f, 700.0f);
        BENCH->draw();
        hoverLabel();
        BENCH->draw();
        CHECK(g_providerCalls == 2 && !tip->isVisible(), "E7 suppress re-queried after leave");
        UICornerstone_SetTooltipProvider(g_uiInstance, nullptr, nullptr);

        UICornerstone_SetTooltipProvider(g_uiInstance, &ReplaceCounterCb, nullptr);
        g_replaceCalls = 0;
        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "REP2-TIP");
        UICornerstone_Debug_SetMousePosition(g_uiInstance, 900.0f, 700.0f);
        BENCH->draw();
        hoverLabel();
        BENCH->draw();
        CHECK(tip->isVisible() && tip->getVisibleText() == "R1", "E8 replace first query");
        UICornerstone_Debug_SetMousePosition(g_uiInstance, 900.0f, 700.0f);
        BENCH->draw();
        hoverLabel();
        BENCH->draw();
        CHECK(g_replaceCalls == 2 && tip->isVisible() && tip->getVisibleText() == "R2",
              "E9 replace refreshed after leave");
        UICornerstone_SetTooltipProvider(g_uiInstance, nullptr, nullptr);

        UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_label.get()), "tooltip", "");
        hoverLabel();
        BENCH->draw();
        applyTheme("400");
        BENCH->draw();
        Margin pad = tip->getOverlayContentPadding();
        CHECK(tip->isVisible() && pad.left <= 100.0f && pad.right <= 100.0f &&
              pad.left + pad.right <= 192.01f, "E10 extreme padding clamped to overlay");
        applyThemeFontOnly(13);
        BENCH->draw();
        pad = tip->getOverlayContentPadding();
        CHECK(std::fabs(pad.left - 8.0f) < 0.01f && std::fabs(pad.top - 6.0f) < 0.01f,
              "E11 theme without padding restores default 8/6");
    }

    printf("== CR29001/002/003 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class CrTipApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_tooltip_cr2900x");
        setup();
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<CrTipApp>(argc, argv);
}
