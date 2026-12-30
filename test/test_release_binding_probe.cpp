// CR20261128001/CR20261216001：Release Binding 头 + 控件缩放封装/缺符号安全探针。
// 必须使用 release/binding/include（CMake 目标额外 include 路径优先）。
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>

#include "Control.h"
#include "UICornerstone.h"
#include "PropertyNames.h"
#include "../binding/src/DynamicApi.h"

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("PASS: %s\n", msg); } \
         else { ++g_fail; printf("FAIL: %s\n", msg); } } while (0)

int g_failGetCalls = 0;
int g_setCalls = 0;
int fakeGetFail(UIInstance, UIControlHandle, float*, float*) { ++g_failGetCalls; return 0; }
int fakeSetCount(UIInstance, UIControlHandle, float, float) { ++g_setCalls; return 1; }

static void pushMouseClick(UIInstance inst, float x, float y) {
    UIEvent down; std::memset(&down, 0, sizeof(down));
    down.type = UI_EVENT_MOUSE_DOWN;
    *reinterpret_cast<float*>(down.data) = x;
    *reinterpret_cast<float*>(down.data + 4) = y;
    *reinterpret_cast<int*>(down.data + 8) = 1;
    UICornerstone::Dyn::API().fnPushUIEvent(inst, &down);
}
static void pushMouseUp(UIInstance inst, float x, float y) {
    UIEvent up; std::memset(&up, 0, sizeof(up));
    up.type = UI_EVENT_MOUSE_UP;
    *reinterpret_cast<float*>(up.data) = x;
    *reinterpret_cast<float*>(up.data + 4) = y;
    *reinterpret_cast<int*>(up.data + 8) = 1;
    UICornerstone::Dyn::API().fnPushUIEvent(inst, &up);
}
static void pushMouseMove(UIInstance inst, float x, float y) {
    UIEvent mv; std::memset(&mv, 0, sizeof(mv));
    mv.type = UI_EVENT_MOUSE_MOVE;
    *reinterpret_cast<float*>(mv.data) = x;
    *reinterpret_cast<float*>(mv.data + 4) = y;
    UICornerstone::Dyn::API().fnPushUIEvent(inst, &mv);
}
static void pushTextInput(UIInstance inst, const char* text) {
    UIEvent ev; std::memset(&ev, 0, sizeof(ev));
    ev.type = UI_EVENT_TEXT_INPUT;
    std::strncpy(reinterpret_cast<char*>(ev.data), text, UI_TEXT_MAX);
    UICornerstone::Dyn::API().fnPushUIEvent(inst, &ev);
}

