// 用户手册控件截图生成器（开发辅助，临时）
// 用法：manual_shots <layout.json> <out.bmp> <w> <h>
#include "UICornerstoneAPI.h"
#include "EventTypes.h"
#include "nlohmann/json.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using json = nlohmann::json;

static bool fileGet(const char* path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

int main(int argc, char** argv) {
    if (argc < 5) { printf("usage: %s layout.json out.bmp w h\n", argv[0]); return 2; }
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::string text;
    if (!fileGet(argv[1], text)) { printf("read failed: %s\n", argv[1]); return 1; }
    json doc;
    try { doc = json::parse(text); } catch (const std::exception& e) { printf("json fail: %s\n", e.what()); return 1; }
    json states = doc.value("_states", json::array());
    json visible = doc.value("_visible", json::array());
    json selects = doc.value("_select", json::array());
    json expands = doc.value("_expandAll", json::array());
    json contextMenus = doc.value("_contextMenus", json::array());
    json clicks = doc.value("_clicks", json::array());
    json hovers = doc.value("_hover", json::array());
    json mouseMoves = doc.value("_mouseMove", json::array());
    json texts = doc.value("_texts", json::array());
    json ceDefs = doc.value("_codeEditorDefs", json::array());
    json ceSpans = doc.value("_codeEditorSpans", json::array());
    json ceSelects = doc.value("_codeEditorSelect", json::array());
    json keys = doc.value("_keys", json::array());
    json wheels = doc.value("_wheel", json::array());
    doc.erase("_states"); doc.erase("_visible"); doc.erase("_select"); doc.erase("_expandAll"); doc.erase("_contextMenus"); doc.erase("_clicks"); doc.erase("_hover"); doc.erase("_mouseMove"); doc.erase("_texts");
    doc.erase("_codeEditorDefs"); doc.erase("_codeEditorSpans"); doc.erase("_codeEditorSelect");
    doc.erase("_keys");
    doc.erase("_wheel");
    int w = atoi(argv[3]), h = atoi(argv[4]);
#ifndef UICORNERSTONE_BACKEND_NAME
#define UICORNERSTONE_BACKEND_NAME "sdl3"
#endif
    UIInstance g = UICornerstone_CreateInstanceFromPlugin(UICORNERSTONE_BACKEND_NAME, nullptr);
    if (!g) { printf("instance failed\n"); return 1; }
    UICornerstone_SetViewport(g, 0, 0, (float)w, (float)h);
    if (!UICornerstone_LoadLayout(g, doc.dump().c_str())) { printf("layout failed\n"); return 1; }
    for (const auto& v : visible) {
        if (!v.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, v.value("id", "").c_str());
        if (c) UICornerstone_SetBool(g, c, "visible", v.value("on", true) ? 1 : 0);
    }
    for (const auto& t : texts) {
        if (!t.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, t.value("id", "").c_str());
        if (c) UICornerstone_SetString(g, c, "text", t.value("text", "").c_str());
    }
    // CR20261224001：CodeEditor 可加载样式定义/span/选区探针元数据
    for (const auto& d : ceDefs) {
        if (!d.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, d.value("id", "").c_str());
        if (!c) continue;
        std::string payload;
        if (d.contains("json")) {
            if (d["json"].is_string()) payload = d["json"].get<std::string>();
            else payload = d["json"].dump();
        } else {
            json def = d;
            def.erase("id");
            payload = def.dump();
        }
        if (!payload.empty()) UICornerstone_CodeEditorLoadStyleDefs(g, c, payload.c_str());
    }
    auto parseCeColor = [](const json& v, UIColor& out) {
        out = {255, 255, 255, 255};
        if (!v.is_string()) return;
        std::string h = v.get<std::string>();
        if (!h.empty() && h[0] == '#') h = h.substr(1);
        auto hv = [](char ch) -> int {
            if (ch >= '0' && ch <= '9') return ch - '0';
            if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
            if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
            return -1;
        };
        if (h.size() != 6 && h.size() != 8) return;
        int r = (hv(h[0]) << 4) | hv(h[1]);
        int gg = (hv(h[2]) << 4) | hv(h[3]);
        int b = (hv(h[4]) << 4) | hv(h[5]);
        int a = h.size() == 8 ? ((hv(h[6]) << 4) | hv(h[7])) : 255;
        out = {(uint8_t)r, (uint8_t)gg, (uint8_t)b, (uint8_t)a};
    };
    for (const auto& entry : ceSpans) {
        if (!entry.is_object() || !entry.contains("spans") || !entry["spans"].is_array()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, entry.value("id", "").c_str());
        if (!c) continue;
        const auto& arr = entry["spans"];
        std::vector<std::string> names;
        names.reserve(arr.size());
        for (const auto& sp : arr) names.push_back(sp.value("styleName", ""));
        std::vector<UICodeEditorStyleSpan> raw;
        raw.reserve(arr.size());
        for (size_t i = 0; i < arr.size(); ++i) {
            const auto& sp = arr[i];
            UICodeEditorStyleSpan cs{};
            cs.start = sp.value("start", 0u);
            cs.end = sp.value("end", 0u);
            cs.styleName = names[i].empty() ? nullptr : names[i].c_str();
            parseCeColor(sp.value("foreground", json("#FFFFFFFF")), cs.foreground);
            raw.push_back(cs);
        }
        UICornerstone_CodeEditorSetStyleSpans(g, c, raw.empty() ? nullptr : raw.data(), (int)raw.size());
    }
    for (const auto& s : states) {
        if (!s.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, s.value("id", "").c_str());
        if (c) UICornerstone_SetEnum(g, c, "state", s.value("state", "normal").c_str());
    }
    for (const auto& s : selects) {
        if (!s.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, s.value("id", "").c_str());
        if (c) UICornerstone_SetInt(g, c, "selected-index", s.value("index", 0));
    }
    for (const auto& s : expands) {
        if (!s.is_string()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, s.get<std::string>().c_str());
        if (c) UICornerstone_TreeViewExpandAll(g, c);
    }
    for (const auto& s : contextMenus) {
        if (!s.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, s.value("id", "").c_str());
        if (c) UICornerstone_ContextMenuShow(g, c, s.value("x", 100.0f), s.value("y", 100.0f));
    }
    for (const auto& c : clicks) {
        if (!c.is_object()) continue;
        const float x = c.value("x", 0.0f);
        const float y = c.value("y", 0.0f);
        UIEvent move;
        std::memset(&move, 0, sizeof(move));
        move.type = UI_EVENT_MOUSE_MOVE;
        *reinterpret_cast<float*>(move.data) = x;
        *reinterpret_cast<float*>(move.data + 4) = y;
        UICornerstone_PushUIEvent(g, &move);
        UICornerstone_ProcessEvents(g);

        UIEvent down;
        std::memset(&down, 0, sizeof(down));
        down.type = UI_EVENT_MOUSE_DOWN;
        *reinterpret_cast<float*>(down.data) = x;
        *reinterpret_cast<float*>(down.data + 4) = y;
        *reinterpret_cast<int*>(down.data + 8) = 1;
        UICornerstone_PushUIEvent(g, &down);
        UICornerstone_ProcessEvents(g);
        UIEvent up = down;
        up.type = UI_EVENT_MOUSE_UP;
        UICornerstone_PushUIEvent(g, &up);
        UICornerstone_ProcessEvents(g);
    }
    // CR20261226002：_keys 场景要求 `_clicks` 先实际派发（inputControl 入队 → Update 派发聚焦），
    // 再执行 `_codeEditorSelect` 与真实按键；仅在存在 _keys 时保持其他截图既有顺序不变。
    if (!keys.empty()) {
        for (int i = 0; i < 2; ++i) {
            UICornerstone_ProcessEvents(g);
            UICornerstone_Update(g, 1.0 / 60.0);
        }
    }
    // CR20261223003：可选鼠标移动注入（真实事件路径），用于悬浮滚动条/页签 hover 截图
    for (const auto& m : mouseMoves) {
        if (!m.is_object()) continue;
        UIEvent move;
        std::memset(&move, 0, sizeof(move));
        move.type = UI_EVENT_MOUSE_MOVE;
        *reinterpret_cast<float*>(move.data) = m.value("x", 0.0f);
        *reinterpret_cast<float*>(move.data + 4) = m.value("y", 0.0f);
        UICornerstone_PushUIEvent(g, &move);
        UICornerstone_ProcessEvents(g);
    }
    // CR20261229002：_wheel 真实滚轮事件（delta@data+0，x@+4，y@+8；负值向下滚动）
    for (const auto& w : wheels) {
        if (!w.is_object()) continue;
        UIEvent ev;
        std::memset(&ev, 0, sizeof(ev));
        ev.type = UI_EVENT_MOUSE_WHEEL;
        *reinterpret_cast<float*>(ev.data) = w.value("scrollY", 0.0f);
        *reinterpret_cast<float*>(ev.data + 4) = w.value("x", 0.0f);
        *reinterpret_cast<float*>(ev.data + 8) = w.value("y", 0.0f);
        UICornerstone_PushUIEvent(g, &ev);
        UICornerstone_ProcessEvents(g);
    }
    for (const auto& sel : ceSelects) {
        if (!sel.is_object()) continue;
        UIControlHandle c = UICornerstone_FindControl(g, sel.value("id", "").c_str());
        if (c) UICornerstone_EditBoxSetSelection(g, c, sel.value("start", 0), sel.value("end", 0));
    }
    // CR20261226002：可选真实键盘事件注入（_keys 列表；在 _clicks 聚焦与 _codeEditorSelect 之后）
    for (const auto& k : keys) {
        if (!k.is_object()) continue;
        UIEvent down;
        std::memset(&down, 0, sizeof(down));
        down.type = UI_EVENT_KEY_DOWN;
        *reinterpret_cast<int*>(down.data) = k.value("code", static_cast<int>(KeyCode::Tab));
        *reinterpret_cast<uint16_t*>(down.data + 4) = static_cast<uint16_t>(k.value("mod", 0));
        UICornerstone_PushUIEvent(g, &down);
        UICornerstone_ProcessEvents(g);
        UICornerstone_Update(g, 1.0 / 60.0);
        UIEvent up = down;
        up.type = UI_EVENT_KEY_UP;
        UICornerstone_PushUIEvent(g, &up);
        UICornerstone_ProcessEvents(g);
        UICornerstone_Update(g, 1.0 / 60.0);
    }
    // CR20261127004：可选 hover 注入（Debug），用于 Tooltip 截图
    for (const auto& h : hovers) {
        if (!h.is_object()) continue;
        UICornerstone_SetTooltipDelay(g, 0);
        UICornerstone_Debug_SetMousePosition(g, h.value("x", 0.0f), h.value("y", 0.0f));
    }
    for (int i = 0; i < 6; ++i) {
        UICornerstone_ProcessEvents(g);
        UICornerstone_Update(g, 1.0 / 60.0);
    }
    UICornerstone_Render(g);
    int ow = 0, oh = 0;
    static std::vector<unsigned char> px(1600 * 1000 * 4);
    if (!UICornerstone_CaptureBench(g, px.data(), &ow, &oh) || ow <= 0 || oh <= 0) {
        printf("capture failed\n"); return 1;
    }
    bool ok = UICornerstone_SavePixelsToFile(px.data(), ow, oh, argv[2]) != 0;
    printf("%s %dx%d -> %d\n", argv[2], ow, oh, ok ? 1 : 0);
    UICornerstone_DestroyInstance(g);
    return ok ? 0 : 1;
}
