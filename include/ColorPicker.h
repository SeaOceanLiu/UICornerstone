#ifndef ColorPickerH
#define ColorPickerH

#include <functional>
#include <vector>
#include <string>
#include "MainWindow.h"
#include "ConstDef.h"
#include "SColor.h"
#include "ControlBase.h"
#include "Panel.h"
#include "Label.h"
#include "EditBox.h"
#include "Slider.h"
#include "Button.h"
#include "Dialog.h"
#include "EventQueue.h"

class ColorPicker : public Panel {
    friend class ColorPickerBuilder;
    friend struct ColorPickerTestAccess;
public:
    using OnColorChangedHandler = std::function<void(shared_ptr<ColorPicker>, const SColor& color)>;
    using OnExpressionChangedHandler = std::function<void(shared_ptr<ColorPicker>, const std::string& expr)>;   // P0-110

private:
    class PresetCell : public ControlImpl {
    public:
        using OnClickHandler = std::function<void(shared_ptr<Control>)>;
        PresetCell(Control* parent, SRect rect, const SColor& color,
                   float xScale = 1.0f, float yScale = 1.0f);
        void setColor(const SColor& c) { m_color = c; }
        SColor getColor() const { return m_color; }
        void setSelected(bool sel) { m_selected = sel; }
        bool isSelected() const { return m_selected; }
        void setOnClick(OnClickHandler handler) { m_onClick = handler; }
        void draw(void) override;
        bool handleEvent(shared_ptr<Event> event) override;
    private:
        SColor m_color;
        bool m_selected = false;
        OnClickHandler m_onClick;
    };

    SColor m_color;
    SColor m_committedColor;

    shared_ptr<Dialog> m_dialog;
    shared_ptr<Panel>  m_closedSwatch;
    shared_ptr<Label>  m_closedLabel;
    shared_ptr<EditBox> m_hexInput;
    shared_ptr<Control> m_previewSwatch;
    shared_ptr<Slider>  m_sliderR, m_sliderG, m_sliderB, m_sliderA;
    vector<shared_ptr<PresetCell>> m_presetCells;

    vector<SColor> m_presetColors;
    int m_presetCols;
    int m_presetRows;
    bool m_presetGridCreated = false;

    float m_popupWidth;
    float m_popupHeight;

    OnColorChangedHandler m_onColorChanged;
    OnExpressionChangedHandler m_onExpressionChanged;   // P0-110
    bool m_isSyncing = false;

    // P0-110：表达式模式（allow-expression / color-expression）
    bool m_allowExpression = false;
    string m_colorExpression;          // 当前表达式（空=无）
    string m_committedExpression;      // 已提交表达式

    float m_swatchSize = ConstDef::COLORPICKER_SWATCH_SIZE;
    int   m_closedFontSize = ConstDef::COLORPICKER_HEX_FONT_SIZE;
    SColor m_closedTextColor = SColor(219, 219, 219, 255);
    bool   m_closedShadowEnabled = false;   // CR20261130003：关闭态阴影宿主持久化
    SPoint m_closedShadowOffset{2.0f, 2.0f};
    float  m_closedShadowBlur = 0.0f;
    FontName m_closedFontName = FontName::HarmonyOS_Sans_SC_Regular;   // 关闭态字体名（P0-26）
    SColor m_popupBGColor = ConstDef::COLORPICKER_POPUP_BG;
    bool m_popupBGColorSet = false;
    bool m_popupThemeApplied = false;
    const void* m_popupThemeRuntime = nullptr;
    uint32_t m_popupThemeGeneration = 0;
    std::string m_popupThemeActiveMedia;
    std::string m_popupThemeVariant;
    void applyPopupTheme(bool force);
    void syncDialogBGOverride();

    void createClosedStateControls();
    void recreateClosedState();
    SRect computePopupRect();
    void openPopup(bool byKeyboard);
    // 弹窗子树惰性构建（首次打开时构建一次并缓存；create() 只建关闭态）
    void ensurePopupBuilt();
    void closePopup(bool byKeyboard);
    void togglePopup(bool byKeyboard);
    void syncUIFromColor();
    void syncColorFromHex();
    void syncColorFromSliders();
    void createPresetGrid();
    void createHexInput();
    void createSliders();
    void layoutButtons();
    void recreatePopupContent();

