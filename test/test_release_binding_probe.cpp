// CR20261128001/CR20261216001：Release Binding 头 + 控件缩放封装/缺符号安全探针。
// 必须使用 release/binding/include（CMake 目标额外 include 路径优先）。
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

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
    };
    CHECK(kProbe[0] && kProbe[1] && kProbe[2] && kProbe[3],
          "release binding PropertyNames constants compile");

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
