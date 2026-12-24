// CR20261211005：标准加载 context-menu-id 目标绑定（13 G4）回归。
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include "Bench.h"
#include "ContextMenu.h"
#include "ControlBase.h"
#include "EventTypes.h"
#include "Menu.h"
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

Control* rawCtl(UIControlHandle h) { return reinterpret_cast<Control*>(h); }
ControlImpl* rawImpl(UIControlHandle h) { return dynamic_cast<ControlImpl*>(rawCtl(h)); }
ContextMenu* rawMenu(UIControlHandle h) { return dynamic_cast<ContextMenu*>(rawCtl(h)); }

UIControlHandle findCtl(const char* id) { return UICornerstone_FindControl(g_uiInstance, id); }

bool loadLayout(const char* json) {
    return UICornerstone_LoadLayout(g_uiInstance, json) == 1;
}

string captureStdout(const function<void()>& fn) {
    fflush(stdout);
#ifdef _WIN32
    int saved = _dup(_fileno(stdout));
    FILE* tmp = tmpfile();
    if (saved < 0 || !tmp) {
        if (saved >= 0) _close(saved);
        if (tmp) fclose(tmp);
        fn();
        return string();
    }
    int tfd = _fileno(tmp);
    _dup2(tfd, _fileno(stdout));
    fn();
    fflush(stdout);
    _dup2(saved, _fileno(stdout));
    _close(saved);
#else
    int saved = dup(fileno(stdout));
    FILE* tmp = tmpfile();
    if (saved < 0 || !tmp) {
        if (saved >= 0) close(saved);
        if (tmp) fclose(tmp);
        fn();
        return string();
    }
    int tfd = fileno(tmp);
    dup2(tfd, fileno(stdout));
    fn();
    fflush(stdout);
    dup2(saved, fileno(stdout));
    close(saved);
#endif
    fseek(tmp, 0, SEEK_END);
    long sz = ftell(tmp);
    fseek(tmp, 0, SEEK_SET);
    string out;
    if (sz > 0) {
        out.resize((size_t)sz);
        size_t rd = fread(&out[0], 1, (size_t)sz, tmp);
        out.resize(rd);
    }
    fclose(tmp);
    return out;
}

int countSubstr(const string& text, const string& needle) {
    if (needle.empty()) return 0;
    int n = 0;
    size_t pos = 0;
    while ((pos = text.find(needle, pos)) != string::npos) {
        ++n;
        pos += needle.size();
    }
    return n;
}

void rightClickControl(Control* target) {
    if (!target || !BENCH) return;
    auto* impl = dynamic_cast<ControlImpl*>(target);
    if (!impl) return;
    SRect r = impl->getDrawRect();
    auto ev = make_shared<Event>(EventType::MouseDown);
    ev->mouseButton = {r.left + r.width * 0.5f, r.top + r.height * 0.5f, MouseButton::Right};
    BENCH->handleEvent(ev);
}

bool menuHasItem(ContextMenu* menu, const char* caption) {
    if (!menu || !menu->getMenuPanel()) return false;
    for (auto& item : menu->getMenuPanel()->getItems()) {
        if (item && item->getCaption() == caption) return true;
    }
    return false;
}

void closeMenu(ContextMenu* menu) {
    if (menu) menu->close();
}

const char* kOrderTargetFirst = R"({"controls":[
  {"type":"button","id":"t1","caption":"T1","rect":{"x":60,"y":60,"w":120,"h":40},"context-menu-id":"m1"},
  {"type":"context-menu","id":"m1","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"A1"}]}
]})";

const char* kOrderMenuFirst = R"({"controls":[
  {"type":"context-menu","id":"m1","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"A1"}]},
  {"type":"button","id":"t1","caption":"T1","rect":{"x":60,"y":60,"w":120,"h":40},"context-menu-id":"m1"}
]})";

