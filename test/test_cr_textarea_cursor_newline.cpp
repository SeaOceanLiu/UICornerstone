// CR20261203002：TextArea 回车后新行/光标跟随滚动
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TextArea.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

class TestArea : public TextArea {
public:
    using TextArea::TextArea;
    void setCursorForTest(int p) { m_cursorPosition = p; }
};

shared_ptr<TestArea> g_ta;

void keyReturn() {
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = KeyCode::Return;
    g_ta->handleEvent(ev);
}

int lineEndOf(const string& text, int line) {
    int cur = 0, idx = 0;
    int start = 0;
    for (int i = 0; i < (int)text.size(); ++i) {
        if (text[i] == '\n') {
            if (cur == line) return i;
            ++cur;
        }
    }
    (void)start; (void)idx;
    return (int)text.size();
}

bool cursorVisible() {
    SRect r = g_ta->getDrawRect();
    int line = g_ta->getCursorLayoutLine(g_ta->getCursorPosition());
    int y = line * 18;   // 测试固定字号 18
    return y >= g_ta->getScrollY() && y + 18 <= g_ta->getScrollY() + (int)r.height + 1;
}

void setup() {
    g_ta = make_shared<TestArea>(nullptr, SRect(20, 20, 360, 140));
    g_ta->setWordWrap(true);
    g_ta->setIntProperty("font-size", 18);
    BENCH->addControl(g_ta);
    g_ta->create();
    g_ta->setFocused(true);
}

void runChecks() {
    // T1 中间行末回车
    string t1 = "L1\nL2\nL3\nL4\nL5\nL6\nL7\nL8";
    g_ta->setText(t1);
    int midEnd = lineEndOf(t1, 2);   // L3 行末（\n 位置）
    g_ta->setCursorForTest(midEnd);
    keyReturn();
    int line = g_ta->getCursorLayoutLine(g_ta->getCursorPosition());
    CHECK(line == 3, "T1 enter mid-line moves cursor to new line");
    CHECK(cursorVisible(), "T1b new line scrolled into view");

    // T2 最后行末回车（末尾无换行）
    g_ta->setText("A\nB\nC");
    g_ta->setCursorForTest((int)g_ta->getText().size());
    keyReturn();
    CHECK(g_ta->getCursorLayoutLine(g_ta->getCursorPosition()) == 3, "T2 enter at last line end");

    // T3 word-wrap=0
    g_ta->setWordWrap(false);
    g_ta->setText("X\nY\nZ");
    g_ta->setCursorForTest(3);   // Y 行末
    keyReturn();
    CHECK(g_ta->getCursorLayoutLine(g_ta->getCursorPosition()) == 2, "T3 word-wrap off new line");
    g_ta->setWordWrap(true);

    // T4 auto-scroll 开
    g_ta->setAutoScroll(true);
    g_ta->setText("1\n2\n3\n4\n5\n6\n7\n8\n9\n10");
    g_ta->setCursorForTest((int)g_ta->getText().size());
    keyReturn();
    CHECK(g_ta->getScrollY() > 0, "T4 auto-scroll keeps bottom");
    g_ta->setAutoScroll(false);

    // T7 水平滚动：长行已水平滚动后行末回车
    g_ta->setWordWrap(false);
    string longLine(120, 'x');
    g_ta->setText(longLine);
    g_ta->setCursorForTest((int)longLine.size());
    g_ta->setScrollX(80);
    keyReturn();
    CHECK(g_ta->getCursorLayoutLine(g_ta->getCursorPosition()) == 1, "T7 newline cursor line");
    CHECK(g_ta->getScrollX() == 0, "T7b horizontal scroll reset for new line");

    // T8 边界：空文本 / 末尾换行 / 连续换行 / 无换行末尾
    g_ta->setText("");
    CHECK(g_ta->getCursorLayoutLine(0) == 0, "T8 empty text line 0");
    g_ta->setText("a\n");
    CHECK(g_ta->getCursorLayoutLine(2) == 1, "T8 trailing newline line 1");
    g_ta->setText("a\n\n");
    CHECK(g_ta->getCursorLayoutLine(3) == 2, "T8 consecutive newline line 2");
    g_ta->setText("abc");
    CHECK(g_ta->getCursorLayoutLine(3) == 0, "T8 no newline end line 0");

    printf("== CR20261203002 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class TaCursorApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_textarea_cursor_newline");
        setup();
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<TaCursorApp>(argc, argv);
}
