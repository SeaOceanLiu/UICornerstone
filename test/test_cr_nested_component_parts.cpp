// CR20261213001/13002：嵌套组件部件覆盖（ComponentPart v4 + 运行期重放）
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {

int g_pass = 0;
int g_fail = 0;

#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

string hx(const SColor& c) { return c.toHex(true); }

Button* button(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Button*>(static_cast<Control*>(h)) : nullptr;
}

bool colorIs(Button* b, const char* expected) {
    return b && hx(b->getBackgroundStateColor().getNormal()) == expected;
}

UIControlHandle handleOf(Control* c) {
    return reinterpret_cast<UIControlHandle>(c);
}

long snap(const char* key) {
    const string s = g_uiInstance->nestedPartDebugSnapshot();
    const string pat = string(key) + "=";
    auto pos = s.find(pat);
    if (pos == string::npos) return -1;
    return strtol(s.c_str() + pos + pat.size(), nullptr, 10);
}

bool c19StateColorsOk(Button* b) {
    if (!b) return false;
    StateColor sc = b->getBackgroundStateColor();
    return hx(sc.getNormal()) == "#FF0000FF" &&
           hx(sc.getHover()) == "#00FF00FF" &&
           hx(sc.getPressed()) == "#0000FFFF" &&
           hx(sc.getDisabled()) == "#808080FF";
}

bool c19FontAndBorderOk(Button* b) {
    if (!b) return false;
    int fontSize = 0;
    int borderVisible = 0;
    return b->getIntProperty(PropertyNames::kFontSize, fontSize) && fontSize == 15 &&
           b->getBoolProperty(PropertyNames::kBorderVisible, borderVisible) &&
           borderVisible != 0;
}

void runC19Variant(const char* name, int order, bool detachOnly, bool preCaption) {
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_nested_component_parts.json").c_str()) == 1,
          (string("C19/N8c ") + name + " layout reload").c_str());
    auto* a1 = dynamic_cast<ControlImpl*>(
        static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_1")));
    Button* oldTarget = button("b1__inst_A_1__btn1");
    CHECK(a1 && oldTarget, (string("C19/N8c ") + name + " replacement targets found").c_str());
    if (!a1 || !oldTarget) return;

    shared_ptr<Control> oldHolder;
    if (detachOnly) {
        for (const auto& child : a1->getChildren())
            if (child.get() == oldTarget) { oldHolder = child; break; }
        a1->removeControl(oldHolder);
    } else {
        UICornerstone_DestroyControl(g_uiInstance, reinterpret_cast<UIControlHandle>(
            static_cast<Control*>(oldTarget)));
    }

    auto replacement = make_shared<Button>(nullptr, SRect(10, 10, 90, 30));
    if (preCaption) replacement->setCaption("TMP");
    auto assignId = [&]() {
        CHECK(UICornerstone_SetControlId(
                  g_uiInstance,
                  reinterpret_cast<UIControlHandle>(static_cast<Control*>(replacement.get())),
                  "b1__inst_A_1__btn1") == 1,
              (string("C19/N8c ") + name + " SetControlId").c_str());
    };
    if (order == 1) {
        assignId();
        a1->addControl(replacement);
        replacement->create();
    } else if (order == 2) {
        replacement->create();
        assignId();
        a1->addControl(replacement);
    } else {
        a1->addControl(replacement);
        replacement->create();
        assignId();
    }
    g_uiInstance->flushNestedPartReapply();

    CHECK(replacement->getCaption() == u8"一号",
          (string("C19/N8c ") + name + " replays caption").c_str());
    CHECK(c19StateColorsOk(replacement.get()),
          (string("C19/N8c ") + name + " replays four-state colors").c_str());
    CHECK(c19FontAndBorderOk(replacement.get()),
          (string("C19/N8c ") + name + " replays font/border").c_str());

    for (int i = 0; i < 2; ++i) g_uiInstance->flushNestedPartReapply();
    CHECK(c19StateColorsOk(replacement.get()) &&
          g_uiInstance->nestedPartDebugSnapshot().find("detached=0") != string::npos,
          (string("C19/N8c ") + name + " repeated flush stable").c_str());

    oldHolder.reset();
}

void runChecks() {
    // C24/N8h：首次加载前关闭自动 flush，证明 parser 未直接应用 nested leaf。
    g_uiInstance->setNestedPartAutoFlush(false);
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_nested_component_parts.json").c_str()) == 1,
          "C24/N8h nested component layout load (auto-flush deferred)");
    Button* preFlush = button("b1__inst_A_1__btn1");
    CHECK(preFlush && colorIs(preFlush, "#123456FF"),
          "C24/N8h parser did not apply nested leaf before flush");
    CHECK(snap("applied") == 0, "C24/N8h no nested apply before flush");
    g_uiInstance->setNestedPartAutoFlush(true);
    g_uiInstance->flushNestedPartReapply();
    CHECK(preFlush && colorIs(preFlush, "#FF0000FF"),
          "C24/N8h initial flush applies nested leaf once");
    CHECK(snap("applied") == snap("entries"),
          "C24/N8h each nested entry applied exactly once");

    Button* b1a1 = button("b1__inst_A_1__btn1");
    Button* b1a2 = button("b1__inst_A_1__btn2");
    Button* b1b1 = button("b1__inst_A_2__btn1");
    Button* b1b2 = button("b1__inst_A_2__btn2");
    Button* b2a1 = button("b2__inst_A_1__btn1");
    Button* b2a2 = button("b2__inst_A_1__btn2");
    Button* b2b1 = button("b2__inst_A_2__btn1");
    Button* b2b2 = button("b2__inst_A_2__btn2");
    CHECK(b1a1 && b1a2 && b1b1 && b1b2 && b2a1 && b2a2 && b2b1 && b2b2,
          "N1b nested leaf targets present");

    CHECK(b1a1 && b1a1->getCaption() == u8"一号",
          "N2 template default caption uses B instance prop");
    CHECK(b2a1 && b2a1->getCaption() == u8"二号",
          "N2b second B instance default caption");
    CHECK(b1b1 && b1b1->getCaption() == "A2-1",
          "N2c template default caption survives color override");

    CHECK(colorIs(b1a1, "#FF0000FF"), "N3 b1 A1 btn1 red");
    CHECK(colorIs(b1a2, "#0000FFFF"), "N3b b1 A1 btn2 blue");
    CHECK(colorIs(b1b1, "#00FF00FF"), "N3c b1 A2 btn1 green");
    CHECK(colorIs(b1b2, "#FFFF00FF"), "N3d b1 A2 btn2 yellow");

    CHECK(colorIs(b2a1, "#000000FF"), "N4 b2 A1 btn1 black");
    CHECK(colorIs(b2a2, "#FFFFFFFF"), "N4b b2 A1 btn2 white");
    CHECK(colorIs(b2b1, "#808080FF"), "N4c b2 A2 btn1 gray");
    CHECK(colorIs(b2b2, "#404040FF"), "N4d b2 A2 btn2 dark gray");

    Button* c1a1 = button("c1__inst_B__inst_A_1__btn1");
    Button* c1a2 = button("c1__inst_B__inst_A_1__btn2");
    Button* c1b1 = button("c1__inst_B__inst_A_2__btn1");
    Button* c1b2 = button("c1__inst_B_2__inst_A_1__btn1");
    CHECK(c1a1 && c1a2 && c1b1 && c1b2, "N5 C->B->A leaf targets present");
    CHECK(c1a1 && c1a1->getCaption() == u8"默认",
          "N5b B template default caption on C instance");
    CHECK(colorIs(c1a1, "#111111FF"),
          "N5c B template default color preserved");
    CHECK(c1a2 && c1a2->getCaption() == "C-1",
          "N6 C nested caption override");
    CHECK(colorIs(c1a2, "#AA00AAFF"),
          "N6b C->B->A nested color override");
    CHECK(c1b1 && c1b1->getCaption() == "A2-1",
          "N6c sibling A default preserved");
    CHECK(colorIs(c1b2, "#00FFFFFF"),
          "N6d C sibling B path isolation");
    CHECK(colorIs(c1a1, "#111111FF"),
          "N6e first C B path preserved");

    auto* b1Root = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b1"));
    auto* a1Root = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_1"));
    CHECK(b1Root && a1Root, "N8 roots found");

    // C17/N8a：外层 B 根 recreate
    if (b1Root) {
        b1Root->setContext(b1Root->getContext());
        g_uiInstance->flushNestedPartReapply();
        CHECK(colorIs(button("b1__inst_A_1__btn1"), "#FF0000FF") &&
              colorIs(button("b1__inst_A_1__btn2"), "#0000FFFF") &&
              colorIs(button("b1__inst_A_2__btn1"), "#00FF00FF") &&
              colorIs(button("b1__inst_A_2__btn2"), "#FFFF00FF"),
              "C17/N8a outer B root recreate replays all four colors");
    }
    // C18/N8b：内层 A 根 recreate（不重建子控件）
    if (a1Root) {
        a1Root->setContext(a1Root->getContext());
        g_uiInstance->flushNestedPartReapply();
        CHECK(colorIs(button("b1__inst_A_1__btn1"), "#FF0000FF") &&
              colorIs(button("b1__inst_A_1__btn2"), "#0000FFFF"),
              "C18/N8b inner A root recreate replays nested colors");
    }

    // C23/N8g：主题晚应用不覆盖嵌套显式值
    CHECK(UICornerstone_ApplyTheme(
              g_uiInstance,
              "{\"styles\":[{\"selector\":\"button\",\"declarations\":{\"background\":\"#333333FF\"}}]}")
              == 1,
          "C23/N8g runtime theme applied");
    CHECK(colorIs(button("b1__inst_A_1__btn1"), "#FF0000FF"),
          "C23/N8g nested explicit red not overridden by late theme");
    CHECK(colorIs(button("b1__inst_A_2__btn1"), "#00FF00FF"),
          "C23/N8g nested explicit green not overridden by late theme");
    CHECK(colorIs(button("c1__inst_B__inst_A_1__btn1"), "#111111FF"),
          "C23/N8g template nested explicit not overridden by late theme");

    // C20/N8d-parent：父容器 detach / reattach
    auto* b1Impl = dynamic_cast<ControlImpl*>(b1Root);
    if (b1Impl && a1Root) {
        shared_ptr<Control> aHolder;
        for (const auto& child : b1Impl->getChildren())
            if (child.get() == a1Root) { aHolder = child; break; }
        if (aHolder) {
            b1Impl->removeControl(aHolder);
            g_uiInstance->flushNestedPartReapply();
            b1Impl->addControl(aHolder);
            g_uiInstance->flushNestedPartReapply();
            CHECK(colorIs(button("b1__inst_A_1__btn1"), "#FF0000FF") &&
                  colorIs(button("b1__inst_A_1__btn2"), "#0000FFFF"),
                  "C20/N8d parent detach/reattach restores subtree entries");
        }
    }

    // C20/N8d：target detach / reattach
    auto* a1Impl = dynamic_cast<ControlImpl*>(a1Root);
    if (a1Impl) {
        Button* target = button("b1__inst_A_1__btn2");
        shared_ptr<Control> holder;
        if (target) for (const auto& child : a1Impl->getChildren())
            if (child.get() == target) { holder = child; break; }
        if (holder) {
            a1Impl->removeControl(holder);
            g_uiInstance->flushNestedPartReapply();
            a1Impl->addControl(holder);
            g_uiInstance->flushNestedPartReapply();
            CHECK(colorIs(button("b1__inst_A_1__btn2"), "#0000FFFF"),
                  "C20/N8d target detach/reattach replays nested color");
        }
    }

    // C25/N8i：target id change reindex + config.id 同步
    Button* renameTarget = button("b1__inst_A_2__btn1");
    const string renameOld = "b1__inst_A_2__btn1";
    if (renameTarget) {
        UICornerstone_SetControlId(
            g_uiInstance, handleOf(renameTarget),
            "b1__inst_A_2__btn1_renamed");
        g_uiInstance->flushNestedPartReapply();
        CHECK(colorIs(renameTarget, "#00FF00FF"),
              "C25/N8i target id change reindexes and replays");
        // 冲突：改成同容器已有 id，必须拒绝且不写错目标。
        CHECK(UICornerstone_SetControlId(
                  g_uiInstance, handleOf(renameTarget),
                  "b1__inst_A_2__btn2") == 0,
              "C25/N8i conflicting id rejected");
        CHECK(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_2__btn1_renamed") ==
                  handleOf(renameTarget),
              "C25/N8i rejected conflict keeps current id");

        // 空 id：移除注册但保留 entry；恢复 id 后重放。
        CHECK(UICornerstone_SetControlId(
                  g_uiInstance, handleOf(renameTarget), "") == 1,
              "C25/N8i empty id unregisters");
        CHECK(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_2__btn1_renamed") == nullptr,
              "C25/N8i empty id removes lookup");
        g_uiInstance->flushNestedPartReapply();
        CHECK(UICornerstone_SetControlId(
                  g_uiInstance, handleOf(renameTarget),
                  renameOld.c_str()) == 1,
              "C25/N8i id restored");
        g_uiInstance->flushNestedPartReapply();
        CHECK(UICornerstone_FindControl(g_uiInstance, renameOld.c_str()) ==
                  handleOf(renameTarget),
              "C25/N8i restored id reindexed");
        CHECK(colorIs(renameTarget, "#00FF00FF"),
              "C25/N8i restored id keeps nested color");
    }

    // C21/N8e：两个 B 实例同路径 target missing 各自 Warning，不互吞。
    {
        Button* m1 = button("b1__inst_A_2__btn1");
        Button* m2 = button("b2__inst_A_2__btn1");
        auto* root1 = dynamic_cast<ControlImpl*>(
            static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_2")));
        auto* root2 = dynamic_cast<ControlImpl*>(
            static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b2__inst_A_2")));
        long warnedBefore = snap("warned");
        shared_ptr<Control> h1, h2;
        if (root1 && m1) for (const auto& child : root1->getChildren())
            if (child.get() == m1) { h1 = child; break; }
        if (root2 && m2) for (const auto& child : root2->getChildren())
            if (child.get() == m2) { h2 = child; break; }
        if (h1 && h2) {
            root1->removeControl(h1);
            root2->removeControl(h2);
            g_uiInstance->flushNestedPartReapply();
            CHECK(snap("warned") - warnedBefore >= 2,
                  "C21/N8e two instances warn independently");
            root1->addControl(h1);
            root2->addControl(h2);
            g_uiInstance->flushNestedPartReapply();
            CHECK(colorIs(button("b1__inst_A_2__btn1"), "#00FF00FF") &&
                  colorIs(button("b2__inst_A_2__btn1"), "#808080FF"),
                  "C21/N8e both targets replay after reattach");
        }
    }

    // C25/N8i：create -> SetId 的类型不符只诊断，不写错目标。
    {
        Button* mismatchTarget = button("b2__inst_A_1__btn1");
        auto* mismatchRoot = dynamic_cast<ControlImpl*>(
            static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b2__inst_A_1")));
        long entriesBefore = snap("entries");
        long warnedBefore = snap("warned");
        if (mismatchTarget && mismatchRoot) {
            UICornerstone_DestroyControl(
                g_uiInstance, handleOf(mismatchTarget));
            auto lbl = make_shared<Label>(nullptr, SRect(10, 10, 90, 30));
            mismatchRoot->addControl(lbl);
            lbl->create();
            const string labelBg = hx(lbl->getBackgroundStateColor().getNormal());
            UICornerstone_SetControlId(
                g_uiInstance, handleOf(lbl.get()),
                "b2__inst_A_1__btn1");
            g_uiInstance->flushNestedPartReapply();
            CHECK(dynamic_cast<Label*>(static_cast<Control*>(
                      UICornerstone_FindControl(g_uiInstance, "b2__inst_A_1__btn1"))) == lbl.get(),
                  "C25/N8i mismatched replacement keeps its id");
            CHECK(hx(lbl->getBackgroundStateColor().getNormal()) == labelBg,
                  "C25/N8i type mismatch does not write target color");
            CHECK(snap("warned") > warnedBefore,
                  "C25/N8i type mismatch diagnosed");
            CHECK(snap("entries") == entriesBefore,
                  "C25/N8i config entry preserved after mismatch");
            UICornerstone_DestroyControl(
                g_uiInstance, handleOf(lbl.get()));
            g_uiInstance->flushNestedPartReapply();
        }
        // 类型不符用例留下了 detached entry；重新加载主布局恢复干净状态。
        CHECK(UICornerstone_LoadLayoutFromFile(
                  g_uiInstance,
                  (Platform::GetBasePath() + "layouts/cr_nested_component_parts.json").c_str()) == 1,
              "C25/N8i mismatch cleanup reload");
        CHECK(colorIs(button("b1__inst_A_1__btn1"), "#FF0000FF"),
              "C25/N8i mismatch cleanup reload replays nested color");
    }

    // C22/N8f：重复 flush 幂等，debug snapshot 无 detached 残留。
    {
        long appliedBefore = snap("applied");
        for (int i = 0; i < 3; ++i) g_uiInstance->flushNestedPartReapply();
        CHECK(colorIs(button("b1__inst_A_1__btn2"), "#0000FFFF"),
              "C22/N8f repeated flush remains stable");
        CHECK(snap("applied") == appliedBefore,
              "C22/N8f repeated flush does not reapply");
        CHECK(g_uiInstance->nestedPartDebugSnapshot().find("detached=0") != string::npos,
              "C22/N8f debug snapshot has no detached entry");
        CHECK(snap("refs") == snap("entries"),
              "C22/N8f reverse index matches entries");
    }

    // C27/N8k：parse 失败/空布局保留旧 active entries。
    CHECK(UICornerstone_LoadLayout(g_uiInstance, "{\"controls\":[{\"type\":\"bogus\"}]}") == 0,
          "C27/N8k invalid layout rejected");
    CHECK(UICornerstone_LoadLayout(g_uiInstance, "{\"controls\":[]}") == 0,
          "C27/N8k empty layout rejected");
    CHECK(colorIs(button("b1__inst_A_1__btn1"), "#FF0000FF"),
          "C27/N8k old nested color preserved after parse failures");
    CHECK(snap("refs") == snap("entries") && snap("detached") == 0,
          "C27/N8k old entries/index intact after failures");

    // C28/N8l：外层 root 先销毁，再销毁持有的嵌套 root/target。
    {
        b1Root = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b1"));
        a1Root = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_1"));
        CHECK(b1Root && a1Root, "C28/N8l roots refreshed after reload");
        long rootsBefore = snap("roots");
        long entriesBefore = snap("entries");
        shared_ptr<Control> heldA1, heldTarget;
        if (a1Root) {
            auto* a1SpImpl = dynamic_cast<ControlImpl*>(a1Root);
            if (a1SpImpl) heldA1 = a1SpImpl->shared_from_this();
            a1Impl = dynamic_cast<ControlImpl*>(a1Root);
            Button* target = button("b1__inst_A_1__btn2");
            if (a1Impl && target) {
                for (const auto& child : a1Impl->getChildren())
                    if (child.get() == target) { heldTarget = child; break; }
            }
        }
        if (b1Root)
            UICornerstone_DestroyControl(g_uiInstance,
                                         reinterpret_cast<UIControlHandle>(b1Root));
        g_uiInstance->flushNestedPartReapply();
        CHECK(UICornerstone_FindControl(g_uiInstance, "b1__inst_A_1__btn1") == nullptr,
              "C28/N8l outer root destroy clears targets without crash");
        CHECK(snap("roots") == rootsBefore - 3,
              "C28/N8l outer root clears nested root markers");
        CHECK(snap("entries") == entriesBefore - 4,
              "C28/N8l outer root clears entries");
        CHECK(snap("refs") == snap("entries") && snap("markers") == snap("roots"),
              "C28/N8l reverse index/markers consistent after outer destroy");
        heldTarget.reset();   // 后销毁 target
        heldA1.reset();       // 再销毁嵌套 root
        g_uiInstance->flushNestedPartReapply();
        CHECK(snap("refs") == snap("entries") && snap("markers") == snap("roots") &&
              snap("detached") == 0,
              "C28/N8l late nested destroy is a safe no-op");
    }

    // C26/N8j：无 id 实例生成稳定 id/rootKey；连续加载无残留。
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_nested_component_noid.json").c_str()) == 1,
          "C26/N8j no-id layout loads");
    CHECK(colorIs(button("_comp_B_1__inst_A_1__btn1"), "#FF0000FF"),
          "C26/N8j generated instance id nested color");
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_nested_component_noid.json").c_str()) == 1,
          "C26/N8j no-id layout reloads");
    CHECK(colorIs(button("_comp_B_1__inst_A_1__btn1"), "#FF0000FF"),
          "C26/N8j generated id stable across reload");
    CHECK(snap("roots") == 2 && snap("entries") == 1 && snap("refs") == 1 &&
          snap("markers") == 2 && snap("dirty") == 0 && snap("detached") == 0,
          "C26/N8j no residual roots/entries after consecutive loads");

    // C26/N8j：重复组件实例 id 被拒绝（只保留首个实例根）。
    CHECK(UICornerstone_LoadLayout(
              g_uiInstance,
              "{\"components\":{\"A\":{\"template\":{\"type\":\"panel\",\"rect\":{\"x\":0,\"y\":0,\"w\":100,\"h\":80},"
              "\"children\":[{\"type\":\"button\",\"id\":\"btn1\",\"rect\":{\"x\":5,\"y\":5,\"w\":60,\"h\":20}}]},"
              "\"parts\":{\"btn1\":{\"id\":\"btn1\",\"schema\":\"button\",\"include\":[\"colors\"]}}}},"
              "\"controls\":[{\"type\":\"panel\",\"id\":\"dupRoot\",\"rect\":{\"x\":0,\"y\":0,\"w\":300,\"h\":200},"
              "\"children\":[{\"type\":\"A\",\"id\":\"same\",\"rect\":{\"x\":5,\"y\":5,\"w\":100,\"h\":80}},"
              "{\"type\":\"A\",\"id\":\"same\",\"rect\":{\"x\":5,\"y\":100,\"w\":100,\"h\":80}}]}]}") == 1,
          "C26/N8j duplicate component instance layout loads");
    CHECK(snap("roots") == 1 && snap("markers") == 1,
          "C26/N8j duplicate instance rejected (only first root)");
    CHECK(button("same__btn1") != nullptr,
          "C26/N8j first duplicate instance kept");

    // C19/N8c：同 id replacement 六种顺序（CR20261214001 方案 A）。
    runC19Variant("destroy_add_create_setid", 0, false, false);
    runC19Variant("destroy_setid_add_create", 1, false, false);
    runC19Variant("destroy_create_setid_add", 2, false, false);
    runC19Variant("destroy_precaption_add_setid", 0, false, true);
    runC19Variant("destroy_create_precaption_setid_add", 2, false, true);
    runC19Variant("detach_add_create_setid", 0, true, false);

    printf("== CR20261213001/13002 nested component parts: pass=%d fail=%d ==\n",
           g_pass, g_fail);
    fflush(stdout);
}

class NestedComponentPartsApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_nested_component_parts");
        BENCH->setOnInitial([](shared_ptr<Bench>) { runChecks(); });
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<NestedComponentPartsApp>(argc, argv);
}