void testOrderAndOpen() {
    // T1 target 在前 menu 在后
    {
        CHECK(loadLayout(kOrderTargetFirst), "T1 load target-before-menu");
        auto* t = rawImpl(findCtl("t1"));
        auto* m = rawMenu(findCtl("m1"));
        CHECK(t && m, "T1 target/menu found");
        CHECK(t && t->getContextMenu().get() == m, "T1 target bound to menu (order A)");
        rightClickControl(t);
        CHECK(m && m->isPopupVisible(), "T1 right click opens menu (order A)");
        CHECK(m && menuHasItem(m, "A1"), "T1 menu items populated");
        closeMenu(m);
    }
    // T1 menu 在前 target 在后
    {
        CHECK(loadLayout(kOrderMenuFirst), "T1 load menu-before-target");
        auto* t = rawImpl(findCtl("t1"));
        auto* m = rawMenu(findCtl("m1"));
        CHECK(t && m && t->getContextMenu().get() == m, "T1 target bound to menu (order B)");
        rightClickControl(t);
        CHECK(m && m->isPopupVisible(), "T1 right click opens menu (order B)");
        closeMenu(m);
    }
}

void testMultiTargetAndDestroyTarget() {
    const char* json = R"({"controls":[
      {"type":"button","id":"ta","caption":"A","rect":{"x":40,"y":40,"w":100,"h":36},"context-menu-id":"mShared"},
      {"type":"button","id":"tb","caption":"B","rect":{"x":200,"y":40,"w":100,"h":36},"context-menu-id":"mShared"},
      {"type":"context-menu","id":"mShared","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"Shared"}]}
    ]})";
    CHECK(loadLayout(json), "T2 load shared layout");
    UIControlHandle ha = findCtl("ta"), hb = findCtl("tb"), hm = findCtl("mShared");
    auto* ta = rawImpl(ha); auto* tb = rawImpl(hb); auto* m = rawMenu(hm);
    CHECK(ta && tb && m, "T2 controls found");
    CHECK(ta && ta->getContextMenu().get() == m, "T2 target A bound");
    CHECK(tb && tb->getContextMenu().get() == m, "T2 target B bound same menu");
    rightClickControl(ta);
    CHECK(m && m->isPopupVisible(), "T2 target A opens menu");
    closeMenu(m);
    rightClickControl(tb);
    CHECK(m && m->isPopupVisible(), "T2 target B opens menu");
    closeMenu(m);
    // 仅销毁目标 A，目标 B 仍正常
    UICornerstone_DestroyControl(g_uiInstance, ha);
    auto* tb2 = rawImpl(findCtl("tb"));
    CHECK(findCtl("ta") == nullptr && tb2 != nullptr, "T2 destroy A keeps B");
    CHECK(tb2 && tb2->getContextMenu().get() == m, "T2 B still bound after A destroy");
    rightClickControl(tb2);
    CHECK(m && m->isPopupVisible(), "T2 B still opens after A destroy");
    closeMenu(m);
}

void testMissingAndNonMenu() {
    const char* json = R"({"controls":[
      {"type":"button","id":"tMiss1","caption":"1","rect":{"x":40,"y":40,"w":100,"h":36},"context-menu-id":"nope"},
      {"type":"button","id":"tMiss2","caption":"2","rect":{"x":200,"y":40,"w":100,"h":36},"context-menu-id":"nope"},
      {"type":"button","id":"btnReal","caption":"Real","rect":{"x":40,"y":100,"w":100,"h":36}},
      {"type":"button","id":"tType","caption":"3","rect":{"x":200,"y":100,"w":100,"h":36},"context-menu-id":"btnReal"}
    ]})";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T3 load with missing/non-menu ids succeeds");
    auto* t1 = rawImpl(findCtl("tMiss1"));
    auto* t2 = rawImpl(findCtl("tMiss2"));
    auto* t3 = rawImpl(findCtl("tType"));
    CHECK(t1 && t1->getContextMenu() == nullptr, "T3 missing id unbound");
    CHECK(t2 && t2->getContextMenu() == nullptr, "T3 second missing id unbound");
    CHECK(t3 && t3->getContextMenu() == nullptr, "T3 non-context-menu id unbound");
    CHECK(countSubstr(log, "context-menu-id \"nope\"") == 1,
          "T3 missing id warning once (dedup across targets)");
    CHECK(countSubstr(log, "not found") >= 1, "T3 missing warning text");
    CHECK(countSubstr(log, "does not reference a context-menu control") == 1,
          "T3 non-menu reference warning text");
    rightClickControl(t1);
    CHECK(t1 && t1->getContextMenu() == nullptr, "T3 right click unbound target safe");
}

