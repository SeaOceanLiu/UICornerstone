// CR20261127001：ComboBox 通用 font-size 属性通道
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>

#include "Bench.h"
#include "ComboBox.h"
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

void runChecks() {
    UIControlHandle combo = UICornerstone_CreateComboBox(
        g_uiInstance, 100, 100, 220, 32, 1, 1);
    CHECK(combo != nullptr, "CreateComboBox");
    auto* cb = dynamic_cast<ComboBox*>(static_cast<Control*>(combo));
    CHECK(cb != nullptr, "ComboBox type");

    int iv = 0;
    float fv = 0;
    CHECK(UICornerstone_SetInt(g_uiInstance, combo, "font-size", 18) == 1,
          "SetInt font-size 18");
    CHECK(UICornerstone_GetInt(g_uiInstance, combo, "font-size", &iv) == 1 && iv == 18,
          "GetInt font-size 18");
    CHECK(UICornerstone_GetFloat(g_uiInstance, combo, "font-size", &fv) == 1 && fv == 18.0f,
          "GetFloat font-size 18");
    CHECK(cb && cb->getItemFontSize() == 18, "getItemFontSize 18");

    // 字体可能两阶段加载：泵一帧后再检查字体指针
    UICornerstone_Update(g_uiInstance, 0.016);
    CHECK(cb && cb->getItemFont() != nullptr, "combo item font loaded");

    CHECK(UICornerstone_SetFloat(g_uiInstance, combo, "font-size", 20.4f) == 1,
          "SetFloat font-size 20.4");
    CHECK(UICornerstone_GetInt(g_uiInstance, combo, "font-size", &iv) == 1 && iv == 20,
          "GetInt after SetFloat = 20");
    CHECK(UICornerstone_GetFloat(g_uiInstance, combo, "font-size", &fv) == 1 && fv == 20.0f,
          "GetFloat after SetFloat = 20");

    CHECK(UICornerstone_SetFloat(g_uiInstance, combo, "font-size",
          std::numeric_limits<float>::quiet_NaN()) == 0, "NaN font-size rejected");
    CHECK(UICornerstone_SetFloat(g_uiInstance, combo, "font-size",
          std::numeric_limits<float>::infinity()) == 0, "Inf font-size rejected");
    CHECK(UICornerstone_SetFloat(g_uiInstance, combo, "font-size", 1e20f) == 0,
          "oversized font-size rejected");
    CHECK(UICornerstone_GetInt(g_uiInstance, combo, "font-size", &iv) == 1 && iv == 20,
          "invalid font-size keeps previous 20");

    // bool/string 父类回退（EditBox read-only）
    CHECK(UICornerstone_SetBool(g_uiInstance, combo, "read-only", 1) == 1,
          "SetBool read-only");
    int bv = 0;
    CHECK(UICornerstone_GetBool(g_uiInstance, combo, "read-only", &bv) == 1 && bv == 1,
          "GetBool read-only");
    CHECK(UICornerstone_SetBool(g_uiInstance, combo, "read-only", 0) == 1,
          "Clear read-only");

    // JSON 路径对照
    const char* layout = R"({"controls":[{"type":"combo-box","id":"jsonCombo","rect":{"x":0,"y":0,"w":200,"h":32},"font-size":18}]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "JSON combo layout");
    UIControlHandle jsonCombo = UICornerstone_FindControl(g_uiInstance, "jsonCombo");
    CHECK(jsonCombo != nullptr, "JSON combo found");
    CHECK(UICornerstone_GetInt(g_uiInstance, jsonCombo, "font-size", &iv) == 1 && iv == 18,
          "JSON font-size 18");

    printf("---- CR20261127001 combobox font-size: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class ComboBoxFontApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_combobox_fontsize");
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
    return TestRunMain<ComboBoxFontApp>(argc, argv);
}
