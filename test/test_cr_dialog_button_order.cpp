// CR20261210001：Dialog button-order / 显式 rect / confirm-visible 布局
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "ColorPicker.h"
#include "Dialog.h"
#include "Label.h"
#include "LayoutParser.h"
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

static bool nearRect(const SRect& a, float x, float y, float w, float h) {
    return std::fabs(a.left - x) < 0.01f && std::fabs(a.top - y) < 0.01f &&
           std::fabs(a.width - w) < 0.01f && std::fabs(a.height - h) < 0.01f;
}

static bool rectsOverlap(const SRect& a, const SRect& b) {
    return !(a.left + a.width <= b.left || b.left + b.width <= a.left ||
             a.top + a.height <= b.top || b.top + b.height <= a.top);
}

static shared_ptr<Dialog> makeDialog(DialogButtonOrder order,
                                     SRect confirmRect = {},
                                     SRect cancelRect = {},
                                     bool confirmVisible = true,
                                     shared_ptr<ControlImpl> content = nullptr) {
    auto d = make_shared<Dialog>(nullptr, SRect(0, 0, 320, 180));
    d->setPadding(10.0f);
    d->setButtonHeight(28.0f);
    d->setButtonGap(8.0f);
    d->setButtonOrder(order);
    if (confirmRect.width > 0 && confirmRect.height > 0)
        d->setConfirmButtonRect(confirmRect);
    if (cancelRect.width > 0 && cancelRect.height > 0)
        d->setCancelButtonRect(cancelRect);
    d->setConfirmButtonVisible(confirmVisible);
    if (content) d->setContent(content);
    d->setAbsolute(SRect(0, 0, 320, 180));
    BENCH->addControl(d);
    d->create();
    d->open();
    return d;
}

static void closeDialog(const shared_ptr<Dialog>& d) {
    if (d && d->isPopupVisible()) d->close(DialogResult::Cancelled);
    if (d) BENCH->removeControl(d);
}

static void testLayouts() {
    // D1：默认 cancel-confirm
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm);
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D1 buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getCancelButton()->getRect(), 142, 142, 80, 28),
                  "D1 cancel left");
            CHECK(nearRect(d->getConfirmButton()->getRect(), 230, 142, 80, 28),
                  "D1 confirm right");
            CHECK(!rectsOverlap(d->getCancelButton()->getRect(),
                                d->getConfirmButton()->getRect()),
                  "D1 no overlap");
        }
        closeDialog(d);
    }

    // D2：confirm-cancel
    {
        auto d = makeDialog(DialogButtonOrder::ConfirmCancel);
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D2 buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getConfirmButton()->getRect(), 142, 142, 80, 28),
                  "D2 confirm left");
            CHECK(nearRect(d->getCancelButton()->getRect(), 230, 142, 80, 28),
                  "D2 cancel right");
            CHECK(!rectsOverlap(d->getCancelButton()->getRect(),
                                d->getConfirmButton()->getRect()),
                  "D2 no overlap");
        }
        closeDialog(d);
    }

    // D3：仅显式确认，自然槽位无冲突
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm,
                            SRect(20, 20, 90, 30));
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D3 buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getConfirmButton()->getRect(), 20, 20, 90, 30),
                  "D3 explicit confirm preserved");
            CHECK(nearRect(d->getCancelButton()->getRect(), 142, 142, 80, 28),
                  "D3 cancel natural left");
        }
        closeDialog(d);
    }

    // D3b：仅显式确认，自然槽冲突、另一槽空闲
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm,
                            SRect(100, 142, 90, 30));
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D3b buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getConfirmButton()->getRect(), 100, 142, 90, 30),
                  "D3b explicit confirm preserved");
            CHECK(nearRect(d->getCancelButton()->getRect(), 230, 142, 80, 28),
                  "D3b cancel moved to free right slot");
            CHECK(!rectsOverlap(d->getCancelButton()->getRect(),
                                d->getConfirmButton()->getRect()),
                  "D3b no overlap");
        }
        closeDialog(d);
    }

    // D3c：两槽均冲突 -> 显式优先，自动侧停留自然槽（允许重叠）
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm,
                            SRect(142, 142, 90, 30));
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D3c buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getConfirmButton()->getRect(), 142, 142, 90, 30),
                  "D3c explicit confirm preserved");
            CHECK(nearRect(d->getCancelButton()->getRect(), 142, 142, 80, 28),
                  "D3c cancel stays natural slot");
            CHECK(rectsOverlap(d->getCancelButton()->getRect(),
                               d->getConfirmButton()->getRect()),
                  "D3c overlap allowed and documented");
        }
        closeDialog(d);
    }

    // D4：仅显式取消
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm,
                            SRect(), SRect(20, 20, 90, 30));
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D4 buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getCancelButton()->getRect(), 20, 20, 90, 30),
                  "D4 explicit cancel preserved");
            CHECK(nearRect(d->getConfirmButton()->getRect(), 230, 142, 80, 28),
                  "D4 confirm natural right");
        }
        closeDialog(d);
    }

    // D5：两侧显式，order 不覆盖
    {
        auto d = makeDialog(DialogButtonOrder::ConfirmCancel,
                            SRect(20, 20, 90, 30), SRect(200, 20, 90, 30));
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D5 buttons exist");
        if (d->getConfirmButton() && d->getCancelButton()) {
            CHECK(nearRect(d->getConfirmButton()->getRect(), 20, 20, 90, 30),
                  "D5 confirm explicit");
            CHECK(nearRect(d->getCancelButton()->getRect(), 200, 20, 90, 30),
                  "D5 cancel explicit");
        }
        closeDialog(d);
    }
}