void testDuplicateMenuId() {
    const char* json = R"({"controls":[
      {"type":"label","id":"dummy","caption":"D","rect":{"x":0,"y":0,"w":10,"h":10}},
      {"type":"context-menu","id":"dup","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"D1"}]},
      {"type":"context-menu","id":"dup","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"D2"}]},
      {"type":"button","id":"tDup","caption":"Dup","rect":{"x":40,"y":40,"w":100,"h":36},"context-menu-id":"dup"},
      {"type":"context-menu","id":"ok","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"OK"}]},
      {"type":"button","id":"tOk","caption":"Ok","rect":{"x":200,"y":40,"w":100,"h":36},"context-menu-id":"ok"}
    ]})";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T4 load duplicate menu id succeeds");
    auto* td = rawImpl(findCtl("tDup"));
    auto* to = rawImpl(findCtl("tOk"));
    auto* kok = rawMenu(findCtl("ok"));
    CHECK(td && td->getContextMenu() == nullptr, "T4 duplicate-id target unbound");
    CHECK(to && kok && to->getContextMenu().get() == kok, "T4 valid other target bound");
    CHECK(countSubstr(log, "duplicate context-menu id \"dup\"") == 1,
          "T4 duplicate warning once");
    CHECK(countSubstr(log, "ambiguous duplicate context-menu id") == 1,
          "T4 ambiguous reference warning once");
    rightClickControl(to);
    CHECK(kok && kok->isPopupVisible() && menuHasItem(kok, "OK"), "T4 valid menu opens");
    closeMenu(kok);
}

void testCoexistAndMissingNoFallback() {
    const char* json = R"({"controls":[
      {"type":"button","id":"tCo","caption":"Co","rect":{"x":40,"y":40,"w":120,"h":36},
       "context-menu-id":"mId","context-menu":{"items":[{"caption":"Embedded"}]}},
      {"type":"button","id":"tLegacy","caption":"Legacy","rect":{"x":40,"y":100,"w":120,"h":36},
       "context-menu":{"items":[{"caption":"LegacyItem"}]}},
      {"type":"context-menu","id":"mId","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"IdItem"}]},
      {"type":"button","id":"tNoFallback","caption":"NF","rect":{"x":40,"y":160,"w":120,"h":36},
       "context-menu-id":"missingCo","context-menu":{"items":[{"caption":"ShouldNotShow"}]}}
    ]})";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T5/T6 load coexist layout succeeds");
    auto* tCo = rawImpl(findCtl("tCo"));
    auto* mId = rawMenu(findCtl("mId"));
    auto* tLegacy = rawImpl(findCtl("tLegacy"));
    auto* tNo = rawImpl(findCtl("tNoFallback"));
    CHECK(tCo && mId && tCo->getContextMenu().get() == mId, "T5 explicit ID wins coexisting embedded");
    rightClickControl(tCo);
    CHECK(mId && mId->isPopupVisible() && menuHasItem(mId, "IdItem") && !menuHasItem(mId, "Embedded"),
          "T5 right click opens ID menu only");
    closeMenu(mId);
    CHECK(countSubstr(log, "present on control \"tCo\"; context-menu-id takes precedence") == 1,
          "T5 precedence warning (specific target)");
    CHECK(tLegacy && tLegacy->getOwnedContextMenu() != nullptr, "T5 legacy embedded menu still works");
    rightClickControl(tLegacy);
    auto legacyMenu = tLegacy ? tLegacy->getOwnedContextMenu() : nullptr;
    CHECK(legacyMenu && legacyMenu->isPopupVisible() && menuHasItem(legacyMenu.get(), "LegacyItem"),
          "T5 legacy embedded opens");
    if (legacyMenu) legacyMenu->close();
    CHECK(tNo && tNo->getContextMenu() == nullptr && tNo->getOwnedContextMenu() == nullptr,
          "T6 explicit ID missing does not fallback to embedded");
    CHECK(countSubstr(log, "context-menu-id \"missingCo\"") >= 1, "T6 missing warning present");
    rightClickControl(tNo);
    CHECK(tNo && tNo->getContextMenu() == nullptr, "T6 right click safe no menu");
}