    void onPresetClicked(const SColor& color);
    void commitHexInput(const string& text);   // P0-110 R2：仅提交点（确定/回车）调用；输入过程不写状态
    void onSliderRChanged(shared_ptr<Slider> s, float val);
    void onSliderGChanged(shared_ptr<Slider> s, float val);
    void onSliderBChanged(shared_ptr<Slider> s, float val);
    void onSliderAChanged(shared_ptr<Slider> s, float val);
    void onOK();
    void onCancel();
    void clearExpression(bool fireEvent);          // P0-110：用户取色/程序化关闭时清空
    void fireExpressionChanged(const string& expr); // P0-110：expression-changed（strVal）
    void syncExpressionDisplay();                  // P0-110：hex 文本域/关闭态标签显示维护

public:
    ColorPicker(Control* parent, SRect rect,
                float xScale = 1.0f, float yScale = 1.0f);
    ~ColorPicker();
    void create(void) override;
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;

    void     setColor(const SColor& color);
    void     setColor(const string& hex);
    SColor   getColor() const { return m_color; }
    string   getColorHex() const { return m_color.toHex(false); }

    void setPresetColors(const vector<SColor>& colors);
    void setPresetLayout(int cols, int rows);
    int  getPresetCols() const { return m_presetCols; }
    int  getPresetRows() const { return m_presetRows; }

    bool isPopupVisible() const;

    void setOnColorChanged(OnColorChangedHandler handler) { m_onColorChanged = handler; }
    void setOnExpressionChanged(OnExpressionChangedHandler handler) { m_onExpressionChanged = handler; }   // P0-110

    void setClosedSwatchSize(float size) { m_swatchSize = size; recreateClosedState(); }
    void setClosedFontSize(int size) { m_closedFontSize = size; recreateClosedState(); }
    void setClosedTextColor(SColor color) { m_closedTextColor = color; recreateClosedState(); }
    void setClosedFont(FontName font) { m_closedFontName = font; if (m_closedLabel) m_closedLabel->setFont(font); }
    void setPopupBGColor(SColor color);

    // ── Property system overrides ──
    int setColorProperty(const char* prop, SColor color) override;
    int setBoolProperty(const char* prop, int value) override;
    int setIntProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int setStringProperty(const char* prop, const char* value) override;
    int setEnumProperty(const char* prop, const char* value) override;
    void setTextStateColor(StateColor stateColor) override;        // P0-26：转发关闭态 Label（四态）
    void setTextShadowStateColor(StateColor stateColor) override;  // P0-26
    void setState(ControlState state) override;                    // P0-34①：状态同步关闭态 Label

    int getColorProperty(const char* prop, SColor& out) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int getStringProperty(const char* prop, const char*& out) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
};

class ColorPickerBuilder {
private:
    shared_ptr<ColorPicker> m_colorPicker;
public:
    ColorPickerBuilder(Control* parent, SRect rect,
                       float xScale = 1.0f, float yScale = 1.0f);

    ColorPickerBuilder& setColor(const string& hex);
    ColorPickerBuilder& setPresetColors(const vector<string>& hexList);
    ColorPickerBuilder& setPresetLayout(int cols, int rows);
    ColorPickerBuilder& setOnColorChanged(ColorPicker::OnColorChangedHandler handler);
    ColorPickerBuilder& setClosedSwatchSize(float size);
    ColorPickerBuilder& setClosedFontSize(int size);
    ColorPickerBuilder& setClosedTextColor(const string& hex);
    ColorPickerBuilder& setPopupBGColor(const string& hex);
    ColorPickerBuilder& setBackgroundStateColor(StateColor stateColor);
    ColorPickerBuilder& setBorderStateColor(StateColor stateColor);

    shared_ptr<ColorPicker> build(void);
};

#endif
