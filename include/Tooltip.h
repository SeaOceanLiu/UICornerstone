#ifndef TooltipH
#define TooltipH

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Label.h"
#include "Utility.h"

class UIContext;
struct Event;

// CR20261127004：内部 Tooltip 浮层（Label），不加入控件树，不参与命中/焦点。
class TooltipOverlay : public Label {
public:
    TooltipOverlay();
    bool handleEvent(shared_ptr<Event> event) override { return false; }
    bool isContainsPoint(float, float) override { return false; }
};

// 每 UIContext 一个：绘制期候选/遮挡、延迟、单实例浮层。
class TooltipManager {
public:
    explicit TooltipManager(UIContext* ctx);
    ~TooltipManager();

    // Bench::draw 帧边界
    void beginFrame();
    void endFrame();              // 只做决策：m_visible、m_decidedFrame、m_overlay rect/caption

    // CR20261129001：浮层绘制（A1 本帧决策门控 + A2 同帧去重）
    void drawOverlay(bool force = false);
    bool wasDrawnThisFrame() const;
    void hideOverlay();   // Bench 不可见/实例暂停时清浮层

    // 控件绘制期登记（rect 为窗口坐标；仅鼠标命中时入帧）
    void addCandidate(Control* owner, const std::string& key,
                      const std::string& text, const SRect& rect);
    // CR20261223001：绘制期候选裁剪作用域（TabControl 槽/页签条视口裁剪用）
    void pushCandidateClipRect(const SRect& rect);
    void popCandidateClipRect();
    // 浮层/顶层遮挡（仅 Popup/Dialog/MenuPanel/ComboBoxListPanel 等）
    void addOccluder(const SRect& rect);

    // 事件循环：按下抑制/点击/滚轮/失焦隐藏
    void onEvent(const Event& event);
    void dismiss();

    // 实例配置
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }
    void setDelayMs(int ms);
    int getDelayMs() const { return m_delayMs; }
    void setMaxWidth(float width);
    float getMaxWidth() const { return m_maxWidth; }

    bool isVisible() const { return m_visible; }
    const std::string& getVisibleText() const { return m_visibleText; }
    SRect getOverlayRect() const;
    Margin getOverlayContentPadding() const;   // CR20261129004：测试断言钳制后的 padding

    // CR20261129003：显示前 Provider（-1 抑制 / 0 保持 / >0 替换）
    typedef int (*ProviderCallback)(void* user, void* control, const char* key,
                                    const char* defaultText, char* out, int cap);
    int setProvider(ProviderCallback cb, void* user);   // 1=成功；0=回调内重入拒绝
    bool isInProvider() const { return m_inProvider; }

private:
    struct Candidate { Control* owner = nullptr; std::string key; std::string text; SRect rect; uint64_t seq = 0; };
    struct Occluder { SRect rect; uint64_t seq = 0; };

    void ensureOverlay();
    void showOverlay(const Candidate& c);
    void clearProviderCache();   // CR20261129004：候选离出/切换时失效
    bool candidateAllowed(int* outIndex) const;
    static std::string joinLines(const std::vector<std::string>& lines);

    UIContext* m_ctx = nullptr;
    std::shared_ptr<TooltipOverlay> m_overlay;
    std::vector<Candidate> m_candidates;
    std::vector<Occluder> m_occluders;
    std::vector<SRect> m_candidateClips;
    uint64_t m_seq = 0;

    bool m_enabled = true;
    int m_delayMs = 500;
    float m_maxWidth = 420.0f;
    bool m_pointerDown = false;
    bool m_mouseValid = false;
    SPoint m_mouse{0, 0};
    bool m_drawingOverlay = false;

    // CR20261129001：根级帧号门控（Present 推进）+ 同帧去重
    uint64_t m_decidedFrame = 0;
    uint64_t m_drawnFrame = 0;

    // CR20261129002：显示中主题/配置变化检测签名
    Margin m_lastPadding{0.0f, 0.0f, 0.0f, 0.0f};
    float m_lastMaxWidth = 0.0f;
    float m_lastFontSize = 0.0f;
    float m_lastScaleX = 1.0f;
    float m_lastScaleY = 1.0f;
    uint32_t m_lastThemeGeneration = 0;

    bool m_visible = false;
    std::string m_visibleText;
    std::string m_activeKey;
    SRect m_activeRect{0, 0, 0, 0};
    uint64_t m_hoverSince = 0;
    std::string m_dismissedKey;   // 点击/滚轮后直到离开/换项才重新计时

    // CR20261129003：Provider（显示前回调）
    ProviderCallback m_provider = nullptr;
    void* m_providerUser = nullptr;
    std::string m_providerToken;
    std::string m_providerText;
    int m_providerAction = 0;     // 0=保持, 1=替换, -1=抑制
    bool m_inProvider = false;
    bool m_pendingDismiss = false;
    std::string m_pendingDismissKey;   // CR20261129004：回调内 Dismiss 的目标候选
};

#endif // TooltipH