void testInvalidField() {
    const char* json = R"({"controls":[
      {"type":"button","id":"tEmpty","caption":"E","rect":{"x":40,"y":40,"w":100,"h":36},
       "context-menu-id":"","context-menu":{"items":[{"caption":"LegacyEmpty"}]}},
      {"type":"button","id":"tNum","caption":"N","rect":{"x":40,"y":100,"w":100,"h":36},
       "context-menu-id":123},
      {"type":"button","id":"tNumEmb","caption":"NE","rect":{"x":40,"y":160,"w":100,"h":36},
       "context-menu-id":456,"context-menu":{"items":[{"caption":"LegacyNum"}]}}
    ]})";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T7 invalid/empty context-menu-id load succeeds");
    auto* te = rawImpl(findCtl("tEmpty"));
    auto* tn = rawImpl(findCtl("tNum"));
    auto* tne = rawImpl(findCtl("tNumEmb"));
    CHECK(te && te->getOwnedContextMenu() != nullptr && te->getContextMenu() != nullptr,
          "T7 empty id ignored, embedded menu works");
    CHECK(tn && tn->getContextMenu() == nullptr, "T7 non-string id has no binding");
    CHECK(tne && tne->getOwnedContextMenu() != nullptr, "T7 non-string id ignored, embedded works");
    CHECK(countSubstr(log, "must be a non-empty string") == 3, "T7 invalid field warnings");
}

void testDestroyMenuUnbind() {
    const char* json = R"({"controls":[
      {"type":"button","id":"t8a","caption":"A","rect":{"x":40,"y":40,"w":100,"h":36},"context-menu-id":"m8"},
      {"type":"button","id":"t8b","caption":"B","rect":{"x":200,"y":40,"w":100,"h":36},"context-menu-id":"m8"},
      {"type":"context-menu","id":"m8","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"M8"}]}
    ]})";
    CHECK(loadLayout(json), "T8 load layout");
    UIControlHandle hm = findCtl("m8");
    auto* ta = rawImpl(findCtl("t8a"));
    auto* tb = rawImpl(findCtl("t8b"));
    CHECK(hm && ta && tb && ta->getContextMenu() && tb->getContextMenu(), "T8 initial bindings");
    string log = captureStdout([&]() {
        UICornerstone_DestroyControl(g_uiInstance, hm);
        rightClickControl(ta);
        rightClickControl(tb);
    });
    CHECK(findCtl("t8a") != nullptr && findCtl("t8b") != nullptr, "T8 targets remain after menu destroy");
    CHECK(ta->getContextMenu() == nullptr && tb->getContextMenu() == nullptr,
          "T8 targets unbound after menu destroy");
    CHECK(countSubstr(log, "context-menu-id") == 0, "T8 destroy/right click has no context-menu-id noise");
}

const char* kSelfJson = R"({"controls":[
  {"type":"context-menu","id":"selfCm","rect":{"x":0,"y":0,"w":10,"h":10},
   "context-menu-id":"selfCm","context-menu":{"items":[{"caption":"EmbeddedSelf"}]},
   "items":[{"caption":"OwnItem"}]},
  {"type":"context-menu","id":"otherCm","rect":{"x":0,"y":0,"w":10,"h":10},
   "items":[{"caption":"Other"}]},
  {"type":"context-menu","id":"cmToOther","rect":{"x":0,"y":0,"w":10,"h":10},
   "context-menu-id":"otherCm","items":[{"caption":"ToOther"}]}
]})";

void testSelfReference() {
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(kSelfJson); });
    CHECK(ok, "T9 self-reference layout loads");
    auto* self = rawImpl(findCtl("selfCm"));
    auto* toOther = rawImpl(findCtl("cmToOther"));
    CHECK(self && self->getContextMenu() == nullptr && self->getOwnedContextMenu() == nullptr,
          "T9 ContextMenu self id ignored and embedded not created");
    CHECK(toOther && toOther->getContextMenu() == nullptr && toOther->getOwnedContextMenu() == nullptr,
          "T9 ContextMenu target other ignored");
    CHECK(countSubstr(log, "ignored on context-menu control") >= 2,
          "T9 ContextMenu context-menu-id ignored warnings");
    CHECK(loadLayout(kSelfJson), "T9 self-reference reload safe");
}

