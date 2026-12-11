#ifndef SliderH
#define SliderH

#include <functional>
#include <vector>
#include "ConstDef.h"
#include "SColor.h"
#include "ControlBase.h"
#include "RenderDevice.h"
#include "Label.h"
#include "EventQueue.h"
#include "PropertyNames.h"

enum class SliderStyle {
    Horizontal,
    Vertical
};

enum class SliderThumbShape {
    Square,
    Circle
};

inline SliderThumbShape SliderThumbShapeFromString(const char* s) {
    if (_stricmp(s, PropertyNames::kThumbShapeCircle) == 0) return SliderThumbShape::Circle;
    return SliderThumbShape::Square;
}

inline const char* SliderThumbShapeToString(SliderThumbShape shape) {
    return shape == SliderThumbShape::Circle
               ? PropertyNames::kThumbShapeCircle
               : PropertyNames::kThumbShapeSquare;
}

inline SliderStyle SliderStyleFromString(const char* s) {
    if (_stricmp(s, PropertyNames::kOrientHorizontal) == 0) return SliderStyle::Horizontal;
    if (_stricmp(s, PropertyNames::kOrientVertical)   == 0) return SliderStyle::Vertical;
    return SliderStyle::Horizontal;
}

class Slider : public ControlImpl {
    friend class SliderBuilder;
public:
    using OnValueChangedHandler = std::function<void(shared_ptr<Slider>, float value)>;

private:
    // Range
    float m_minValue;
    float m_maxValue;
    float m_step;
    float m_value;
    float m_committedValue;

    // Style
    SliderStyle m_style;
    bool        m_reverse;

    // Drag state
    bool   m_dragging;
    bool   m_thumbHovered;
    SPoint m_dragStartMouse;

    // Focus watcher (for MouseDown-outside detection)
    bool m_focusWatcherRegistered;

    // Visual config
    float  m_trackThickness;
    float  m_thumbSize;
    SliderThumbShape m_thumbShape;
    SColor m_trackColor;
    SColor m_trackFillColor;
    SColor m_thumbColor;
    SColor m_thumbBorderColor;
    SColor m_thumbHoverColor;

    // CR20261209002：圆形滑块缓存网格（相对圆心；scratch 为每帧平移提交缓冲）
    std::vector<RenderDevice::Vertex> m_circleMesh;
    std::vector<RenderDevice::Vertex> m_circleScratch;
    float  m_circleMeshDiameter = -1.0f;
    float  m_circleMeshBorder   = -1.0f;
    int    m_circleMeshSegments = 0;
    SColor m_circleMeshFill;
    SColor m_circleMeshBorderColor;

    // Tick marks
    float  m_tickInterval;
    float  m_tickLength;
    SColor m_tickColor;
    SharedFont m_tickFont;
    shared_ptr<vector<char>> m_tickFontData;
    int    m_tickLabelFontSize;
    vector<void*> m_cachedTickTexts;
    bool   m_tickFontAttempted;

    // Value label
    bool          m_showValueLabel;
    shared_ptr<Label> m_valueLabel;
    FontName      m_labelFont;
    int           m_labelFontSize;
    SColor        m_labelColor;
    float         m_shadowOffsetX;   // P0-39①：valueLabel 阴影偏移独立存储（缺省 2.0，label 有无均可读写）
    float         m_shadowOffsetY;
    bool          m_shadowEnabled = false;   // CR20261130003：宿主持久化
    float         m_shadowBlur = 0.0f;
    string        m_labelFormat;
    float         m_labelGap;

    // Keyboard repeat
    int    m_repeatKey;
    double m_repeatStartTime;
    double m_repeatNextTime;

    // Dirty-rect tracking
    SRect m_lastRect;

    // Callback
    OnValueChangedHandler m_onValueChanged;

private:
    float snapToStep(float value) const;
    float valueToOffset(float value);
    float offsetToValue(float offset);
    SRect getThumbRect();
    float getContentLength();
    void updateValueLabel();
    void commitValue();
    void setFocused(bool focused, bool byKeyboard = false) override;
    void onFocusLost() override;
    void rebuildTickTexts();
    void destroyCachedTickTexts();
    void ensureTickFont();
    void repositionValueLabel();
    void handleKeyRepeat();
    void ensureCircleMesh(float diameter, float borderWidth, SColor fill, SColor border);
    void drawCircleThumb(const SRect& thumbR, SColor fill);
    bool beforeEventHandlingWatcher(shared_ptr<Event> event) override;

public:
    Slider(Control* parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);
    ~Slider();
    Cursor* m_cursorPointer = nullptr;   // P0-113：owner 仲裁光标缓存
    void create(void) override;
    void update(void) override;
    void draw(void) override;
    void setState(ControlState state) override;   // P0-39②：valueLabel 态同步
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;
    void refreshScaleWith(float parentXX, float parentYY) override;

