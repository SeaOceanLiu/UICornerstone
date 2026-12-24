// 用户手册控件截图生成器（开发辅助，临时）
// 用法：manual_shots <layout.json> <out.bmp> <w> <h>
#include "UICornerstoneAPI.h"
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
    doc.erase("_states"); doc.erase("_visible"); doc.erase("_select"); doc.erase("_expandAll"); doc.erase("_contextMenus"); doc.erase("_clicks"); doc.erase("_hover"); doc.erase("_mouseMove"); doc.erase("_texts");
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