void testComponentLocalGlobal() {
    const char* json = R"({
      "components": {
        "LocalCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":240,"h":140},
            "children":[
              {"type":"button","id":"openBtn","caption":"Open","rect":{"x":20,"y":20,"w":120,"h":36},"context-menu-id":"localCm"},
              {"type":"context-menu","id":"localCm","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"LocalItem"}]}
            ]
          }
        },
        "GlobalCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":240,"h":140},
            "children":[
              {"type":"button","id":"openBtn","caption":"Open","rect":{"x":20,"y":20,"w":120,"h":36},"context-menu-id":"globalMenu"}
            ]
          }
        }
      },
      "controls":[
        {"type":"LocalCard","id":"card1","rect":{"x":20,"y":20,"w":240,"h":140}},
        {"type":"LocalCard","id":"card2","rect":{"x":300,"y":20,"w":240,"h":140}},
        {"type":"GlobalCard","id":"card3","rect":{"x":20,"y":200,"w":240,"h":140}},
        {"type":"context-menu","id":"globalMenu","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"GlobalItem"}]}
      ]
    })";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T10 load component context-menu layout");
    auto* b1 = rawImpl(findCtl("card1__openBtn"));
    auto* m1 = rawMenu(findCtl("card1__localCm"));
    auto* b2 = rawImpl(findCtl("card2__openBtn"));
    auto* m2 = rawMenu(findCtl("card2__localCm"));
    auto* b3 = rawImpl(findCtl("card3__openBtn"));
    auto* mg = rawMenu(findCtl("globalMenu"));
    CHECK(b1 && m1 && b1->getContextMenu().get() == m1, "T10 card1 local binding");
    CHECK(b2 && m2 && b2->getContextMenu().get() == m2 && m1 != m2, "T10 card2 isolated local binding");
    CHECK(b3 && mg && b3->getContextMenu().get() == mg, "T10 card3 global binding");
    rightClickControl(b1);
    CHECK(m1 && m1->isPopupVisible() && menuHasItem(m1, "LocalItem"), "T10 card1 opens local");
    closeMenu(m1);
    rightClickControl(b3);
    CHECK(mg && mg->isPopupVisible() && menuHasItem(mg, "GlobalItem"), "T10 card3 opens global");
    closeMenu(mg);
    (void)log;
}

void testTemplateEmbeddedVsInstanceId() {
    const char* json = R"({
      "components": {
        "EmbedCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":240,"h":140},
            "context-menu":{"items":[{"caption":"TemplateEmbedded"}]},
            "children":[{"type":"label","id":"lbl","caption":"Embed","rect":{"x":20,"y":20,"w":120,"h":30}}]
          }
        }
      },
      "controls":[
        {"type":"EmbedCard","id":"ecMissing","rect":{"x":20,"y":20,"w":240,"h":140},"context-menu-id":"missingT13"},
        {"type":"EmbedCard","id":"ecValid","rect":{"x":320,"y":20,"w":240,"h":140},"context-menu-id":"overrideMenu"},
        {"type":"context-menu","id":"overrideMenu","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"OverrideItem"}]}
      ]
    })";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T13 load component embedded layout");
    auto* em = rawImpl(findCtl("ecMissing"));
    auto* ev = rawImpl(findCtl("ecValid"));
    auto* om = rawMenu(findCtl("overrideMenu"));
    CHECK(em && em->getContextMenu() == nullptr && em->getOwnedContextMenu() == nullptr,
          "T13(a) explicit missing clears template embedded, no fallback");
    CHECK(countSubstr(log, "context-menu-id \"missingT13\"") >= 1, "T13(a) warning present");
    rightClickControl(em);
    CHECK(em && em->getContextMenu() == nullptr, "T13(a) right click no template menu");
    CHECK(ev && om && ev->getContextMenu().get() == om && ev->getOwnedContextMenu() == nullptr,
          "T13(b) explicit valid overrides template embedded with weak binding");
    rightClickControl(ev);
    CHECK(om && om->isPopupVisible() && menuHasItem(om, "OverrideItem") && !menuHasItem(om, "TemplateEmbedded"),
          "T13(b) right click opens override menu only");
    closeMenu(om);
}