static void testVisibility() {
    // D6：创建前隐藏确认；内容区保留按钮行
    {
        auto content = make_shared<Label>(nullptr, SRect());
        auto d = makeDialog(DialogButtonOrder::CancelConfirm,
                            SRect(), SRect(), false, content);
        CHECK(d->getConfirmButton() == nullptr, "D6 confirm not created");
        CHECK(d->getCancelButton() != nullptr, "D6 cancel exists");
        if (d->getCancelButton()) {
            CHECK(nearRect(d->getCancelButton()->getRect(), 230, 142, 80, 28),
                  "D6 cancel falls back to right slot");
        }
        CHECK(content && nearRect(content->getRect(), 10, 10, 300, 122),
              "D6 content reserves button row (10,10,300,122)");
        closeDialog(d);
    }

    // D6b：confirm-visible=false 时显式 confirm rect 不参与布局
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm,
                            SRect(20, 20, 90, 30), SRect(), false);
        CHECK(d->getConfirmButton() == nullptr, "D6b hidden confirms no button");
        CHECK(d->getCancelButton() &&
                  nearRect(d->getCancelButton()->getRect(), 230, 142, 80, 28),
              "D6b cancel ignores hidden confirm rect");
        closeDialog(d);
    }

    // D7：运行期隐藏/恢复多次，无重复按钮
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm);
        CHECK(d->getConfirmButton() != nullptr, "D7 confirm initially exists");
        const size_t initialChildren = d->getChildren().size();
        for (int i = 0; i < 3; ++i) {
            d->setConfirmButtonVisible(false);
            CHECK(d->getConfirmButton() && !d->getConfirmButton()->getVisible(),
                  "D7 hidden after false");
            CHECK(d->getCancelButton() &&
                      nearRect(d->getCancelButton()->getRect(), 230, 142, 80, 28),
                  "D7 cancel right while confirm hidden");

            d->setConfirmButtonVisible(true);
            CHECK(d->getConfirmButton() && d->getConfirmButton()->getVisible(),
                  "D7 visible after true");
            CHECK(d->getCancelButton() &&
                      nearRect(d->getCancelButton()->getRect(), 142, 142, 80, 28),
                  "D7 cancel left after confirm restored");
            CHECK(d->getChildren().size() == initialChildren,
                  "D7 no duplicate buttons across toggles");
        }
        closeDialog(d);
    }
}

