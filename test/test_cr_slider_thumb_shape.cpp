// CR20261209002：Slider thumb-shape（square/circle）属性、像素与性能探针
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <algorithm>

#include "Bench.h"
#include "LayoutParser.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "Slider.h"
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
bool g_skipPixels = false;   // SFML 软件 OpenGL 大窗口 readPixels 不可用时的功能验证模式

shared_ptr<Panel> g_bg;
shared_ptr<Slider> g_square, g_circle, g_vcircle, g_nux, g_nuy, g_hover;

static uint32_t pixelAt(int x, int y) {
    BENCH->getRenderDevice()->flush();
    SRect r(static_cast<float>(x), static_cast<float>(y), 1.0f, 1.0f);
    uint32_t p = 0;
    BENCH->getRenderDevice()->readPixels(&p, r);
    return p;   // RGBA8888
}

static bool isWhite(uint32_t p) { return p == 0xFFFFFFFFu; }
// readPixels 返回 RGBA 字节序；little-endian uint32 = A<<24|B<<16|G<<8|R
static bool isHover(uint32_t p) { return p == 0xFF00FFFFu; }
static bool isBackground(uint32_t p) { return p == 0xFF281E1Eu; }

struct ThumbMetrics { float cx, cy, w, h; };

static ThumbMetrics thumbMetrics(const shared_ptr<Slider>& s) {
    ThumbMetrics m{};
    SRect dr = s->getDrawRect();
    float ts = 16.0f;
    s->getFloatProperty(PropertyNames::kThumbSize, ts);
    float sx = s->getScaleXX(), sy = s->getScaleYY();
    const bool h = (s->getStyle() == SliderStyle::Horizontal);
    float content = h ? dr.width - ts * sx : dr.height - ts * sy;
    float p = (s->getValue() - s->getMinValue()) /
              (s->getMaxValue() - s->getMinValue());
    p = std::clamp(p, 0.0f, 1.0f);
    if (s->getReverse()) p = 1.0f - p;
    float off = p * content;
    m.w = ts * sx;
    m.h = ts * sy;
    if (h) {
        m.cx = dr.left + off + ts * sx * 0.5f;
        m.cy = dr.top + dr.height * 0.5f;
    } else {
        m.cx = dr.left + dr.width * 0.5f;
        m.cy = dr.top + off + ts * sy * 0.5f;
    }
    return m;
}

static shared_ptr<Slider> makeSlider(float x, float y, float w, float h,
                                     SliderThumbShape shape,
                                     float sx = 1.0f, float sy = 1.0f) {
    auto s = make_shared<Slider>(nullptr, SRect(x, y, w, h), sx, sy);
    s->setRange(0, 100);
    s->setStep(1);
    s->setValue(50);
    s->setThumbSize(32);
    s->setThumbShape(shape);
    s->setTrackThickness(4);
    s->setThumbColor(SColor(255, 255, 255));
    s->setThumbBorderColor(SColor(220, 40, 40));
    s->setThumbHoverColor(SColor(255, 255, 0));
    s->setTrackColor(SColor(60, 60, 60));
    s->setTrackFillColor(SColor(0, 120, 255));
    BENCH->addControl(s);
    return s;
}

static void testPropertiesAndJson() {
    // S1：默认 square
    {
        auto s = make_shared<Slider>(nullptr, SRect(0, 0, 100, 20));
        const char* v = "";
        CHECK(s->getEnumProperty(PropertyNames::kThumbShape, v) == 1 &&
              strcmp(v, "square") == 0, "S1 default thumb-shape=square");
    }

    // S2：C ABI 属性读写 + 非法值
    {
        auto s = g_circle;
        CHECK(s->setEnumProperty(PropertyNames::kThumbShape, "circle") == 1,
              "S2 SetEnum circle");
        const char* v = "";
        CHECK(s->getEnumProperty(PropertyNames::kThumbShape, v) == 1 &&
              strcmp(v, "circle") == 0, "S2 GetEnum circle");
        CHECK(s->setEnumProperty(PropertyNames::kThumbShape, "round-rect") == 0,
              "S2 invalid enum rejected");
        CHECK(s->getEnumProperty(PropertyNames::kThumbShape, v) == 1 &&
              strcmp(v, "circle") == 0, "S2 invalid keeps circle");
    }

    // S2b：真实 C ABI SetEnum/GetEnum
    {
        UIControlHandle h = UICornerstone_CreateSlider(g_uiInstance, 0, 0, 100, 20,
                                                       0, 100, 50, 1.0f, 1.0f);
        CHECK(h != nullptr, "S2b C ABI CreateSlider");
        if (h) {
            CHECK(UICornerstone_SetEnum(g_uiInstance, h, "thumb-shape", "circle") == 1,
                  "S2b C ABI SetEnum circle");
            char buf[32] = {0};
            CHECK(UICornerstone_GetEnum(g_uiInstance, h, "thumb-shape", buf,
                                        (int)sizeof(buf)) == 1 &&
                  strcmp(buf, "circle") == 0, "S2b C ABI GetEnum circle");
        }
    }

    // S3/S4：JSON 嵌套与扁平键；嵌套优先
    {
        LayoutParser p3;
        auto root3 = p3.parseLayout(R"({"controls":[
            {"type":"slider","id":"j3","rect":{"x":0,"y":0,"w":100,"h":20},
             "thumb":{"shape":"circle"}}]})");
        auto s3 = dynamic_pointer_cast<Slider>(p3.findControlById("j3"));
        const char* v3 = "";
        CHECK(root3 && s3 && s3->getEnumProperty(PropertyNames::kThumbShape, v3) &&
              strcmp(v3, "circle") == 0, "S3 nested thumb.shape=circle");

        LayoutParser p4;
        auto root4 = p4.parseLayout(R"({"controls":[
            {"type":"slider","id":"j4","rect":{"x":0,"y":0,"w":100,"h":20},
             "thumb-shape":"circle"}]})");
        auto s4 = dynamic_pointer_cast<Slider>(p4.findControlById("j4"));
        const char* v4 = "";
        CHECK(root4 && s4 && s4->getEnumProperty(PropertyNames::kThumbShape, v4) &&
              strcmp(v4, "circle") == 0, "S4 flat thumb-shape=circle");

        LayoutParser p5;
        auto root5 = p5.parseLayout(R"({"controls":[
            {"type":"slider","id":"j5","rect":{"x":0,"y":0,"w":100,"h":20},
             "thumb-shape":"circle","thumb":{"shape":"square"}}]})");
        auto s5 = dynamic_pointer_cast<Slider>(p5.findControlById("j5"));
        const char* v5 = "";
        CHECK(root5 && s5 && s5->getEnumProperty(PropertyNames::kThumbShape, v5) &&
              strcmp(v5, "square") == 0, "S4 nested shape wins over flat");
    }
}