void testOuterOverrideAndEmbeddedPending() {
    const char* json = R"({
      "components": {
        "LocalRootCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":240,"h":140},
            "context-menu-id":"localMenu",
            "children":[
              {"type":"context-menu","id":"localMenu","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"InnerLocal"}]},
              {"type":"label","id":"lbl","rect":{"x":20,"y":20,"w":120,"h":30},"caption":"RootCard"}
            ]
          }
        }
      },
      "controls":[
        {"type":"LocalRootCard","id":"t14a","rect":{"x":20,"y":20,"w":240,"h":140},"context-menu-id":"missingT14"},
        {"type":"LocalRootCard","id":"t14b","rect":{"x":320,"y":20,"w":240,"h":140},"context-menu-id":"outerMenu"},
        {"type":"LocalRootCard","id":"t14c","rect":{"x":20,"y":200,"w":240,"h":140}},
        {"type":"LocalRootCard","id":"t16","rect":{"x":320,"y":200,"w":240,"h":140},
         "context-menu":{"items":[{"caption":"OuterEmbedded"}]}},
        {"type":"context-menu","id":"outerMenu","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"OuterItem"}]}
      ]
    })";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T14/T16 load component outer override layout");
    auto* a = rawImpl(findCtl("t14a"));
    auto* b = rawImpl(findCtl("t14b"));
    auto* c = rawImpl(findCtl("t14c"));
    auto* e = rawImpl(findCtl("t16"));
    auto* om = rawMenu(findCtl("outerMenu"));
    CHECK(a && a->getContextMenu() == nullptr && a->getOwnedContextMenu() == nullptr,
          "T14 outer explicit missing removes inner pending, no menu");
    CHECK(b && om && b->getContextMenu().get() == om && b->getOwnedContextMenu() == nullptr,
          "T14 outer explicit valid overrides inner pending");
    rightClickControl(b);
    CHECK(om && om->isPopupVisible() && menuHasItem(om, "OuterItem"), "T14 outer menu opens");
    closeMenu(om);
    auto* innerC = rawMenu(findCtl("t14c__localMenu"));
    CHECK(c && innerC && c->getContextMenu().get() == innerC, "T14 default template inner binding works");
    rightClickControl(c);
    CHECK(innerC && innerC->isPopupVisible() && menuHasItem(innerC, "InnerLocal"), "T14 inner menu opens");
    closeMenu(innerC);
    // 非阻塞注意 1：外层内嵌对象创建时清除模板先前 pending，优先打开外层内嵌
    auto ownedE = e ? e->getOwnedContextMenu() : nullptr;
    CHECK(e && ownedE && menuHasItem(ownedE.get(), "OuterEmbedded") && !menuHasItem(ownedE.get(), "InnerLocal"),
          "T16 outer embedded overrides template pending local binding");
    rightClickControl(e);
    CHECK(ownedE && ownedE->isPopupVisible() && menuHasItem(ownedE.get(), "OuterEmbedded"),
          "T16 right click opens outer embedded menu");
    if (ownedE) ownedE->close();
    (void)log;
}