static void testRecreateAndColorPicker() {
    // D12：removeAllControls() 后 recreateButtons() 必须重建两个按钮
    {
        auto d = makeDialog(DialogButtonOrder::CancelConfirm);
        CHECK(d->getConfirmButton() && d->getCancelButton(), "D12 initial buttons");
        d->removeAllControls();
        d->recreateButtons();
        CHECK(d->getConfirmButton() != nullptr && d->getCancelButton() != nullptr,
              "D12 recreate both buttons after removeAllControls");
        bool hasConfirmChild = false, hasCancelChild = false;
        for (auto& child : d->getChildren()) {
            if (child == d->getConfirmButton()) hasConfirmChild = true;
            if (child == d->getCancelButton()) hasCancelChild = true;
        }
        CHECK(hasConfirmChild && hasCancelChild, "D12 buttons reattached to children");
        CHECK(d->getConfirmButton() && d->getConfirmButton()->getVisible(),
              "D12 recreated confirm visible");
        CHECK(d->getCancelButton() &&
                  nearRect(d->getCancelButton()->getRect(), 142, 142, 80, 28),
              "D12 recreated cancel layout");
        CHECK(d->getConfirmButton() &&
                  nearRect(d->getConfirmButton()->getRect(), 230, 142, 80, 28),
              "D12 recreated confirm layout");
        closeDialog(d);
    }

    // D12b：ColorPicker 首次打开后内部 Dialog 仍有两个按钮
    {
        auto cp = ColorPickerBuilder(nullptr, SRect(40, 40, 96, 24))
                      .setColor("#FF0000")
                      .build();
        BENCH->addControl(cp);
        SRect dr = cp->getDrawRect();
        shared_ptr<Event> down = make_shared<Event>(EventType::MouseDown);
        down->mouseButton.x = dr.left + dr.width * 0.5f;
        down->mouseButton.y = dr.top + dr.height * 0.5f;
        down->mouseButton.button = MouseButton::Left;
        cp->handleEvent(down);

        shared_ptr<Dialog> cpDialog;
        for (auto& child : BENCH->getChildren()) {
            if (auto d = dynamic_pointer_cast<Dialog>(child)) cpDialog = d;
        }
        CHECK(cpDialog != nullptr, "D12b ColorPicker dialog opened");
        if (cpDialog) {
            CHECK(cpDialog->getConfirmButton() != nullptr &&
                  cpDialog->getCancelButton() != nullptr,
                  "D12b ColorPicker dialog has confirm and cancel");
            CHECK(cpDialog->getConfirmButton() &&
                  cpDialog->getConfirmButton()->getVisible(),
                  "D12b ColorPicker confirm visible");
            cpDialog->close(DialogResult::Cancelled);
        }
        BENCH->removeControl(cp);
    }
}

