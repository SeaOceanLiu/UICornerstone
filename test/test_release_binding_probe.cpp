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

    ui->Shutdown();
    ui.reset();
    printf("== release binding scale probe: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);
    return g_fail ? 1 : 0;
}