static const char* kLayout = R"JSON({
  "components": {
    "Card": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 100, "h": 50 },
        "colors": { "background": { "normal": "#203040FF" } },
        "border-visible": false,
        "children": [
          { "type": "label", "id": "t", "rect": { "x": 10, "y": 10, "w": 40, "h": 20 },
            "caption": "T", "font": { "size": 10 } }
        ]
      }
    }
  },
  "controls": [
    { "type": "Card", "id": "card", "rect": { "x": 20, "y": 20, "w": 200, "h": 100 } }
  ]
})JSON";

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    (void)argc; (void)argv;
    // Release PropertyNames 兼容探针（保持既有编译检查）
    static const char* const kProbe[] = {
        PropertyNames::kLabelWrap,
        PropertyNames::kLabelWrapMaxLines,
        PropertyNames::kThemeCatTooltip,
        PropertyNames::kTooltipThemeClass,
        PropertyNames::kTabIndent,
        PropertyNames::kTabWidth,
    };
    CHECK(kProbe[0] && kProbe[1] && kProbe[2] && kProbe[3] && kProbe[4] && kProbe[5],
          "release binding PropertyNames constants compile (incl. tab-indent/tab-width)");

    // CR20261226001：EditHistoryState 存储契约（默认构造/不可拷贝/noexcept 移动）
    static_assert(!std::is_copy_constructible<UICornerstone::EditHistoryState>::value,
                  "EditHistoryState must not be copy-constructible");
    static_assert(!std::is_copy_assignable<UICornerstone::EditHistoryState>::value,
                  "EditHistoryState must not be copy-assignable");
    static_assert(std::is_nothrow_move_constructible<UICornerstone::EditHistoryState>::value,
                  "EditHistoryState move ctor must be noexcept");
    static_assert(std::is_nothrow_move_assignable<UICornerstone::EditHistoryState>::value,
                  "EditHistoryState move assign must be noexcept");
    {
        UICornerstone::EditHistoryState empty;
        CHECK(!empty.IsValid() && empty.Handle() == nullptr,
              "release binding EditHistoryState default ctor invalid");
        empty.Reset();
        empty.Reset();
        CHECK(!empty.IsValid(), "release binding EditHistoryState Reset idempotent");
    }

    auto ui = UICornerstone::UICornerstone::Create(
        UICornerstone::UICornerstone::Config{}
            .WithBackend("sdl3")
            .WithWindow("release binding scale probe", 640, 480)
            .WithWindowFlags(UIWindowFlags::Hidden));
    CHECK(ui != nullptr, "release binding creates hosted instance");
    if (!ui) {
        printf("== release binding scale probe: pass=%d fail=%d ==\n", g_pass, g_fail);
        return g_fail ? 1 : 0;
    }
    CHECK(ui->LoadLayout(kLayout), "release binding LoadLayout");
    Control card = ui->FindControl("card");
    Control label = ui->FindControl("card__t");
    CHECK(card.IsValid() && label.IsValid(), "release binding FindControl handles");

    // CR20261220001：Control::SetPtr 返回 bool 透传 C ABI SetPtr 结果
    Control menu = ui->CreateContextMenu(0.0f, 0.0f, 10.0f, 10.0f);
    CHECK(menu.IsValid(), "release binding CreateContextMenu for SetPtr probe");
    CHECK(label.SetPtr(PropertyNames::kPropContextMenu, menu.Handle()),
          "release binding SetPtr valid context-menu returns true");
    CHECK(label.SetPtr(PropertyNames::kPropContextMenu, nullptr),
          "release binding SetPtr(nullptr) clears binding returns true");
    label.SetPtr(PropertyNames::kPropContextMenu, nullptr);   // 忽略返回值既有调用保持源码兼容
    CHECK(!label.SetPtr(PropertyNames::kPropContextMenu, card.Handle()),
          "release binding SetPtr non-ContextMenu returns false");
    CHECK(!label.SetPtr("unknown-prop-cr20261220001", nullptr),
          "release binding SetPtr unknown prop returns false");
    Control invalidSetPtr;
    CHECK(!invalidSetPtr.SetPtr(PropertyNames::kPropContextMenu, menu.Handle()),
          "release binding SetPtr invalid Control returns false");

    // Release 头声明 + 正常读写（组件根本地 t，不含 R/D 派生）
    CHECK(std::fabs(card.GetScaleX() - 1.0f) < 0.001f &&
          std::fabs(card.GetScaleY() - 1.0f) < 0.001f,
          "release binding GetScaleX/Y returns local t=1");
    card.SetScale(1.5f, 2.0f);
    CHECK(std::fabs(card.GetScaleX() - 1.5f) < 0.001f &&
          std::fabs(card.GetScaleY() - 2.0f) < 0.001f,
          "release binding SetScale writes both axes");
    UIRect r = card.GetRect();
    CHECK(std::fabs(r.w - 200.0f) < 0.01f && std::fabs(r.h - 100.0f) < 0.01f,
          "release binding SetScale keeps external R rect");
    card.SetScaleX(2.5f);
    CHECK(std::fabs(card.GetScaleX() - 2.5f) < 0.001f &&
          std::fabs(card.GetScaleY() - 2.0f) < 0.001f,
          "release binding SetScaleX preserves Y axis");
    card.SetScaleY(0.5f);
    CHECK(std::fabs(card.GetScaleX() - 2.5f) < 0.001f &&
          std::fabs(card.GetScaleY() - 0.5f) < 0.001f,
          "release binding SetScaleY preserves X axis");
    card.SetScale(0.0f, 3.0f);   // C ABI atomic reject
    CHECK(std::fabs(card.GetScaleX() - 2.5f) < 0.001f &&
          std::fabs(card.GetScaleY() - 0.5f) < 0.001f,
          "release binding invalid SetScale atomic keeps both axes");

    // 无效/默认 Control：不崩溃、Get 返回 0
    Control invalid;
    invalid.SetScale(2.0f, 2.0f);
    invalid.SetScaleX(2.0f);
    invalid.SetScaleY(2.0f);
    CHECK(invalid.GetScaleX() == 0.0f && invalid.GetScaleY() == 0.0f,
          "release binding invalid Control no-op/Get=0");

    // Get 失败时 SetScaleX/Y 不调用 Set、不部分写入、不重置另一轴为 1
    auto& api = UICornerstone::Dyn::API();
    auto savedSet = api.fnSetControlScale;
    auto savedGet = api.fnGetControlScale;
    CHECK(savedSet && savedGet, "DynamicApi resolves Set/GetControlScale symbols");
    g_failGetCalls = 0; g_setCalls = 0;
    api.fnGetControlScale = fakeGetFail;
    api.fnSetControlScale = fakeSetCount;
    card.SetScaleX(3.0f);
    card.SetScaleY(3.0f);
    api.fnGetControlScale = savedGet;
    api.fnSetControlScale = savedSet;
    float gx = 0, gy = 0;
    bool got = savedGet && savedGet(ui->Handle(), card.Handle(), &gx, &gy);
    CHECK(g_failGetCalls >= 2 && g_setCalls == 0 && got &&
          std::fabs(gx - 2.5f) < 0.001f && std::fabs(gy - 0.5f) < 0.001f,
          "release binding Get failure prevents partial write / axis reset");

    // CR20261220001：旧 DLL 缺 SetPtr 符号 → 返回 false 不崩溃
    auto savedSetPtr = api.fnSetPtr;
    api.fnSetPtr = nullptr;
    CHECK(!card.SetPtr(PropertyNames::kPropContextMenu, nullptr),
          "release binding SetPtr old DLL missing symbol returns false");
    api.fnSetPtr = savedSetPtr;
    CHECK(card.SetPtr(PropertyNames::kPropContextMenu, nullptr),
          "release binding SetPtr restored valid clear returns true");

    // CR20261223001：TabControl 尾部槽 Binding 封装 + 旧 DLL 缺符号安全
    Control tab = ui->CreateTabControl(20.0f, 140.0f, 300.0f, 100.0f);
    Control tabSlot = ui->CreateButton("x", 0.0f, 0.0f, 18.0f, 18.0f);
    CHECK(tab.IsValid() && tabSlot.IsValid(), "release binding CreateTabControl/Button for trailing slot");
    CHECK(ui->TabAddPage(tab, "A") == 0, "release binding TabAddPage 0");
    CHECK(ui->TabSetTabTrailingControl(tab, 0, tabSlot),
          "release binding TabSetTabTrailingControl valid returns true");
    CHECK(ui->TabSetTabTrailingInteractive(tab, 0, true),
          "release binding TabSetTabTrailingInteractive attached returns true");
    CHECK(!ui->TabSetTabTrailingInteractive(tab, 1, true),
          "release binding TabSetTabTrailingInteractive missing slot returns false");
    auto savedTrailingCtl = api.fnTabSetTabTrailingControl;
    auto savedTrailingInt = api.fnTabSetTabTrailingInteractive;
    CHECK(savedTrailingCtl && savedTrailingInt, "DynamicApi resolves TabSetTabTrailing symbols");
    api.fnTabSetTabTrailingControl = nullptr;
    api.fnTabSetTabTrailingInteractive = nullptr;
    CHECK(!ui->TabSetTabTrailingControl(tab, 0, tabSlot) &&
          !ui->TabSetTabTrailingInteractive(tab, 0, true),
          "release binding old DLL missing trailing symbols safe false");
    api.fnTabSetTabTrailingControl = savedTrailingCtl;
    api.fnTabSetTabTrailingInteractive = savedTrailingInt;
    CHECK(ui->TabSetTabTrailingControl(tab, 0, tabSlot),
          "release binding restored trailing symbols return true");

    // CR20261224001：CodeEditor Binding 封装 + 旧 DLL 缺符号安全
    Control ce = ui->CreateCodeEditor(20.0f, 260.0f, 260.0f, 100.0f);
    CHECK(ce.IsValid() && ce.GetType() == "code-editor", "release binding CreateCodeEditor/GetType");
    CHECK(ui->CodeEditorLoadStyleDefs(ce, R"({"version":1,"styles":{"keyword":{"foreground":"#569CD6"}}})"),
          "release binding CodeEditorLoadStyleDefs valid");
    CHECK(!ui->CodeEditorLoadStyleDefs(ce, "{bad"), "release binding CodeEditorLoadStyleDefs invalid false");
    CodeEditorStyleSpan span;
    span.start = 0; span.end = 3; span.styleName = "keyword";
    span.foreground = {255, 255, 255, 255};
    std::vector<CodeEditorStyleSpan> spans{span};
    CHECK(ui->CodeEditorSetStyleSpans(ce, spans), "release binding CodeEditorSetStyleSpans valid");
    CodeEditorStyleSpan badSpan;
    badSpan.start = 0; badSpan.end = 2; badSpan.styleName = "missing";
    CHECK(!ui->CodeEditorSetStyleSpans(ce, std::vector<CodeEditorStyleSpan>{badSpan}),
          "release binding CodeEditorSetStyleSpans unknown style false");
    CHECK(ui->CodeEditorSetStyleSpans(ce, std::vector<CodeEditorStyleSpan>{}),
          "release binding CodeEditorSetStyleSpans empty clears");
    auto savedCreateCe = api.fnCreateCodeEditor;
    auto savedLoadDefs = api.fnCodeEditorLoadStyleDefs;
    auto savedSetSpans = api.fnCodeEditorSetStyleSpans;
    CHECK(savedCreateCe && savedLoadDefs && savedSetSpans,
          "DynamicApi resolves CodeEditor symbols");
    api.fnCreateCodeEditor = nullptr;
    api.fnCodeEditorLoadStyleDefs = nullptr;
    api.fnCodeEditorSetStyleSpans = nullptr;
    Control ceMissing = ui->CreateCodeEditor(0.0f, 0.0f, 10.0f, 10.0f);
    CHECK(!ceMissing.IsValid() && !ui->CodeEditorLoadStyleDefs(ce, "{}") &&
          !ui->CodeEditorSetStyleSpans(ce, spans),
          "release binding old DLL missing CodeEditor symbols safe false/invalid");
    api.fnCreateCodeEditor = savedCreateCe;
    api.fnCodeEditorLoadStyleDefs = savedLoadDefs;
    api.fnCodeEditorSetStyleSpans = savedSetSpans;
    CHECK(ui->CodeEditorLoadStyleDefs(ce, R"({"version":1,"styles":{}})") && ce.IsValid(),
          "release binding restored CodeEditor symbols work");

    // CR20261224002：SetString(kTextContent) 不覆盖显式文字色，主题重应用不回放文本
    ce.SetColor(PropertyNames::kText, UIColor{255, 0, 0, 255});
    ce.SetString(PropertyNames::kTextContent, "binding content");
    CHECK(ui->ApplyTheme(R"({"styles":[{"selector":"code-editor","declarations":{"text-color":"#0000FF"}}]})"),
          "release binding CR20261224002 ApplyTheme");
    UIColor ceText = ce.GetColor(PropertyNames::kText);
    CHECK(ceText.r == 255 && ceText.g == 0 && ceText.b == 0,
          "release binding SetString(text) does not overwrite explicit text color");
    CHECK(ce.GetString(PropertyNames::kTextContent) == "binding content",
          "release binding content survives ApplyTheme");
    CHECK(ui->RefreshResponsiveTheme(1200.0f, 800.0f), "release binding CR20261224002 RefreshResponsiveTheme");
    ceText = ce.GetColor(PropertyNames::kText);
    CHECK(ceText.r == 255 && ceText.g == 0 && ceText.b == 0 &&
          ce.GetString(PropertyNames::kTextContent) == "binding content",
          "release binding explicit text color/content survive RefreshResponsiveTheme");

    // CR20261225001：当前构建/交付 DLL 上 CodeEditor 选区/光标 Binding 封装成功路径
    ce.SetString(PropertyNames::kTextContent, "0123456789");
    ui->EditBoxClearSelection(ce);
    CHECK(!ui->EditBoxHasSelection(ce) && ui->EditBoxGetCursorPosition(ce) == 10,
          "release binding CodeEditor clearSelection keeps cursor at end/no selection");
    ui->EditBoxSetSelection(ce, 2, 6);
    CHECK(ui->EditBoxHasSelection(ce) && ui->EditBoxGetCursorPosition(ce) == 6,
          "release binding CodeEditor setSelection updates selection/cursor");
    ui->EditBoxSelectAll(ce);
    CHECK(ui->EditBoxHasSelection(ce) && ui->EditBoxGetCursorPosition(ce) == 10,
          "release binding CodeEditor selectAll selects all/cursor end");
    ui->EditBoxClearSelection(ce);
    CHECK(!ui->EditBoxHasSelection(ce) && ui->EditBoxGetCursorPosition(ce) == 10,
          "release binding CodeEditor clearSelection clears selection/keeps cursor");

    // CR20261226002：release 头可读 tab-indent/tab-width，通用 Set/Get 往返
    {
        Control ta = ui->CreateTextArea(300.0f, 200.0f, 160.0f, 80.0f);
        CHECK(ta.IsValid() && ta.GetType() == "text-area", "release binding CreateTextArea");
        ta.SetBool(PropertyNames::kTabIndent, true);
        ta.SetInt(PropertyNames::kTabWidth, 2);
        CHECK(ta.GetBool(PropertyNames::kTabIndent) && ta.GetInt(PropertyNames::kTabWidth) == 2,
              "release binding TextArea tab-indent/tab-width roundtrip");
        ta.SetInt(PropertyNames::kTabWidth, 17);
        CHECK(ta.GetInt(PropertyNames::kTabWidth) == 2,
              "release binding TextArea invalid tab-width rejected keeps old");
        ce.SetInt(PropertyNames::kTabWidth, 6);
        CHECK(ce.GetInt(PropertyNames::kTabWidth) == 6 && ce.GetBool(PropertyNames::kTabIndent),
              "release binding CodeEditor default tab-indent=true + tab-width roundtrip");
    }

    // CR20261227001：release DLL Binding 层宽字符等宽显示列真实按键冒烟
    {
        const std::string zhong = "\xE4\xB8\xAD";
        const std::string wen = "\xE6\x96\x87";
        Control ta = ui->CreateTextArea(20.0f, 360.0f, 200.0f, 80.0f);
        Control ceWide = ui->CreateCodeEditor(240.0f, 360.0f, 200.0f, 80.0f);
        CHECK(ta.IsValid() && ceWide.IsValid(), "release binding CR20261227001 create TextArea/CodeEditor");
        auto pump = [&]() {
            ui->ProcessEvents();
            ui->Update(1.0 / 60.0);
            ui->Clear();
            ui->Render();
            ui->Present();
        };
        auto pushKeyTab = [&]() {
            UIEvent down; std::memset(&down, 0, sizeof(down));
            down.type = UI_EVENT_KEY_DOWN;
            UI_EVENT_KEY_CODE(&down) = 9;
            UI_EVENT_KEY_MOD(&down) = 0;
            api.fnPushUIEvent(ui->Handle(), &down);
            pump();
            UIEvent up = down;
            up.type = UI_EVENT_KEY_UP;
            api.fnPushUIEvent(ui->Handle(), &up);
            pump();
        };
        auto runBindingWide = [&](Control& ctl, float clickX, float clickY, const char* name) {
            const std::string prefix = std::string("release binding ") + name + " ";
            ctl.SetBool(PropertyNames::kTabIndent, true);
            ctl.SetInt(PropertyNames::kTabWidth, 4);
            pushMouseClick(ui->Handle(), clickX, clickY);
            pump();
            pushMouseUp(ui->Handle(), clickX, clickY);
            pump();
            ctl.SetString(PropertyNames::kTextContent, zhong);
            ui->EditBoxSetSelection(ctl, 3, 3);
            pushKeyTab();
            CHECK(ctl.GetString(PropertyNames::kTextContent) == zhong + "  " &&
                  ui->EditBoxGetCursorPosition(ctl) == 5,
                  (prefix + "中 Tab -> 2 spaces/cursor 5").c_str());
            CHECK(ui->EditBoxUndo(ctl) && ctl.GetString(PropertyNames::kTextContent) == zhong,
                  (prefix + "中 Tab undo").c_str());
            ctl.SetString(PropertyNames::kTextContent, zhong + wen);
            ui->EditBoxSetSelection(ctl, 6, 6);
            pushKeyTab();
            CHECK(ctl.GetString(PropertyNames::kTextContent) == zhong + wen + "    " &&
                  ui->EditBoxGetCursorPosition(ctl) == 10,
                  (prefix + "中文 Tab -> 4 spaces/cursor 10").c_str());
            ctl.SetString(PropertyNames::kTextContent, zhong + "x");
            ui->EditBoxSetSelection(ctl, 3, 4);
            pushKeyTab();
            CHECK(ctl.GetString(PropertyNames::kTextContent) == zhong + "  " &&
                  ui->EditBoxGetCursorPosition(ctl) == 5,
                  (prefix + "中x selection Tab -> 2 spaces/cursor 5").c_str());
        };
        runBindingWide(ta, 60.0f, 380.0f, "TextArea");
        runBindingWide(ceWide, 280.0f, 380.0f, "CodeEditor");
    }

    // T10 multi-viewport Binding：owner 先缓存 owner 实例状态，再查询子视口焦点，验证不复用异实例旧状态
    {
        auto vp = ui->CreateViewport(0.0f, 0.0f, 300.0f, 200.0f);
        CHECK(vp != nullptr, "release binding CreateViewport for T10");
        Control vpEb = vp->CreateEditBox(10.0f, 10.0f, 160.0f, 26.0f);
        CHECK(vpEb.IsValid() && vpEb.GetType() == "edit-box", "release binding child viewport CreateEditBox");
        vpEb.SetString(PropertyNames::kTextContent, "");
        auto pumpVp = [&]() {
            vp->ProcessEvents();
            vp->Update(1.0 / 60.0);
            vp->Clear();
            vp->Render();
            vp->Present();
        };
        pumpVp();
        pumpVp();
        pushMouseClick(vp->Handle(), 30.0f, 20.0f);
        pumpVp();
        pushMouseUp(vp->Handle(), 30.0f, 20.0f);
        pumpVp();
        pushTextInput(vp->Handle(), "v");
        pumpVp();
        CHECK(vpEb.GetString(PropertyNames::kTextContent) == "v",
              "T10 child viewport EditBox receives typing");
        // 先让 owner wrapper 的 liveControls 缓存 child handle（owner instance）
        Control staleOwner = ui->FromHandle(vpEb.Handle());
        CHECK(staleOwner.IsValid(), "T10 owner FromHandle caches child handle");
        UICornerstone::FocusedEditInfo childInfo = ui->GetFocusedEditInfo();
        CHECK(childInfo.IsEditControl() && childInfo.control.Handle() == vpEb.Handle() &&
              childInfo.editable && childInfo.canUndo,
              "T10 GetFocusedEditInfo returns child viewport control");
        CHECK(childInfo.control.GetType() == "edit-box" &&
              childInfo.control.GetString(PropertyNames::kTextContent) == "v",
              "T10 returned Control bound to actual child instance (cache replaced)");
        CHECK(ui->EditBoxUndo(childInfo.control) && childInfo.control.GetString(PropertyNames::kTextContent).empty(),
              "T10 owner wrapper EditBoxUndo operates on child viewport control");
        CHECK(ui->EditBoxRedo(childInfo.control) && childInfo.control.GetString(PropertyNames::kTextContent) == "v",
              "T10 owner wrapper EditBoxRedo operates on child viewport control");
        CHECK(vp->EditBoxUndo(vpEb) && vpEb.GetString(PropertyNames::kTextContent).empty(),
              "T10 child viewport wrapper EditBoxUndo works");
        CHECK(vp->EditBoxRedo(vpEb) && vpEb.GetString(PropertyNames::kTextContent) == "v",
              "T10 child viewport wrapper EditBoxRedo works");

        // CR20261229001 T10 同 Impl 跨实例回调槽隔离：owner 状态 Destroy 不得误清 (childInst,handle) 槽
        auto slotTok = std::make_shared<int>(0);
        childInfo.control.SetCallback(PropertyNames::kEventClick, [slotTok](const Event&) {});
        CHECK(slotTok.use_count() >= 2, "CR29001 T10 child callback slot registered");
        Control ownerW = ui->FromHandle(childInfo.control.Handle());
        CHECK(ownerW.IsValid() && ownerW.Handle() == childInfo.control.Handle(),
              "CR29001 T10 owner FromHandle creates owner-instance state");
        ownerW.Destroy();
        CHECK(childInfo.control.IsValid() &&
              childInfo.control.GetString(PropertyNames::kTextContent) == "v",
              "CR29001 T10 owner Destroy keeps child state valid");
        CHECK(slotTok.use_count() >= 2, "CR29001 T10 owner Destroy does not clear child slot");
        CHECK(ui->EditBoxUndo(childInfo.control) &&
              ui->EditBoxRedo(childInfo.control) &&
              childInfo.control.GetString(PropertyNames::kTextContent) == "v",
              "CR29001 T10 child state remains functional after owner Destroy");

        // 场景 B：child 包装释放（weak 过期）后 owner 包装 Destroy，child 槽仍保留
        childInfo = ui->GetFocusedEditInfo();
        CHECK(childInfo.IsEditControl() && childInfo.control.Handle() == vpEb.Handle(),
              "CR29001 T10 re-query focused child state");
        Control ownerW2 = ui->FromHandle(childInfo.control.Handle());
        CHECK(ownerW2.IsValid(), "CR29001 T10 second owner state created");
        childInfo.control = Control();   // 释放 owner Impl 中 child 状态最后强引用
        ownerW2.Destroy();
        CHECK(slotTok.use_count() >= 2,
              "CR29001 T10 weak-expired child slot survives owner Destroy");
        auto fresh = ui->GetFocusedEditInfo();
        CHECK(fresh.IsEditControl() && fresh.control.IsValid() &&
              fresh.control.GetString(PropertyNames::kTextContent) == "v",
              "CR29001 T10 re-created child state remains valid with slot");
        CHECK(slotTok.use_count() >= 2, "CR29001 T10 re-created child slot still held");
        fresh.control.Destroy();
        CHECK(slotTok.use_count() == 1, "CR29001 T10 child Destroy releases (childInst,handle) slot");
    }

    // CR20261226001：EditBox Undo/Redo/快照/焦点 Binding 封装 + 缺符号安全
    {
        Control eb = ui->CreateEditBox(300.0f, 120.0f, 180.0f, 28.0f);
        CHECK(eb.IsValid() && eb.GetType() == "edit-box", "release binding CreateEditBox");
        eb.SetString(PropertyNames::kTextContent, "");
        CHECK(!ui->EditBoxCanUndo(eb) && !ui->EditBoxCanRedo(eb),
              "release binding fresh EditBox CanUndo/CanRedo false");
        auto pump = [&]() {
            ui->ProcessEvents();
            ui->Update(1.0 / 60.0);
            ui->Clear();
            ui->Render();
            ui->Present();
        };
        pump();
        pump();
        pushMouseClick(ui->Handle(), 320.0f, 130.0f);
        pump();
        pushMouseUp(ui->Handle(), 320.0f, 130.0f);
        pump();
        pushTextInput(ui->Handle(), "a");
        pump();
        pushTextInput(ui->Handle(), "b");
        pump();
        CHECK(eb.GetString(PropertyNames::kTextContent) == "ab",
              "release binding EditBox input via queued events");
        CHECK(ui->EditBoxCanUndo(eb), "release binding EditBoxCanUndo true after input");
        CHECK(ui->EditBoxUndo(eb) && eb.GetString(PropertyNames::kTextContent).empty(),
              "release binding EditBoxUndo reverts merged typing");
        CHECK(ui->EditBoxCanRedo(eb), "release binding EditBoxCanRedo true after undo");
        CHECK(ui->EditBoxRedo(eb) && eb.GetString(PropertyNames::kTextContent) == "ab",
              "release binding EditBoxRedo reapplies typing");
        {
            UICornerstone::EditHistoryState st = ui->EditBoxSaveHistoryState(eb);
            CHECK(st.IsValid() && st.Handle() != nullptr, "release binding SaveHistoryState valid");
            UICornerstone::EditHistoryState moved(std::move(st));
            CHECK(!st.IsValid() && st.Handle() == nullptr && moved.IsValid(),
                  "release binding EditHistoryState move transfers handle");
            CHECK(ui->EditBoxClearUndoHistory(eb) && !ui->EditBoxCanUndo(eb),
                  "release binding ClearUndoHistory clears stack");
            CHECK(ui->EditBoxRestoreHistoryState(eb, moved) && ui->EditBoxCanUndo(eb),
                  "release binding RestoreHistoryState restores stack");
            moved.Reset();
            CHECK(!moved.IsValid() && !ui->EditBoxRestoreHistoryState(eb, moved),
                  "release binding Reset invalidates state / restore invalid false");
        }
        // 焦点查询：成功路径 + 只读 editable=0
        UIEditFocusInfo outInfo{};
        CHECK(api.fnGetFocusedEditInfo && api.fnGetFocusedEditInfo(ui->Handle(), &outInfo) == 1 &&
              outInfo.control == eb.Handle() && outInfo.instance == ui->Handle() &&
              outInfo.editable == 1 && outInfo.canUndo == 1 && outInfo.canRedo == 0,
              "release binding raw GetFocusedEditInfo returns focused EditBox state");
        UICornerstone::FocusedEditInfo fi = ui->GetFocusedEditInfo();
        CHECK(fi.IsEditControl() && fi.control.Handle() == eb.Handle() &&
              fi.control.GetType() == "edit-box" && fi.editable && fi.canUndo && !fi.canRedo,
              "release binding GetFocusedEditInfo maps control/editable/canUndo");
        eb.SetBool(PropertyNames::kReadOnly, true);
        fi = ui->GetFocusedEditInfo();
        CHECK(fi.IsEditControl() && fi.control.Handle() == eb.Handle() && !fi.editable,
              "release binding GetFocusedEditInfo readonly keeps control editable=false");
        CHECK(!ui->EditBoxCanUndo(eb) && !ui->EditBoxUndo(eb) && !ui->EditBoxRedo(eb),
              "release binding readonly EditBox refuses undo/redo");
        eb.SetBool(PropertyNames::kReadOnly, false);
        // 旧 DLL 缺新符号安全：全部返回 false/无效，不崩溃
        auto savedCanUndo = api.fnEditBoxCanUndo;
        auto savedCanRedo = api.fnEditBoxCanRedo;
        auto savedUndo = api.fnEditBoxUndo;
        auto savedRedo = api.fnEditBoxRedo;
        auto savedClear = api.fnEditBoxClearUndoHistory;
        auto savedSave = api.fnEditBoxSaveHistoryState;
        auto savedRestore = api.fnEditBoxRestoreHistoryState;
        auto savedDestroy = api.fnEditBoxDestroyHistoryState;
        auto savedFocusInfo = api.fnGetFocusedEditInfo;
        CHECK(savedCanUndo && savedCanRedo && savedUndo && savedRedo && savedClear &&
              savedSave && savedRestore && savedDestroy && savedFocusInfo,
              "DynamicApi resolves EditBox undo/redo/focus symbols");
        api.fnEditBoxCanUndo = nullptr;
        api.fnEditBoxCanRedo = nullptr;
        api.fnEditBoxUndo = nullptr;
        api.fnEditBoxRedo = nullptr;
        api.fnEditBoxClearUndoHistory = nullptr;
        api.fnEditBoxSaveHistoryState = nullptr;
        api.fnEditBoxRestoreHistoryState = nullptr;
        api.fnEditBoxDestroyHistoryState = nullptr;
        api.fnGetFocusedEditInfo = nullptr;
        bool safe = !ui->EditBoxCanUndo(eb) && !ui->EditBoxCanRedo(eb) &&
                    !ui->EditBoxUndo(eb) && !ui->EditBoxRedo(eb) &&
                    !ui->EditBoxClearUndoHistory(eb);
        UICornerstone::EditHistoryState missingSave = ui->EditBoxSaveHistoryState(eb);
        safe = safe && !missingSave.IsValid() && !ui->EditBoxRestoreHistoryState(eb, missingSave);
        UICornerstone::FocusedEditInfo missingFi = ui->GetFocusedEditInfo();
        safe = safe && !missingFi.IsEditControl() && !missingFi.editable && !missingFi.canUndo && !missingFi.canRedo;
        missingSave.Reset();   // fnEditBoxDestroyHistoryState==nullptr → 不调用、不崩溃
        CHECK(safe, "release binding old DLL missing EditBox undo symbols safe false/invalid");
        api.fnEditBoxCanUndo = savedCanUndo;
        api.fnEditBoxCanRedo = savedCanRedo;
        api.fnEditBoxUndo = savedUndo;
        api.fnEditBoxRedo = savedRedo;
        api.fnEditBoxClearUndoHistory = savedClear;
        api.fnEditBoxSaveHistoryState = savedSave;
        api.fnEditBoxRestoreHistoryState = savedRestore;
        api.fnEditBoxDestroyHistoryState = savedDestroy;
        api.fnGetFocusedEditInfo = savedFocusInfo;
        CHECK(ui->EditBoxCanUndo(eb) && ui->EditBoxUndo(eb) &&
              eb.GetString(PropertyNames::kTextContent).empty(),
              "release binding restored EditBox undo symbols work");
    }

    // 旧 DLL 缺符号场景：函数指针为空 → Set no-op / Get 返回 0
    api.fnSetControlScale = nullptr;
    api.fnGetControlScale = nullptr;
    card.SetScale(4.0f, 4.0f);
    card.SetScaleX(4.0f);
    card.SetScaleY(4.0f);
    CHECK(card.GetScaleX() == 0.0f && card.GetScaleY() == 0.0f,
          "release binding old DLL missing symbols safe no-op/Get=0");
    api.fnSetControlScale = savedSet;
    api.fnGetControlScale = savedGet;
    gx = gy = 0;
    got = savedGet && savedGet(ui->Handle(), card.Handle(), &gx, &gy);
    CHECK(got && std::fabs(gx - 2.5f) < 0.001f && std::fabs(gy - 0.5f) < 0.001f,
          "release binding missing-symbol calls leave values unchanged");

    // CR20261228001：组件包/映射表 Binding 封装与缺符号/NULL handle 安全
    {
        const char* pkg = R"({"format":"cornerstone.components","version":1,
            "meta":{"id":"probe.pkg","version":"1.0.0"},
            "components":{"Badge":{"template":{"type":"panel",
              "rect":{"x":0,"y":0,"w":80,"h":30},
              "children":[{"type":"label","id":"t","caption":"Probe",
                "rect":{"x":0,"y":0,"w":80,"h":30}}]}}}})";
        const char* map = R"({"format":"cornerstone.component-map","version":1,
            "bindings":[{"package":"probe.pkg","packageVersion":"1.0.0","map":{"Badge":"P_Badge"}}]})";
        auto r = ui->LoadComponentPackage(pkg);
        CHECK(r.ok && r.errorCode == UI_COMPONENT_OK && !r.idempotent &&
              r.package == "probe.pkg" && r.packageVersion == "1.0.0" &&
              r.contentHash.size() == 64 && r.bindings.size() == 1 &&
              r.bindings[0].targetName == "Badge" && r.bindings[0].isDefault,
              "release binding LoadComponentPackage success");
        auto r2 = ui->LoadComponentPackage(pkg);
        CHECK(r2.ok && r2.idempotent && r2.bindings.empty() && r2.diagnostics.empty(),
              "release binding LoadComponentPackage idempotent");
        auto m = ui->BindComponentMap(map);
        CHECK(m.ok && !m.idempotent && m.bindings.size() == 1 &&
              m.bindings[0].targetName == "P_Badge" && !m.bindings[0].isDefault,
              "release binding BindComponentMap alias");
        CHECK(ui->LoadLayout(R"({"controls":[{"type":"P_Badge","id":"pb","rect":{"x":0,"y":0,"w":80,"h":30}}]})") &&
              ui->FindControl("pb").IsValid() && ui->FindControl("pb__t").IsValid(),
              "release binding mapped package component expands");
        {
            const char* pp = "probe_pkg_tmp.ccomp.json";
            const char* mp = "probe_map_tmp.ccompmap.json";
            FILE* f1 = std::fopen(pp, "wb");
            if (f1) { std::fwrite(pkg, 1, std::strlen(pkg), f1); std::fclose(f1); }
            FILE* f2 = std::fopen(mp, "wb");
            if (f2) { std::fwrite(map, 1, std::strlen(map), f2); std::fclose(f2); }
            auto fp = ui->LoadComponentPackageFromFile(pp);
            auto fm = ui->BindComponentMapFromFile(mp);
            std::remove(pp);
            std::remove(mp);
            CHECK(fp.ok && fp.idempotent && fm.ok && fm.idempotent,
                  "release binding FromFile methods work (idempotent)");
        }
        auto bad = ui->LoadComponentPackage("{bad json");
        CHECK(!bad.ok && bad.errorCode == UI_COMPONENT_ERR_JSON_SYNTAX &&
              !bad.diagnostics.empty(),
              "release binding invalid package JSON diagnostics");

        auto& a = UICornerstone::Dyn::API();
        auto sLP = a.fnLoadComponentPackage;
        auto sLPF = a.fnLoadComponentPackageFromFile;
        auto sBM = a.fnBindComponentMap;
        auto sBMF = a.fnBindComponentMapFromFile;
        auto sFree = a.fnFreeComponentResult;
        auto sSt = a.fnComponentResult_GetStatus;
        auto sCo = a.fnComponentResult_GetErrorCode;
        auto sId = a.fnComponentResult_GetIdempotent;
        auto sGs = a.fnComponentResult_GetString;
        auto sBc = a.fnComponentResult_GetBindingCount;
        auto sBg = a.fnComponentResult_GetBinding;
        auto sDc = a.fnComponentResult_GetDiagnosticCount;
        auto sDg = a.fnComponentResult_GetDiagnostic;
        CHECK(sLP && sLPF && sBM && sBMF && sFree && sSt && sCo && sId && sGs &&
              sBc && sBg && sDc && sDg,
              "DynamicApi resolves component package symbols");
        a.fnLoadComponentPackage = nullptr;
        a.fnLoadComponentPackageFromFile = nullptr;
        a.fnBindComponentMap = nullptr;
        a.fnBindComponentMapFromFile = nullptr;
        a.fnFreeComponentResult = nullptr;
        a.fnComponentResult_GetStatus = nullptr;
        a.fnComponentResult_GetErrorCode = nullptr;
        a.fnComponentResult_GetIdempotent = nullptr;
        a.fnComponentResult_GetString = nullptr;
        a.fnComponentResult_GetBindingCount = nullptr;
        a.fnComponentResult_GetBinding = nullptr;
        a.fnComponentResult_GetDiagnosticCount = nullptr;
        a.fnComponentResult_GetDiagnostic = nullptr;
        auto miss1 = ui->LoadComponentPackage(pkg);
        auto miss2 = ui->BindComponentMap(map);
        auto miss3 = ui->LoadComponentPackageFromFile("missing_probe.json");
        auto miss4 = ui->BindComponentMapFromFile("missing_probe.json");
        CHECK(!miss1.ok && miss1.errorCode == UI_COMPONENT_ERR_UNSUPPORTED_API &&
              !miss2.ok && miss2.errorCode == UI_COMPONENT_ERR_UNSUPPORTED_API &&
              !miss3.ok && miss3.errorCode == UI_COMPONENT_ERR_UNSUPPORTED_API &&
              !miss4.ok && miss4.errorCode == UI_COMPONENT_ERR_UNSUPPORTED_API &&
              !miss1.diagnostics.empty() &&
              miss1.diagnostics[0].message.find("missing UICornerstone_LoadComponentPackage") !=
                  std::string::npos,
              "release binding old DLL missing package symbols safe unsupported + symbol name");
        a.fnLoadComponentPackage = sLP;
        a.fnLoadComponentPackageFromFile = sLPF;
        a.fnBindComponentMap = sBM;
        a.fnBindComponentMapFromFile = sBMF;
        a.fnFreeComponentResult = sFree;
        a.fnComponentResult_GetStatus = sSt;
        a.fnComponentResult_GetErrorCode = sCo;
        a.fnComponentResult_GetIdempotent = sId;
        a.fnComponentResult_GetString = sGs;
        a.fnComponentResult_GetBindingCount = sBc;
        a.fnComponentResult_GetBinding = sBg;
        a.fnComponentResult_GetDiagnosticCount = sDc;
        a.fnComponentResult_GetDiagnostic = sDg;
        auto fakeNull = +[](UIInstance, const char*, const char*, const char*) -> UIComponentResultHandle {
            return nullptr;
        };
        a.fnLoadComponentPackage = fakeNull;
        auto nullRes = ui->LoadComponentPackage(pkg);
        a.fnLoadComponentPackage = sLP;
        auto fakeNullMap = +[](UIInstance, const char*) -> UIComponentResultHandle {
            return nullptr;
        };
        a.fnBindComponentMap = fakeNullMap;
        auto nullMap = ui->BindComponentMap(map);
        a.fnBindComponentMap = sBM;
        CHECK(!nullRes.ok && nullRes.errorCode == UI_COMPONENT_ERR_INTERNAL &&
              !nullRes.diagnostics.empty() &&
              !nullMap.ok && nullMap.errorCode == UI_COMPONENT_ERR_INTERNAL &&
              !nullMap.diagnostics.empty(),
              "release binding NULL result handle synthesizes INTERNAL");
    }

    // ── CR20261229001：Binding 缓存复用/回调槽生命周期/回调内自毁 ──
    {
        auto pump = [&]() {
            ui->ProcessEvents();
            ui->Update(1.0 / 60.0);
            ui->Clear();
            ui->Render();
            ui->Present();
        };

        // 1) 销毁后地址复用（Button + ColorPicker；旧包装强持有）
        auto checkReuse = [&](bool colorPicker, const char* tag) {
            const std::string prefix = std::string("CR29001 ") + tag + " ";
            Control first = colorPicker
                ? ui->CreateColorPicker(40.0f, 40.0f, 80.0f, 30.0f, "#ff0000")
                : ui->CreateButton("reuse", 40.0f, 40.0f, 80.0f, 30.0f);
            const UIControlHandle oldH = first.Handle();
            first.Destroy();
            CHECK(!first.IsValid(), (prefix + "first Destroy invalid").c_str());
            std::vector<Control> stale;
            stale.push_back(first);
            bool sawReuse = false;
            bool allOk = true;
            const int loops = colorPicker ? 16 : 64;
            for (int i = 0; i < loops; ++i) {
                Control nb = colorPicker
                    ? ui->CreateColorPicker(40.0f, 40.0f, 80.0f, 30.0f, "#00ff00")
                    : ui->CreateButton("reuse", 40.0f, 40.0f, 80.0f, 30.0f);
                bool ok = nb.IsValid();
                if (ok) {
                    if (colorPicker) {
                        nb.SetColor(PropertyNames::kColor, UIColor{12, 34, 56, 255});
                        UIColor cv = nb.GetColor(PropertyNames::kColor);
                        ok = (cv.r == 12 && cv.g == 34 && cv.b == 56);
                    } else {
                        nb.SetString(PropertyNames::kCaption, "reuse-ok");
                        ok = (nb.GetString(PropertyNames::kCaption) == "reuse-ok");
                    }
                }
                if (!ok) allOk = false;
                if (nb.Handle() == oldH) sawReuse = true;
                nb.Destroy();
                stale.push_back(nb);
            }
            CHECK(allOk, (prefix + "all reused controls valid with property roundtrip").c_str());
            CHECK(sawReuse, (prefix + "observed handle address reuse").c_str());
        };
        checkReuse(false, "Button");
        checkReuse(true, "ColorPicker");

        // 2) 旧包装重复 Destroy 不误清新控件状态/回调槽
        {
            Control oldW = ui->CreateButton("old", 40.0f, 80.0f, 80.0f, 30.0f);
            const UIControlHandle oldH = oldW.Handle();
            oldW.Destroy();
            Control newW;
            bool saw = false;
            for (int i = 0; i < 128 && !saw; ++i) {
                Control c = ui->CreateButton("new", 40.0f, 80.0f, 80.0f, 30.0f);
                if (c.Handle() == oldH) { newW = c; saw = true; }
                else c.Destroy();
            }
            CHECK(saw && newW.IsValid(), "CR29001 old wrapper reuse for repeated Destroy");
            if (newW.IsValid()) {
                auto tok = std::make_shared<int>(0);
                newW.SetString(PropertyNames::kCaption, "keep-new");
                newW.SetCallback(PropertyNames::kEventClick, [tok](const Event&) {});
                const size_t before = tok.use_count();
                oldW.Destroy();
                CHECK(newW.IsValid() && newW.GetString(PropertyNames::kCaption) == "keep-new" &&
                      tok.use_count() == before && before >= 2,
                      "CR29001 old wrapper repeated Destroy keeps new control/property/callback slot");
                newW.Destroy();
                CHECK(tok.use_count() == 1, "CR29001 new control Destroy releases own callback slot");
            }
        }

        // 3) Destroy 释放回调槽与 lambda/Control 捕获
        {
            auto tok = std::make_shared<int>(0);
            Control cb = ui->CreateButton("cb", 40.0f, 120.0f, 80.0f, 30.0f);
            Control cbCopy = cb;
            cb.SetCallback(PropertyNames::kEventClick, [tok, cbCopy](const Event&) mutable {});
            cb.SetCallback(PropertyNames::kEventValueChanged, [tok](const Event&) {});
            CHECK(tok.use_count() >= 3, "CR29001 callback token held by multi-event slots");
            cb.Destroy();
            CHECK(!cb.IsValid() && !cbCopy.IsValid(), "CR29001 Destroy invalidates all copies");
            CHECK(tok.use_count() == 1, "CR29001 Destroy releases callback capture token");
        }

        // 4) weak 过期但控件存活：重新查询不丢回调槽且真实点击仍触发
        {
            auto tok = std::make_shared<int>(0);
            int weakClicks = 0;
            Control wb = ui->CreateButton("weak", 520.0f, 240.0f, 80.0f, 30.0f);
            CHECK(ui->SetControlId(wb, "cr29001_weak_alive"), "CR29001 weak probe SetControlId");
            wb.SetCallback(PropertyNames::kEventClick, [tok, &weakClicks](const Event&) { ++weakClicks; });
            wb = Control();   // 释放包装，liveControls weak 过期
            Control wb2 = ui->FindControl("cr29001_weak_alive");
            CHECK(wb2.IsValid(), "CR29001 weak-expired control recreated valid wrapper");
            CHECK(tok.use_count() >= 2, "CR29001 weak-expired live control keeps callback slot");
            if (wb2.IsValid()) {
                pushMouseClick(ui->Handle(), 560.0f, 255.0f);
                pump();
                pushMouseUp(ui->Handle(), 560.0f, 255.0f);
                pump();
                CHECK(weakClicks == 1, "CR29001 weak-expired live control callback fires on real click");
                wb2.Destroy();
                CHECK(tok.use_count() == 1, "CR29001 weak probe Destroy releases slot");
            }
        }

        // 5) stale 缓存命中旧死句柄首次 FromHandle 返回无效
        {
            Control dead = ui->CreateButton("dead", 40.0f, 200.0f, 80.0f, 30.0f);
            const UIControlHandle H = dead.Handle();
            dead.Destroy();
            Control invalid = ui->FromHandle(H);
            CHECK(!invalid.IsValid(), "CR29001 FromHandle dead handle stale cache returns invalid");
        }

        // 6) fnDebug_ValidateHandle 缺符号回退：地址复用仍恢复新状态
        {
            auto savedValidate = UICornerstone::Dyn::API().fnDebug_ValidateHandle;
            UICornerstone::Dyn::API().fnDebug_ValidateHandle = nullptr;
            Control first = ui->CreateButton("novalid", 40.0f, 240.0f, 80.0f, 30.0f);
            const UIControlHandle H = first.Handle();
            first.Destroy();
            bool okAll = true;
            bool saw = false;
            for (int i = 0; i < 64; ++i) {
                Control c = ui->CreateButton("novalid", 40.0f, 240.0f, 80.0f, 30.0f);
                if (!c.IsValid()) okAll = false;
                if (c.Handle() == H) saw = true;
                c.Destroy();
            }
            UICornerstone::Dyn::API().fnDebug_ValidateHandle = savedValidate;
            CHECK(okAll && saw, "CR29001 missing DebugValidateHandle fallback restores reused state");
        }

        // 7) 回调内自毁：Button MouseUp captured 路径（Binding 事件回调）
        {
            auto tok = std::make_shared<int>(0);
            int clicks = 0;
            int otherEvents = 0;
            bool propNoop = false;
            Control self = ui->CreateButton("sd", 500.0f, 410.0f, 110.0f, 30.0f);
            Control capSelf = self;
            self.SetCallback(PropertyNames::kEventClick,
                [&clicks, &propNoop, capSelf, tok](const Event&) mutable {
                    ++clicks;
                    capSelf.Destroy();
                    capSelf.Destroy();   // 回调内重复 Destroy 幂等
                    capSelf.SetString(PropertyNames::kCaption, "after-destroy");
                    propNoop = !capSelf.IsValid() &&
                               capSelf.GetString(PropertyNames::kCaption).empty();
                });
            self.SetCallback(PropertyNames::kEventValueChanged,
                [&otherEvents, tok](const Event&) { ++otherEvents; });
            pushMouseClick(ui->Handle(), 555.0f, 425.0f);
            pump();
            pushMouseUp(ui->Handle(), 555.0f, 425.0f);
            pump();
            pushMouseMove(ui->Handle(), 555.0f, 425.0f);
            pump();
            pushMouseUp(ui->Handle(), 555.0f, 425.0f);
            pump();
            CHECK(clicks == 1, "CR29001 Button MouseUp self-destroy callback runs once");
            CHECK(propNoop, "CR29001 Button self-destroy callback property/repeat Destroy no-op");
            CHECK(!self.IsValid(), "CR29001 Button self-destroy invalidates wrapper");
            CHECK(tok.use_count() == 1, "CR29001 Button self-destroy releases all event slots/token");
            CHECK(otherEvents == 0, "CR29001 Button self-destroy other event slot not invoked");
        }

        // 8) 回调内自毁：ListView item-click MouseDown 路径 + 后续 Move/Up 无崩溃
        {
            auto tok = std::make_shared<int>(0);
            int items = 0;
            Control lv = ui->CreateListView(470.0f, 90.0f, 130.0f, 100.0f);
            CHECK(lv.IsValid(), "CR29001 ListView created for self-destroy");
            lv.SetBool(PropertyNames::kFocusable, true);   // 确保析构时 FocusManager 注销
            CHECK(ui->ListViewAddColumn(lv, "A", 60.0f) == 1 &&
                  ui->ListViewAddColumn(lv, "B", 60.0f) == 1,
                  "CR29001 ListView self-destroy columns");
            CHECK(ui->ListViewAddRow(lv, "r0", std::vector<std::string>{"a", "b"}),
                  "CR29001 ListView self-destroy row");
            Control lvCap = lv;
            lv.SetCallback(PropertyNames::kEventItemClick,
                [&items, lvCap, tok](const Event&) mutable {
                    ++items;
                    lvCap.Destroy();
                });
            lv.SetFloat(PropertyNames::kHeaderHeight, 0.0f);
            CHECK(std::fabs(lv.GetFloat(PropertyNames::kHeaderHeight) - 0.0f) < 0.001f,
                  "CR29002 Binding header-height=0 roundtrip");
            lv.SetFloat(PropertyNames::kHeaderHeight, 28.0f);
            CHECK(std::fabs(lv.GetFloat(PropertyNames::kHeaderHeight) - 28.0f) < 0.001f,
                  "CR29002 Binding header-height=28 restore");
            lv.SetFloat(PropertyNames::kHeaderHeight, 0.0f);
            pushMouseClick(ui->Handle(), 520.0f, 100.0f);
            pump();
            pushMouseMove(ui->Handle(), 520.0f, 132.0f);
            pump();
            pushMouseUp(ui->Handle(), 520.0f, 132.0f);
            pump();
            CHECK(items == 1, "CR29001 ListView MouseDown self-destroy callback runs once");
            CHECK(!lv.IsValid() && !lvCap.IsValid(), "CR29001 ListView self-destroy invalidates wrappers");
            CHECK(tok.use_count() == 1, "CR29001 ListView self-destroy releases callback token");
        }

        // 9) 回调内自毁：TabControl onlyChild 槽 ListView item-click MouseDown 路径
        {
            auto tok = std::make_shared<int>(0);
            int tabItems = 0;
            bool slotDestroyed = false;
            Control tab = ui->CreateTabControl(20.0f, 300.0f, 260.0f, 130.0f);
            CHECK(tab.IsValid(), "CR29001 TabControl created for onlyChild self-destroy");
            CHECK(ui->TabAddPage(tab, "Only") == 0, "CR29001 TabControl page added");
            Control page = ui->CreatePanel(0.0f, 0.0f, 240.0f, 80.0f);
            CHECK(ui->TabSetPage(tab, 0, page), "CR29001 TabControl page attached");
            Control slot = ui->CreateListView(0.0f, 0.0f, 60.0f, 24.0f);
            slot.SetBool(PropertyNames::kFocusable, true);
            CHECK(ui->ListViewAddColumn(slot, "N", 50.0f) == 1 &&
                  ui->ListViewAddRow(slot, "r", std::vector<std::string>{"x"}),
                  "CR29001 Tab slot ListView data");
            slot.SetFloat(PropertyNames::kHeaderHeight, 0.0f);
            Control tabCap = tab;
            Control slotCap = slot;
            auto* uiRaw = ui.get();
            slot.SetCallback(PropertyNames::kEventItemClick,
                [&tabItems, &slotDestroyed, uiRaw, tabCap, slotCap, tok](const Event&) mutable {
                    ++tabItems;
                    Control empty;
                    if (uiRaw) uiRaw->TabSetTabLeadingControl(tabCap, 0, empty);
                    slotCap.Destroy();
                    slotDestroyed = !slotCap.IsValid();
                });
            CHECK(ui->TabSetTabLeadingControl(tab, 0, slot),
                  "CR29001 Tab set leading ListView slot");
            pump();
            const UIRect tr = tab.GetRect();
            const UIRect sr = slot.GetRect();
            const float sx = tr.x + sr.x + sr.w * 0.5f;
            const float sy = tr.y + sr.y + sr.h * 0.5f;
            pushMouseClick(ui->Handle(), sx, sy);
            pump();
            CHECK(tabItems == 1, "CR29001 Tab onlyChild self-destroy callback runs once");
            CHECK(slotDestroyed && !slot.IsValid() && !slotCap.IsValid(),
                  "CR29001 Tab onlyChild self-destroy invalidates slot wrapper");
            CHECK(tok.use_count() == 1, "CR29001 Tab onlyChild self-destroy releases callback token");
            pushMouseMove(ui->Handle(), sx, sy);
            pump();
            pushMouseUp(ui->Handle(), sx, sy);
            pump();
            CHECK(tabItems == 1, "CR29001 Tab onlyChild self-destroy no re-fire after Move/Up");
            page.Destroy();
            tab.Destroy();
        }
    }

    ui->Shutdown();
    ui.reset();
    printf("== release binding scale probe: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);
    return g_fail ? 1 : 0;
}
