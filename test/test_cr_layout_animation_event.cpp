// CR20261209001：LayoutParser 绑定 LuotiAni animation-ended 事件
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <fstream>
#include <filesystem>

#include "Bench.h"
#include "LayoutParser.h"
#include "LuotiAni.h"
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

struct EventCount {
    int typed = 0;
    int cabi = 0;
    int typedId = -999;
    UIControlHandle cabiCtl = nullptr;
    int cabiId = -999;
    shared_ptr<Control> sender;
};

EventCount g_count;

static string tempPath(const string& name) {
    std::error_code ec;
    auto dir = std::filesystem::current_path(ec) / "Temp";
    std::filesystem::create_directories(dir, ec);
    return (dir / name).generic_string();
}

static string makeAnimationFile(const string& name, int totalFrames, bool loop) {
    std::ofstream out(tempPath(name), ios::out);
    out << R"({
      "overview": {
        "version": "1.0", "name": "cr9001",
        "view": { "width": 32, "height": 32 },
        "frameRate": 60, "totalFrames": )" << totalFrames << R"(,
        "loop": )" << (loop ? "true" : "false") << R"(
      },
      "layers": [
        { "name": "l1", "type": "image", "src": "animations/rotateBtn/rotateBtn.svg",
          "opacity": 100, "blendMode": "normal",
          "keyFrames": [
            { "frame": 0, "operation": [ { "type": "translate", "tx": 0, "ty": 0 } ] },
            { "frame": )" << (totalFrames - 1) << R"(, "operation": [ { "type": "translate", "tx": 4, "ty": 0 } ] }
          ] }
      ]
    })";
    out.close();
    return tempPath(name);
}

static string wrapAnimation(const string& id, const string& path, const string& events) {
    string p = path;
    for (auto& c : p) if (c == '\\') c = '/';
    string json = R"({"controls":[{"type":"panel","id":"root","rect":{"x":0,"y":0,"w":400,"h":300},"children":[)";
    json += R"({"type":"animation","id":")" + id + R"(","rect":{"x":10,"y":10,"w":32,"h":32})";
    if (!path.empty()) json += R"(,"path":")" + p + R"(")";
    if (!events.empty()) json += R"(,"events":)" + events;
    json += R"(}]}]})";
    return json;
}

static void sleepMs(int ms) {
    uint64_t start = Platform::GetTicks();
    while (Platform::GetTicks() - start < (uint64_t)ms) {}
}

// 轮询 update 至事件/超时；不依赖 Bench 帧循环
static void pumpUpdates(const shared_ptr<LuotiAni>& ani, int iterations = 80) {
    for (int i = 0; i < iterations; ++i) {
        ani->update();
        sleepMs(5);
    }
}