void testComponentIdCollisionAndBoundaries() {
    const char* json = R"({
      "components": {
        "CollisionCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":240,"h":140},
            "children":[
              {"type":"button","id":"openBtn","caption":"Open","rect":{"x":20,"y":20,"w":120,"h":36},"context-menu-id":"clash"},
              {"type":"tree-view","id":"tv","rect":{"x":20,"y":70,"w":160,"h":60},
               "items":[{"id":"clash","label":"Node"}]}
            ]
          }
        },
        "LocalClashCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":240,"h":140},
            "children":[
              {"type":"button","id":"openBtn","caption":"Open","rect":{"x":20,"y":20,"w":120,"h":36},"context-menu-id":"clash"},
              {"type":"context-menu","id":"clash","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"LocalClash"}]}
            ]
          }
        },
        "InnerComp": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":200,"h":100},
            "children":[
              {"type":"button","id":"innerBtn","caption":"Inner","rect":{"x":10,"y":10,"w":100,"h":30},"context-menu-id":"outerCm"}
            ]
          }
        },
        "OuterComp": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":260,"h":160},
            "children":[
              {"type":"context-menu","id":"outerCm","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"OuterCmItem"}]},
              {"type":"InnerComp","id":"inner","rect":{"x":20,"y":20,"w":200,"h":100}}
            ]
          }
        },
        "PlainCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":200,"h":100},
            "children":[{"type":"label","id":"lbl","rect":{"x":10,"y":10,"w":120,"h":24},"caption":"Plain"}]
          }
        },
        "LocalOnlyCard": {
          "template": {
            "type":"panel","id":"root","rect":{"x":0,"y":0,"w":200,"h":100},
            "children":[
              {"type":"button","id":"openBtn","caption":"Open","rect":{"x":10,"y":10,"w":100,"h":30},"context-menu-id":"hiddenLocalCm"},
              {"type":"context-menu","id":"hiddenLocalCm","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"HiddenLocal"}]}
            ]
          }
        }
      },
      "controls":[
        {"type":"CollisionCard","id":"col1","rect":{"x":20,"y":20,"w":240,"h":140}},
        {"type":"LocalClashCard","id":"lc1","rect":{"x":300,"y":20,"w":240,"h":140}},
        {"type":"OuterComp","id":"outer1","rect":{"x":20,"y":180,"w":260,"h":160}},
        {"type":"PlainCard","id":"pc1","rect":{"x":320,"y":180,"w":200,"h":100},"context-menu-id":"clash"},
        {"type":"LocalOnlyCard","id":"lcInst","rect":{"x":540,"y":20,"w":200,"h":100},"context-menu-id":"hiddenLocalCm"},
        {"type":"context-menu","id":"clash","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"GlobalClash"}]}
      ]
    })";
    bool ok = false;
    string log = captureStdout([&]() { ok = loadLayout(json); });
    CHECK(ok, "T15 load component collision/boundary layout");
    auto* colBtn = rawImpl(findCtl("col1__openBtn"));
    auto* globalMenu = rawMenu(findCtl("clash"));
    CHECK(colBtn && globalMenu && colBtn->getContextMenu().get() == globalMenu,
          "T15(a) TreeView item id clash does not rewrite global menu ref");
    rightClickControl(colBtn);
    CHECK(globalMenu && globalMenu->isPopupVisible() && menuHasItem(globalMenu, "GlobalClash"),
          "T15(a) global menu opens");
    closeMenu(globalMenu);

    auto* lcBtn = rawImpl(findCtl("lc1__openBtn"));
    auto* localClash = rawMenu(findCtl("lc1__clash"));
    CHECK(lcBtn && localClash && lcBtn->getContextMenu().get() == localClash,
          "T15(b) local ContextMenu same-name collision local-first");
    rightClickControl(lcBtn);
    CHECK(localClash && localClash->isPopupVisible() && menuHasItem(localClash, "LocalClash"),
          "T15(b) local menu opens");
    closeMenu(localClash);

    auto* pc = rawImpl(findCtl("pc1"));
    CHECK(pc && pc->getContextMenu().get() == globalMenu, "T15(c) component instance node binds global menu");
    rightClickControl(pc);
    CHECK(globalMenu && globalMenu->isPopupVisible(), "T15(c) instance node menu opens");
    closeMenu(globalMenu);

    auto* lcRoot = rawImpl(findCtl("lcInst"));
    auto* lcInner = rawImpl(findCtl("lcInst__openBtn"));
    auto* lcInnerMenu = rawMenu(findCtl("lcInst__hiddenLocalCm"));
    CHECK(lcRoot && lcRoot->getContextMenu() == nullptr,
          "T15(c) instance node local template menu id not auto-resolved");
    CHECK(lcInner && lcInnerMenu && lcInner->getContextMenu().get() == lcInnerMenu,
          "T15(c) inner target still binds its local menu");
    CHECK(countSubstr(log, "context-menu-id \"hiddenLocalCm\"") >= 1,
          "T15(c) instance node local-id warning present");

    auto* nestedBtn = rawImpl(findCtl("outer1__inner__innerBtn"));
    CHECK(nestedBtn && nestedBtn->getContextMenu() == nullptr,
          "T15(d) nested component target cannot reference outer local menu");
    CHECK(countSubstr(log, "context-menu-id \"outerCm\"") >= 1,
          "T15(d) cross-template outer local id warning present");
}

void testReloadLifetime() {
    CHECK(loadLayout(kOrderTargetFirst), "T11 initial load");
    auto* t = rawImpl(findCtl("t1"));
    CHECK(t && t->getContextMenu() != nullptr, "T11 initial bound");
    auto keeper = t ? t->getContextMenu() : shared_ptr<ContextMenu>();
    weak_ptr<ContextMenu> weakOld = keeper;
    CHECK(keeper && keeper->isBindingValid(), "T11 old menu binding valid before reload");
    CHECK(loadLayout(kOrderMenuFirst), "T11 reload layout");
    CHECK(keeper && !keeper->isBindingValid(), "T11 old menu invalidated on reload");
    keeper.reset();
    CHECK(weakOld.expired(), "T11 old menu released after reload");
    auto* tNew = rawImpl(findCtl("t1"));
    auto* mNew = rawMenu(findCtl("m1"));
    CHECK(tNew && mNew && tNew->getContextMenu().get() == mNew, "T11 new layout rebound");
    rightClickControl(tNew);
    CHECK(mNew && mNew->isPopupVisible(), "T11 new menu opens");
    closeMenu(mNew);
}

