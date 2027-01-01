// CR20270101001：组件模板/控件缺 rect 回退路径访问冲突修复回归
#define NOMINMAX
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "Bench.h"
#include "ControlBase.h"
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

bool feq(float a, float b) { return std::fabs(a - b) < 0.01f; }

ControlImpl* ctl(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<ControlImpl*>(static_cast<Control*>(h)) : nullptr;
}

bool rectIs(ControlImpl* c, float x, float y, float w, float h) {
    if (!c) return false;
    const SRect r = c->getRect();
    return feq(r.left, x) && feq(r.top, y) && feq(r.width, w) && feq(r.height, h);
}

bool rectZero(ControlImpl* c) { return rectIs(c, 0.f, 0.f, 0.f, 0.f); }

int loadLayout(const char* json) {
    return UICornerstone_LoadLayout(g_uiInstance, json);
}

void runChecks() {
    // T1 普通布局缺 rect：默认全 0，加载成功不崩溃
    {
        const char* t1 = R"({"controls":[{"type":"panel","id":"t1p","children":[
          {"type":"label","id":"t1l","caption":"L"},
          {"type":"button","id":"t1b","caption":"B"}]}]})";
        CHECK(loadLayout(t1) == 1, "T1 missing rect layout loads");
        ControlImpl* p = ctl("t1p");
        ControlImpl* l = ctl("t1l");
        ControlImpl* b = ctl("t1b");
        CHECK(p && l && b && rectZero(p) && rectZero(l) && rectZero(b),
              "T1 missing rect controls default {0,0,0,0}");
        CHECK(l && b && l->getParent() == p && b->getParent() == p,
              "T1 missing rect parent-child links intact");
    }

    // T2 内嵌组件模板根/子控件缺 rect + 实例有 rect（legacy 回退）+ 15 轮
    {
        const char* t2 = R"({"components":{"Leaf":{"template":{"type":"panel","children":[
            {"type":"button","id":"btn1","caption":"OK"}]}}},
          "controls":[
            {"type":"Leaf","id":"t2a","rect":{"x":4,"y":4,"w":100,"h":40}},
            {"type":"Leaf","id":"t2b","rect":{"x":4,"y":50,"w":80,"h":30}}]})";
        bool loopOk = true;
        for (int i = 0; i < 15; ++i) {
            if (loadLayout(t2) != 1) { loopOk = false; break; }
        }
        CHECK(loopOk, "T2 missing rect template root/child + instance rect x15 loads");
        ControlImpl* a = ctl("t2a");
        ControlImpl* b = ctl("t2b");
        ControlImpl* aBtn = ctl("t2a__btn1");
        CHECK(a && b && rectIs(a, 4.f, 4.f, 100.f, 40.f) && rectIs(b, 4.f, 50.f, 80.f, 30.f) &&
              !a->isComponentRoot() && !b->isComponentRoot() &&
              feq(a->getScaleXX(), 1.f) && feq(a->getScaleYY(), 1.f),
              "T2 legacy fallback preserves instance rect and scale 1");
        CHECK(aBtn && rectZero(aBtn), "T2 missing rect template child defaults {0,0,0,0}");
    }

    // T3 模板根/子控件缺 rect + 实例缺 rect + 15 轮
    {
        const char* t3 = R"({"components":{"Leaf":{"template":{"type":"panel","children":[
            {"type":"button","id":"btn1","caption":"OK"}]}}},
          "controls":[
            {"type":"Leaf","id":"t3a"},
            {"type":"Leaf","id":"t3b"}]})";
        bool loopOk = true;
        for (int i = 0; i < 15; ++i) {
            if (loadLayout(t3) != 1) { loopOk = false; break; }
        }
        CHECK(loopOk, "T3 missing rect template root/child + instance no rect x15 loads");
        ControlImpl* a = ctl("t3a");
        ControlImpl* b = ctl("t3b");
        ControlImpl* aBtn = ctl("t3a__btn1");
        CHECK(a && b && rectZero(a) && rectZero(b) && !a->isComponentRoot() &&
              feq(a->getScaleXX(), 1.f),
              "T3 root missing rect + instance missing rect -> zero rect legacy");
        CHECK(aBtn && rectZero(aBtn), "T3 missing rect template child defaults zero");
    }

    // T4 模板根合法 D + 子控件缺 rect：整体缩放保持，子控件零矩形
    {
        const char* t4 = R"({"components":{"Leaf":{"template":{"type":"panel",
            "rect":{"x":0,"y":0,"w":200,"h":80},"children":[
              {"type":"button","id":"btn1","caption":"OK"}]}}},
          "controls":[{"type":"Leaf","id":"t4a","rect":{"x":0,"y":0,"w":100,"h":40}}]})";
        CHECK(loadLayout(t4) == 1, "T4 valid D + child missing rect loads");
        ControlImpl* a = ctl("t4a");
        ControlImpl* child = ctl("t4a__btn1");
        CHECK(a && rectIs(a, 0.f, 0.f, 100.f, 40.f) && a->isComponentRoot() &&
              feq(a->getComponentDerivedScaleX(), 0.5f) &&
              feq(a->getComponentDerivedScaleY(), 0.5f),
              "T4 component scaling preserved with child missing rect");
        CHECK(child && rectZero(child), "T4 missing rect child defaults zero");
    }

    // T5 标准组件包 C ABI 内存/文件路径 + 幂等 + 15/3 轮
    {
        const char* pkg = R"({"format":"cornerstone.components","version":1,
          "meta":{"id":"cr20270101001.pkg","version":"1.0.0"},
          "components":{"Leaf":{"template":{"type":"panel","children":[
            {"type":"button","id":"btn1","caption":"OK"}]}}}})";
        auto h1 = UICornerstone_LoadComponentPackage(g_uiInstance, pkg, nullptr, nullptr);
        CHECK(h1 && UICornerstone_ComponentResult_GetStatus(h1) == 1 &&
              UICornerstone_ComponentResult_GetIdempotent(h1) == 0 &&
              UICornerstone_ComponentResult_GetBindingCount(h1) > 0,
              "T5 C ABI package load (missing rect template) ok");
        if (h1) UICornerstone_FreeComponentResult(h1);
        auto h2 = UICornerstone_LoadComponentPackage(g_uiInstance, pkg, nullptr, nullptr);
        CHECK(h2 && UICornerstone_ComponentResult_GetStatus(h2) == 1 &&
              UICornerstone_ComponentResult_GetIdempotent(h2) == 1 &&
              UICornerstone_ComponentResult_GetBindingCount(h2) == 0,
              "T5 C ABI package reload idempotent");
        if (h2) UICornerstone_FreeComponentResult(h2);

        const char* t5 = R"({"controls":[
            {"type":"Leaf","id":"t5a","rect":{"x":2,"y":3,"w":90,"h":30}},
            {"type":"Leaf","id":"t5b","rect":{"x":2,"y":40,"w":70,"h":25}}]})";
        bool memLoopOk = true;
        for (int i = 0; i < 15; ++i) {
            if (loadLayout(t5) != 1) { memLoopOk = false; break; }
        }
        CHECK(memLoopOk, "T5 package layout x15 loads without crash");
        ControlImpl* a = ctl("t5a");
        ControlImpl* child = ctl("t5a__btn1");
        CHECK(a && child && rectIs(a, 2.f, 3.f, 90.f, 30.f) && rectZero(child) &&
              !a->isComponentRoot(),
              "T5 package instance legacy fallback rects");

        std::error_code ec;
        auto dir = std::filesystem::current_path(ec) / "Temp";
        std::filesystem::create_directories(dir, ec);
        const string path = (dir / "cr20270101001_pkg_tmp.json").generic_string();
        {
            ofstream f(path, ios::binary);
            f << pkg;
        }
        auto hf = UICornerstone_LoadComponentPackageFromFile(g_uiInstance, path.c_str(), nullptr, nullptr);
        CHECK(hf && UICornerstone_ComponentResult_GetStatus(hf) == 1 &&
              UICornerstone_ComponentResult_GetIdempotent(hf) == 1 &&
              UICornerstone_ComponentResult_GetBindingCount(hf) == 0,
              "T5 C ABI package FromFile idempotent ok");
        if (hf) UICornerstone_FreeComponentResult(hf);
        bool fileLoopOk = true;
        for (int i = 0; i < 3; ++i) {
            if (loadLayout(t5) != 1) { fileLoopOk = false; break; }
        }
        CHECK(fileLoopOk, "T5 package layout x3 after FromFile loads");
        std::error_code rmEc;
        std::filesystem::remove(path, rmEc);
    }

    // T6 多实例 + 嵌套组件循环（16 实例 * 3 轮）
    {
        struct Inst { const char* id; const char* rect; };
        Inst insts[] = {
            {"l0", R"(,"rect":{"x":2,"y":2,"w":80,"h":30})"}, {"l1", ""},
            {"l2", R"(,"rect":{"x":4,"y":4,"w":60,"h":20})"}, {"l3", ""},
            {"l4", ""}, {"l5", R"(,"rect":{"x":6,"y":6,"w":70,"h":24})"},
            {"l6", ""}, {"l7", ""}, {"l8", ""}, {"l9", ""}, {"l10", ""}, {"l11", ""},
            {"l12", ""}, {"l13", ""}, {"l14", ""}, {"l15", R"(,"rect":{"x":8,"y":8,"w":50,"h":20})"}};
        string t6 = R"({"components":{
          "Leaf":{"template":{"type":"panel","children":[{"type":"button","id":"btn1","caption":"OK"}]}},
          "Wrap":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":100,"h":60},"children":[
            {"type":"Leaf","id":"inner"}]}}},
          "controls":[
            {"type":"Wrap","id":"w6","rect":{"x":0,"y":0,"w":100,"h":60}})";
        for (int i = 0; i < 16; ++i) {
            t6 += string(i == 0 ? "," : ",") + "{\"type\":\"Leaf\",\"id\":\"" + insts[i].id +
                  "\"" + insts[i].rect + "}";
        }
        t6 += "]}";
        bool nanoOk = true;
        for (int i = 0; i < 3; ++i) {
            if (loadLayout(t6.c_str()) != 1) { nanoOk = false; break; }
        }
        CHECK(nanoOk, "T6 multi/nested missing rect x3 loads");
        CHECK(ctl("l0") && ctl("l15") && ctl("w6") && ctl("w6__inner__btn1"),
              "T6 multi/nested instances resolvable");
        ControlImpl* l0 = ctl("l0");
        CHECK(l0 && rectIs(l0, 2.f, 2.f, 80.f, 30.f), "T6 mixed instance rect applied");
        ControlImpl* l1 = ctl("l1");
        CHECK(l1 && rectZero(l1), "T6 no-rect instance defaults zero");
    }

    // T7 特殊类型默认保持
    {
        CHECK(loadLayout(R"({"controls":[{"type":"splitter","id":"sp7"}]})") == 1 &&
              rectIs(ctl("sp7"), 0.f, 0.f, 10.f, 10.f),
              "T7 splitter missing rect keeps default 10x10");
        CHECK(loadLayout(R"({"controls":[{"type":"tree-view","id":"tv7"}]})") == 1 &&
              rectIs(ctl("tv7"), 0.f, 0.f, 200.f, 300.f),
              "T7 tree-view missing rect keeps default 200x300");
        const int cm7Load = loadLayout(R"({"controls":[{"type":"context-menu","id":"cm7","items":[{"caption":"A"}]}]})");
        ControlImpl* cm7 = ctl("cm7");
        CHECK(cm7Load == 1 && cm7 && cm7->getRect().width > 0.f && cm7->getRect().height > 0.f,
              "T7 context-menu missing rect loads with positive synced size");
        const char* mb7 = R"({"controls":[{"type":"panel","id":"mb7p","rect":{"x":0,"y":0,"w":300,"h":100},
          "children":[{"type":"menu-bar","id":"mb7","manual-position":true,
            "menus":[{"caption":"M","items":[{"caption":"A"}]}]}]}]})";
        CHECK(loadLayout(mb7) == 1 && ctl("mb7p") != nullptr && ctl("mb7") != nullptr,
              "T7 menu-bar missing rect in panel children loads");
    }

    // T8 畸形 rect / 失败语义
    {
        CHECK(loadLayout(R"({"controls":[{"type":"label","id":"keep8","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"K"}]})") == 1 &&
              ctl("keep8") && rectIs(ctl("keep8"), 1.f, 2.f, 30.f, 10.f),
              "T8 baseline layout loaded");
        CHECK(loadLayout(R"({"controls":[{"id":"noType8"}]})") == 0 &&
              ctl("keep8") && rectIs(ctl("keep8"), 1.f, 2.f, 30.f, 10.f),
              "T8 root missing type returns 0 and keeps old layout");
        CHECK(loadLayout("{not json") == 0 && ctl("keep8") != nullptr,
              "T8 invalid JSON returns 0 and keeps old layout");
        CHECK(loadLayout(R"({"controls":[{"type":"label","id":"noObj8","rect":"oops","caption":"N"}]})") == 1 &&
              rectZero(ctl("noObj8")),
              "T8 non-object rect loads with zero default");
        CHECK(loadLayout(R"({"controls":[{"type":"label","id":"badPct8","rect":{"x":0,"y":0,"w":"bad%","h":10}}]})") == 1 &&
              rectIs(ctl("badPct8"), 0.f, 0.f, 0.f, 10.f),
              "T8 invalid percent rect string defaults 0 without throw");
        CHECK(loadLayout(R"({"controls":[{"type":"label","id":"ovfPct8","rect":{"x":0,"y":0,"w":"1e999%","h":10}}]})") == 1 &&
              rectIs(ctl("ovfPct8"), 0.f, 0.f, 0.f, 10.f),
              "T8 overflow percent rect string defaults 0 without throw");
        CHECK(loadLayout(R"({"controls":[{"type":"label","id":"nanPct8","rect":{"x":0,"y":0,"w":"NaN%","h":10}}]})") == 1 &&
              rectIs(ctl("nanPct8"), 0.f, 0.f, 0.f, 10.f),
              "T8 NaN percent rect string defaults 0 without throw");
    }

    // T9 覆盖 23 类内建解析器 + image-button 别名缺 rect
    {
        struct Spec { const char* type; const char* extra; };
        const Spec specs[] = {
            {"label", R"(,"caption":"L")"},
            {"animation", ""},
            {"shape", ""},
            {"list-view", ""},
            {"tab-control", ""},
            {"image", R"(,"image":"assets/pic.png")"},
            {"button", R"(,"caption":"B")"},
            {"edit-box", R"(,"text":"E")"},
            {"combo-box", ""},
            {"panel", ""},
            {"status-bar", ""},
            {"color-picker", ""},
            {"win-frame", R"(,"title":"W")"},
            {"text-area", R"(,"text":"T")"},
            {"code-editor", R"(,"text":"C")"},
            {"check-box", R"(,"caption":"K")"},
            {"progress-bar", ""},
            {"slider", ""},
            {"numeric-up-down", ""},
            {"scroll-bar", ""},
            {"popup", ""},
            {"confirm-popup", ""},
            {"dialog", ""},
            {"image-button", R"(,"caption":"I")"}
        };
        int okCount = 0;
        int zeroCount = 0;
        int minClampCount = 0;
        for (const auto& sp : specs) {
            string js = string("{\"controls\":[{\"type\":\"") + sp.type +
                        "\",\"id\":\"tc9\"" + sp.extra + "}]}";
            if (loadLayout(js.c_str()) == 1) {
                ++okCount;
                ControlImpl* c = ctl("tc9");
                if (c && rectZero(c)) ++zeroCount;
                else if (c && strcmp(sp.type, "win-frame") == 0 && rectIs(c, 0.f, 0.f, 100.f, 60.f))
                    ++minClampCount;
                else if (c && strcmp(sp.type, "numeric-up-down") == 0 && rectIs(c, 0.f, 0.f, 38.f, 0.f))
                    ++minClampCount;
                else if (!c) printf("T9 %s not found via FindControl\n", sp.type);
                else {
                    SRect r = c->getRect();
                    printf("T9 %s rect is %.1f,%.1f,%.1f,%.1f\n", sp.type, r.left, r.top, r.width, r.height);
                }
            } else {
                printf("T9 %s load failed\n", sp.type);
            }
        }
        CHECK(okCount == 24, "T9 all 23 built-in parsers + image-button load with missing rect");
        CHECK(zeroCount == 22 && minClampCount == 2,
              "T9 22 zero default + win-frame 100x60/numeric-up-down 38x0 class minimums");
    }

    printf("== CR20270101001 missing rect checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class MissingRectApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_component_template_missing_rect");
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(16, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (++g_frame == 2 && !g_done) {
            g_done = true;
            runChecks();
        }
    }
    void onQuit() override {
        printf("---- CR20270101001 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<MissingRectApp>(argc, argv);
}