    // Range
    void  setRange(float minValue, float maxValue);
    float getMinValue() const { return m_minValue; }
    float getMaxValue() const { return m_maxValue; }

    void  setStep(float step);
    float getStep() const { return m_step; }

    void  setValue(float value);
    float getValue() const { return m_value; }
    float getPercent() const;

    // Style
    void setStyle(SliderStyle style);
    SliderStyle getStyle() const { return m_style; }
    void setReverse(bool reverse);
    bool getReverse() const { return m_reverse; }
    void setThumbShape(SliderThumbShape shape) { m_thumbShape = shape; }
    SliderThumbShape getThumbShape() const { return m_thumbShape; }

    // Focus
    bool isFocused() const { return getFocused(); }

    // Visual config
    void setTrackThickness(float thickness);
    float getTrackThickness() const { return m_trackThickness; }
    void setThumbSize(float size);
    float getThumbSize() const { return m_thumbSize; }
    void setTrackColor(SColor color);
    SColor getTrackColor() const { return m_trackColor; }
    void setTrackFillColor(SColor color);
    SColor getTrackFillColor() const { return m_trackFillColor; }
    void setThumbColor(SColor color);
    SColor getThumbColor() const { return m_thumbColor; }
    void setThumbBorderColor(SColor color);
    SColor getThumbBorderColor() const { return m_thumbBorderColor; }
    void setThumbHoverColor(SColor color);
    SColor getThumbHoverColor() const { return m_thumbHoverColor; }

    // Tick marks
    void setTickInterval(float interval);
    float getTickInterval() const { return m_tickInterval; }
    // 刻度字号对象（懒加载：首帧绘制/缩放刷新时创建；未加载返回 nullptr）
    Font* getTickFont() const { return m_tickFont.get(); }
    void setTickLength(float length);
    float getTickLength() const { return m_tickLength; }
    void setTickColor(SColor color);
    SColor getTickColor() const { return m_tickColor; }

    // Value label
    void setShowValueLabel(bool show);
    bool isShowValueLabel() const { return m_showValueLabel; }
    shared_ptr<Label> getValueLabel() const { return m_valueLabel; }
    void setLabelFont(FontName font);
    void setLabelFontSize(int size);
    void setLabelColor(SColor color);
    void setLabelFormat(const string& format);
    void setLabelGap(float gap);

    // Callback
    void setOnValueChanged(OnValueChangedHandler handler);

    // ── Property system overrides ──
    void setTextStateColor(StateColor stateColor) override;        // P0-26：转发 valueLabel（四态）
    void setTextShadowStateColor(StateColor stateColor) override;  // P0-26
    int setColorProperty(const char* prop, SColor color) override;
    int setBoolProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int setStringProperty(const char* prop, const char* value) override;
    int setEnumProperty(const char* prop, const char* value) override;
    int setIntProperty(const char* prop, int value) override;
    int getColorProperty(const char* prop, SColor& out) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int getStringProperty(const char* prop, const char*& out) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
};

class SliderBuilder {
private:
    shared_ptr<Slider> m_slider;
public:
    SliderBuilder(Control* parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);

    SliderBuilder& setRange(float minValue, float maxValue);
    SliderBuilder& setValue(float value);
    SliderBuilder& setStep(float step);
    SliderBuilder& setStyle(SliderStyle style);
    SliderBuilder& setReverse(bool reverse);
    SliderBuilder& setThumbShape(SliderThumbShape shape);
    SliderBuilder& setTrackThickness(float thickness);
    SliderBuilder& setThumbSize(float size);
    SliderBuilder& setTrackColor(SColor color);
    SliderBuilder& setTrackFillColor(SColor color);
    SliderBuilder& setThumbColor(SColor color);
    SliderBuilder& setThumbBorderColor(SColor color);
    SliderBuilder& setThumbHoverColor(SColor color);
    SliderBuilder& setTickInterval(float interval);
    SliderBuilder& setTickLength(float length);
    SliderBuilder& setTickColor(SColor color);
    SliderBuilder& setShowValueLabel(bool show);
    SliderBuilder& setLabelFont(FontName font);
    SliderBuilder& setLabelFontSize(int size);
    SliderBuilder& setLabelColor(SColor color);
    SliderBuilder& setLabelFormat(const string& format);
    SliderBuilder& setLabelGap(float gap);
    SliderBuilder& setOnValueChanged(Slider::OnValueChangedHandler handler);
    SliderBuilder& setBackgroundStateColor(StateColor stateColor);
    SliderBuilder& setBorderStateColor(StateColor stateColor);
    SliderBuilder& setId(int id);

    shared_ptr<Slider> build(void);
};

#endif