static void testPropertiesAndJson() {    // D8/D10：C ABI / 非法值 / ConfirmPopup 不响应
    {
        UIControlHandle h = UICornerstone_CreateDialog(g_uiInstance, "OK", "Cancel",
                                                       0, 0, 320, 180, 1.0f, 1.0f);
        CHECK(h != nullptr, "D8 C ABI CreateDialog");
        if (h) {
            CHECK(UICornerstone_SetEnum(g_uiInstance, h, "button-order",
                                        "confirm-cancel") == 1,
                  "D8 C ABI SetEnum confirm-cancel");
            char buf[32] = {0};
            CHECK(UICornerstone_GetEnum(g_uiInstance, h, "button-order", buf,
                                        (int)sizeof(buf)) == 1 &&
                  strcmp(buf, "confirm-cancel") == 0,
                  "D8 C ABI GetEnum confirm-cancel");
            CHECK(UICornerstone_SetEnum(g_uiInstance, h, "button-order", "xxx") == 0,
                  "D10 invalid enum rejected");
            CHECK(UICornerstone_GetEnum(g_uiInstance, h, "button-order", buf,
                                        (int)sizeof(buf)) == 1 &&
                  strcmp(buf, "confirm-cancel") == 0,
                  "D10 invalid keeps value");
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "confirm-visible", 0) == 1,
                  "D8b C ABI hide confirm");
            void* btn = nullptr;
            CHECK(UICornerstone_GetPtr(g_uiInstance, h, "confirm-button", &btn) == 1 &&
                  btn != nullptr, "D8b confirm handle still queryable");
            if (btn) {
                int vis = -1;
                CHECK(UICornerstone_GetBool(g_uiInstance,
                          reinterpret_cast<UIControlHandle>(btn), "visible", &vis) == 1 &&
                      vis == 0, "D8b confirm hidden via C ABI");
            }
            CHECK(UICornerstone_SetBool(g_uiInstance, h, "confirm-visible", 1) == 1,
                  "D8b C ABI show confirm");
            if (btn) {
                int vis = -1;
                CHECK(UICornerstone_GetBool(g_uiInstance,
                          reinterpret_cast<UIControlHandle>(btn), "visible", &vis) == 1 &&
                      vis == 1, "D8b confirm visible after restore");
            }
            UICornerstone_SetBool(g_uiInstance, h, "visible", 0);
        }

        UIControlHandle cp = UICornerstone_CreateConfirmPopup(g_uiInstance, "OK",
                                                              0, 0, 200, 120, 1.0f, 1.0f);
        CHECK(cp != nullptr, "D8 C ABI CreateConfirmPopup");
        if (cp) {
            CHECK(UICornerstone_SetEnum(g_uiInstance, cp, "button-order",
                                        "confirm-cancel") == 0,
                  "D8 ConfirmPopup rejects button-order");
        }
    }

    // D9：JSON 解析/读回
    {
        LayoutParser p;
        auto root = p.parseLayout(R"({"controls":[
            {"type":"dialog","id":"dlgJson","rect":{"x":0,"y":0,"w":320,"h":180},
             "button-order":"confirm-cancel",
             "confirm-button":{"text":"OK"},"cancel-button":{"text":"Cancel"}}]})");
        auto d = dynamic_pointer_cast<Dialog>(p.findControlById("dlgJson"));
        const char* v = "";
        CHECK(root && d && d->getEnumProperty(PropertyNames::kButtonOrder, v) &&
              strcmp(v, "confirm-cancel") == 0,
              "D9 JSON button-order readback");
        if (d) {
            BENCH->addControl(root);
            d->create();
            d->open();
            CHECK(d->getConfirmButton() && d->getConfirmButton()->getCaption() == "OK",
                  "D9 JSON confirm text");
            CHECK(d->getCancelButton() && d->getCancelButton()->getCaption() == "Cancel",
                  "D9 JSON cancel text");
            d->close(DialogResult::Cancelled);
        }

        // D9b：dialogs 数组路径
        {
            const char* json = R"({"controls":[{"type":"panel","id":"root","rect":{"x":0,"y":0,"w":400,"h":300}}],
                "dialogs":[{"type":"dialog","id":"dlgDialogs","rect":{"x":0,"y":0,"w":320,"h":180},
                 "button-order":"confirm-cancel",
                 "confirm-button":{"text":"OK"},"cancel-button":{"text":"Cancel"}}]})";
            CHECK(UICornerstone_LoadLayout(g_uiInstance, json) == 1,
                  "D9b dialogs layout load");
            UIControlHandle hd = UICornerstone_FindControl(g_uiInstance, "dlgDialogs");
            CHECK(hd != nullptr, "D9b dialog found");
            if (hd) {
                void* btn = nullptr;
                CHECK(UICornerstone_GetPtr(g_uiInstance, hd, "confirm-button", &btn) == 1 &&
                      btn != nullptr, "D9b confirm button handle");
                if (btn) {
                    char cap[64] = {0};
                    int len = 0;
                    CHECK(UICornerstone_GetString(g_uiInstance,
                              reinterpret_cast<UIControlHandle>(btn), "caption",
                              cap, (int)sizeof(cap), &len) == 1,
                          "D9b confirm caption readable");
                    CHECK(strcmp(cap, "OK") == 0, "D9b dialogs confirm text OK");
                }
            }
        }
    }

    // D11：几何参数不受 order 影响
    {
        auto d = makeDialog(DialogButtonOrder::ConfirmCancel);
        float bh = 0, gap = 0;
        CHECK(d->getFloatProperty(PropertyNames::kButtonHeight, bh) && bh == 28.0f,
              "D11 button-height unchanged");
        CHECK(d->getFloatProperty(PropertyNames::kButtonGap, gap) && gap == 8.0f,
              "D11 button-gap unchanged");
        closeDialog(d);
    }
}

static void runChecks() {
    testLayouts();
    testVisibility();
    testRecreateAndColorPicker();
    testPropertiesAndJson();
    printf("== CR20261210001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class Cr10001App : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_dialog_button_order");
        BENCH->setOnInitial([](shared_ptr<Bench>) {});
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
        ++g_frame;
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(24, 24, 28));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<Cr10001App, 800, 600>(argc, argv);
}