void testSetPtrOverrideAndClear() {
    const char* json = R"({"controls":[
      {"type":"button","id":"t12","caption":"T12","rect":{"x":40,"y":40,"w":100,"h":36},"context-menu-id":"m12"},
      {"type":"context-menu","id":"m12","rect":{"x":0,"y":0,"w":10,"h":10},"items":[{"caption":"IDMenu"}]},
      {"type":"button","id":"t12b","caption":"T12b","rect":{"x":200,"y":40,"w":100,"h":36},"context-menu-id":"m12"},
      {"type":"button","id":"t12c","caption":"T12c","rect":{"x":360,"y":40,"w":100,"h":36},"context-menu-id":"m12"}
    ]})";
    CHECK(loadLayout(json), "T12 load layout");
    auto* t = rawImpl(findCtl("t12"));
    auto* tb = rawImpl(findCtl("t12b"));
    auto* tc = rawImpl(findCtl("t12c"));
    auto* idMenu = rawMenu(findCtl("m12"));
    CHECK(t && tb && tc && idMenu, "T12 controls found");
    // 非 ContextMenu 指针 SetPtr 不改变绑定
    CHECK(UICornerstone_SetPtr(g_uiInstance, findCtl("t12"), "context-menu", findCtl("t12b")) == 0,
          "T12 SetPtr non-menu returns 0");
    CHECK(t && t->getContextMenu().get() == idMenu, "T12 invalid SetPtr leaves binding unchanged");
    // SetPtr(m2) 覆盖并清弱；销毁 m2 后不复活 ID 菜单
    UIControlHandle m2h = UICornerstone_CreateContextMenu(g_uiInstance, 0, 0, 10, 10, 1, 1);
    CHECK(m2h != nullptr && UICornerstone_ContextMenuAddItem(g_uiInstance, m2h, "M2Item", nullptr) == 1,
          "T12 create override menu");
    auto* m2 = rawMenu(m2h);
    CHECK(UICornerstone_SetPtr(g_uiInstance, findCtl("t12"), "context-menu", m2h) == 1,
          "T12 SetPtr(m2) succeeds");
    CHECK(t && m2 && t->getContextMenu().get() == m2, "T12 strong m2 overrides ID binding");
    UICornerstone_DestroyControl(g_uiInstance, m2h);
    CHECK(t && t->getContextMenu() == nullptr,
          "T12 destroy m2 does not revive old ID binding");
    // SetPtr(nullptr) 清空强/弱绑定
    CHECK(UICornerstone_SetPtr(g_uiInstance, findCtl("t12b"), "context-menu", nullptr) == 1,
          "T12 SetPtr(nullptr) succeeds");
    CHECK(tb && tb->getContextMenu() == nullptr, "T12 SetPtr(nullptr) clears weak ID binding");
    rightClickControl(tb);
    CHECK(tb && tb->getContextMenu() == nullptr, "T12 cleared target stays unbound");
    // 同布局另一目标仍保有弱绑定
    CHECK(tc && tc->getContextMenu().get() == idMenu, "T12 sibling target keeps ID binding");
}

} // namespace

class ContextMenuIdApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_context_menu_id");
        BENCH->setOnInitial([](shared_ptr<Bench>) {
            testOrderAndOpen();
            testMultiTargetAndDestroyTarget();
            testMissingAndNonMenu();
            testDuplicateMenuId();
            testCoexistAndMissingNoFallback();
            testInvalidField();
            testDestroyMenuUnbind();
            testSelfReference();
            testComponentLocalGlobal();
            testTemplateEmbeddedVsInstanceId();
            testOuterOverrideAndEmbeddedPending();
            testComponentIdCollisionAndBoundaries();
            testReloadLifetime();
            testSetPtrOverrideAndClear();
            printf("== CR20261211005 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
        });
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(40, 40, 44));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
    }
    void onQuit() override {}
};

int main(int argc, char* argv[]) {
    int rc = TestRunMain<ContextMenuIdApp>(argc, argv);
    return rc != 0 ? rc : (g_fail == 0 ? 0 : 1);
}