static void runChecks() {
    testPropertiesAndJson();

    if (!g_skipPixels) {
    // S5：水平 circle 四角不是填充，中心是白色
    {
        auto m = thumbMetrics(g_circle);
        int cx = (int)std::lround(m.cx), cy = (int)std::lround(m.cy);
        int lx = (int)std::lround(m.cx - m.w * 0.5f + 2.0f);
        int ty = (int)std::lround(m.cy - m.h * 0.5f + 2.0f);
        CHECK(isWhite(pixelAt(cx, cy)), "S5 circle center white");
        CHECK(isBackground(pixelAt(lx, ty)), "S5 circle bbox corner background");
    }

    // S6：水平 square 四角为填充，与旧版一致
    {
        auto m = thumbMetrics(g_square);
        int cx = (int)std::lround(m.cx), cy = (int)std::lround(m.cy);
        int lx = (int)std::lround(m.cx - m.w * 0.5f + 2.0f);
        int ty = (int)std::lround(m.cy - m.h * 0.5f + 2.0f);
        CHECK(isWhite(pixelAt(cx, cy)), "S6 square center white");
        CHECK(isWhite(pixelAt(lx, ty)), "S6 square bbox corner white");
    }

    // S7：垂直 circle 中心/角
    {
        auto m = thumbMetrics(g_vcircle);
        int cx = (int)std::lround(m.cx), cy = (int)std::lround(m.cy);
        int lx = (int)std::lround(m.cx - m.w * 0.5f + 2.0f);
        int ty = (int)std::lround(m.cy - m.h * 0.5f + 2.0f);
        CHECK(isWhite(pixelAt(cx, cy)), "S7 vertical circle center white");
        CHECK(isBackground(pixelAt(lx, ty)), "S7 vertical circle corner background");
    }

    // S8：悬停填充色
    {
        auto m = thumbMetrics(g_hover);
        shared_ptr<Event> mv = make_shared<Event>(EventType::MouseMove);
        mv->mousePos = {m.cx, m.cy};
        g_hover->handleEvent(mv);
        BENCH->draw();
        CHECK(isHover(pixelAt((int)std::lround(m.cx), (int)std::lround(m.cy))),
              "S8 hover center uses thumb-hover");
    }

    // S9b：非等比 scale 仍为正圆（短边直径）
    {
        auto m = thumbMetrics(g_nux);   // x=2,y=1，w=64,h=32
        int cx = (int)std::lround(m.cx), cy = (int)std::lround(m.cy);
        int outsideCircleInsideEllipseX =
            (int)std::lround(m.cx + 20.0f);
        int outsideCircleInsideEllipseY =
            (int)std::lround(m.cy + 8.0f);
        CHECK(isWhite(pixelAt(cx, cy)), "S9b nonuniform x2 center white");
        CHECK(isBackground(pixelAt(outsideCircleInsideEllipseX,
                                   outsideCircleInsideEllipseY)),
              "S9b x2 short-edge circle (not ellipse)");

        auto m2 = thumbMetrics(g_nuy);  // x=1,y=3，w=32,h=96
        int cx2 = (int)std::lround(m2.cx), cy2 = (int)std::lround(m2.cy);
        int px2 = (int)std::lround(m2.cx + 8.0f);
        int py2 = (int)std::lround(m2.cy + 20.0f);
        CHECK(isWhite(pixelAt(cx2, cy2)), "S9b nonuniform y3 center white");
        CHECK(isBackground(pixelAt(px2, py2)),
              "S9b y3 short-edge circle (not ellipse)");
    }
    }

    // S10：setValue/step/提交事件语义与形状无关
    {
        int changed = 0;
        auto a = makeSlider(40, 500, 200, 40, SliderThumbShape::Square);
        auto b = makeSlider(300, 500, 200, 40, SliderThumbShape::Circle);
        a->setOnValueChanged([&](shared_ptr<Slider>, float) { ++changed; });
        b->setOnValueChanged([&](shared_ptr<Slider>, float) { ++changed; });
        a->setStep(10); b->setStep(10);
        a->setValue(27); b->setValue(27);
        a->setValue(60); b->setValue(60);
        a->setValue(60); b->setValue(60);
        CHECK(std::fabs(a->getValue() - 60.0f) < 0.01f &&
              std::fabs(b->getValue() - 60.0f) < 0.01f, "S10 snapped value 60");
        CHECK(changed == 4, "S10 value-changed count same for square/circle");
    }

    // S11：性能探针（报告绝对耗时；2x 仅参考，绝对上限门禁）
    {
        const int N = 4000;
        auto benchDraw = [](const shared_ptr<Slider>& s, int n) {
            uint64_t t0 = Platform::GetTicks();
            for (int i = 0; i < n; ++i) s->draw();
            uint64_t t1 = Platform::GetTicks();
            return double(t1 - t0) / n;
        };
        // 预热，触发网格/字体懒加载
        g_square->draw(); g_circle->draw();
        double sqStatic = benchDraw(g_square, N);
        double ciStatic = benchDraw(g_circle, N);

        uint64_t t0 = Platform::GetTicks();
        for (int i = 0; i < N; ++i) {
            g_circle->setValue((i % 2) ? 40.0f : 60.0f);
            g_circle->draw();
        }
        uint64_t t1 = Platform::GetTicks();
        double ciDrag = double(t1 - t0) / N;

        // 端到端（BENCH->draw，仅保留目标 Slider 可见）
        auto benchScene = [&](const shared_ptr<Slider>& target, int n) {
            for (auto& s : {g_square, g_circle, g_vcircle, g_hover, g_nux, g_nuy})
                s->setVisible(s == target);
            uint64_t a = Platform::GetTicks();
            for (int i = 0; i < n; ++i) BENCH->draw();
            uint64_t b = Platform::GetTicks();
            for (auto& s : {g_square, g_circle, g_vcircle, g_hover, g_nux, g_nuy})
                s->setVisible(true);
            return double(b - a) / n;
        };
        double sqScene = benchScene(g_square, 1000);
        double ciScene = benchScene(g_circle, 1000);
        double ratio = ciStatic / std::max(sqStatic, 0.001);

        printf("PERF square_static=%.3fms circle_static=%.3fms circle_drag=%.3fms "
               "square_scene=%.3fms circle_scene=%.3fms ratio=%.1fx\n",
               sqStatic, ciStatic, ciDrag, sqScene, ciScene, ratio);
        // 绝对上限：0.2ms/帧（约 60FPS 预算的 1.2%）；2x 在 square 仅 0.01ms 时
        // 主要受计时分辨率影响，仅作参考输出，不作为唯一判据。
        CHECK(ciStatic <= 0.20, "S11 circle static absolute <=0.20ms");
        CHECK(ciDrag <= 0.20, "S11 circle drag absolute <=0.20ms");
        CHECK(ciScene <= sqScene * 2.0 + 0.20,
              "S11 circle scene within 2x square scene + 0.20ms");
    }

    printf("== CR20261209002 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

static void setup() {
    g_bg = make_shared<Panel>(nullptr, SRect(0, 0, 800, 600));
    g_bg->setTransparent(false);
    g_bg->setBorderVisible(false);
    g_bg->setColorProperty(PropertyNames::kBackground, SColor(30, 30, 40));
    BENCH->addControl(g_bg);

    g_square = makeSlider(40, 40, 240, 40, SliderThumbShape::Square);
    g_circle = makeSlider(40, 120, 240, 40, SliderThumbShape::Circle);
    g_vcircle = makeSlider(320, 40, 40, 240, SliderThumbShape::Circle);
    g_vcircle->setStyle(SliderStyle::Vertical);
    g_hover = makeSlider(560, 120, 240, 40, SliderThumbShape::Circle);
    g_nux = makeSlider(300, 340, 200, 40, SliderThumbShape::Circle, 2.0f, 1.0f);
    g_nuy = makeSlider(700, 40, 40, 120, SliderThumbShape::Circle, 1.0f, 3.0f);
}

class Cr9002App : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_slider_thumb_shape");
        BENCH->setOnInitial([](shared_ptr<Bench>) { setup(); });
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
        ++g_frame;
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(18, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "nopixels") == 0) g_skipPixels = true;
    }
    return TestRunMain<Cr9002App, 800, 600>(argc, argv);
}