static void runChecks() {
    const string aniPath = makeAnimationFile("cr9001_anim.jsonc", 3, false);

    // A1/A2/A3/A4：导出布局绑定、sender、数值 id 三处一致
    {
        g_count = EventCount{};
        LayoutParser parser;
        parser.registerHandler("onAniEnd", [](shared_ptr<Control> ctl) {
            ++g_count.typed;
            g_count.sender = ctl;
            if (auto ani = dynamic_pointer_cast<LuotiAni>(ctl))
                g_count.typedId = ani->getId();
        });
        auto root = parser.parseLayout(wrapAnimation("ani1", aniPath,
            R"({"onAnimationEnded":"onAniEnd"})"));
        CHECK(root != nullptr, "A1 layout parsed");
        auto ani = dynamic_pointer_cast<LuotiAni>(parser.findControlById("ani1"));
        CHECK(ani != nullptr, "A1 animation found");
        if (ani) {
            CHECK(ani->getId() == -1, "A3 default animation id -1");
            ani->setId(77);
            ani->setCallbackProperty(PropertyNames::kEventAnimationEnded,
                [](void* ctl, const void* raw, void*) {
                    ++g_count.cabi;
                    g_count.cabiCtl = reinterpret_cast<UIControlHandle>(ctl);
                    auto* ev = static_cast<const UIEventData*>(raw);
                    if (ev && ev->eventName &&
                        strcmp(ev->eventName, PropertyNames::kEventAnimationEnded) == 0)
                        g_count.cabiId = ev->data.intVal;
                }, nullptr);
            BENCH->addControl(root);
            BENCH->update();
            CHECK(ani->isPrepared(), "A1 animation prepared after mount");
            ani->play();
            pumpUpdates(ani);
            CHECK(g_count.typed == 1, "A1 typed handler fired exactly once");
            CHECK(g_count.sender != nullptr && g_count.sender.get() == ani.get(),
                  "A2 sender is actual LuotiAni");
            const char* jsonId = "";
            if (ani->getStringProperty(PropertyNames::kId, jsonId)) {
                CHECK(string(jsonId) == "ani1", "A2 JSON string id = ani1");
            } else {
                CHECK(false, "A2 JSON string id readable");
            }
            CHECK(ani->getId() == 77 && g_count.typedId == 77 && g_count.cabiId == 77,
                  "A3 getId/typed id/C ABI intVal all 77");
            CHECK(g_count.cabi == 1 && g_count.cabiCtl != nullptr,
                  "A4 C ABI ctl non-null and fired once");
        }
    }

    // A5：结束后重复 update 不重复触发
    if (g_count.typed == 1) {
        BENCH->update();
        BENCH->update();
        CHECK(g_count.typed == 1, "A5 repeated update does not duplicate");
    }

    // A6：循环播放不触发
    {
        g_count = EventCount{};
        LayoutParser parser;
        parser.registerHandler("onLoopEnd", [](shared_ptr<Control> ctl) {
            ++g_count.typed;
            g_count.sender = ctl;
        });
        auto root = parser.parseLayout(wrapAnimation("aniLoop", aniPath,
            R"({"onAnimationEnded":"onLoopEnd"})"));
        auto ani = dynamic_pointer_cast<LuotiAni>(parser.findControlById("aniLoop"));
        CHECK(ani != nullptr, "A6 loop animation found");
        if (ani) {
            BENCH->addControl(root);
            BENCH->update();
            ani->setLoop(true);
            ani->play();
            pumpUpdates(ani, 40);
            CHECK(g_count.typed == 0, "A6 loop playback does not fire");
        }
    }

    // A8：无 path 占位动画先绑定，运行期设 animation 后仍触发
    {
        g_count = EventCount{};
        LayoutParser parser;
        parser.registerHandler("onPlaceholderEnd", [](shared_ptr<Control> ctl) {
            ++g_count.typed;
            g_count.sender = ctl;
        });
        auto root = parser.parseLayout(wrapAnimation("aniPlaceholder", "",
            R"({"onAnimationEnded":"onPlaceholderEnd"})"));
        auto ani = dynamic_pointer_cast<LuotiAni>(parser.findControlById("aniPlaceholder"));
        CHECK(ani != nullptr, "A8 placeholder animation found");
        if (ani) {
            BENCH->addControl(root);
            BENCH->update();
            CHECK(ani->setStringProperty(PropertyNames::kAnimation,
                                         aniPath.c_str()) == 1,
                  "A8 runtime animation set");
            ani->play();
            pumpUpdates(ani);
            CHECK(g_count.typed == 1, "A8 placeholder event fires after late load");
        }
    }

    // A9：连续 parse 两次均绑定
    {
        g_count = EventCount{};
        for (int pass = 0; pass < 2; ++pass) {
            LayoutParser parser;
            parser.registerHandler("onReopenEnd", [](shared_ptr<Control> ctl) {
                ++g_count.typed;
                g_count.sender = ctl;
            });
            auto root = parser.parseLayout(wrapAnimation("aniReopen", aniPath,
                R"({"onAnimationEnded":"onReopenEnd"})"));
            auto ani = dynamic_pointer_cast<LuotiAni>(parser.findControlById("aniReopen"));
            CHECK(root != nullptr && ani != nullptr,
                  pass == 0 ? "A9 first parse binds" : "A9 second parse binds");
            if (ani) {
                BENCH->addControl(root);
                BENCH->update();
                ani->play();
                pumpUpdates(ani);
            }
        }
        CHECK(g_count.typed == 2, "A9 both parses fire once each");
    }

    printf("== CR20261209001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class Cr9001App : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_layout_animation_event"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(24, 24, 28));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) {
            g_done = true;
            runChecks();
        }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<Cr9001App>(argc, argv);
}
