#ifndef ConstDefH
#define ConstDefH

#include <filesystem>
#include <unordered_map>
#include <string>

#include "Utility.h"

// using namespace std; // 先不使用 using namespace std，避免在Windows下编译因命名冲突而失败
namespace fs = std::filesystem;

#include "SColor.h"

class Margin; // 前向声明Margin类

// ********************************在这里定义创建主窗体的初始参数********************************
#define APP_NAME u8"LuotiAniTool"
#define APP_VERSION "1.3.0"
#define APP_AUTHOR "SeaOcean"
#define APP_COPYRIGHT "Copyright (c) 2023 SeaOcean"
#define APP_COMPANY "SeaOcean.Ltd."
#define APP_IDENTIFY "com.seaocean.luotianitool"
// 主窗体横向像素个数
#define INITIAL_WIDTH  1920
// 主窗体纵向像素个数
#define INITIAL_HEIGHT 1080
// 主窗体初始位置X坐标，0x2FFF0000表示居中(SDL_WINDOWPOS_CENTERED)
#define INITIAL_POSX 0x2FFF0000
// 主窗体初始位置Y坐标，0x2FFF0000表示居中(SDL_WINDOWPOS_CENTERED)
#define INITIAL_POSY 0x2FFF0000
// 在这里定义窗口特性标志：0x00000020=可调整大小, 0x00002000=高DPI支持
#define WINDOW_FLAG (0x00000020 | 0x00002000)
// 是否开启垂直同步，0表示不启用垂直同步，1表示启用垂直同步
#define VSYNC_FLAG (0)

// **********************************************************************************************
#define DEFAULT_BTN_MS_INTERVAL (200)       // 默认按钮事件间隔时间，单位毫秒
#define DEFAULT_BTN_REPEAT_MS_INTERVAL (50) // 默认按钮重复事件间隔时间，单位毫秒
#define DEFAULT_BTN_MS_REPEAT (50)          // 按钮自动重复的时间间隔，单位毫秒

enum class FontName {
    Asul_Bold,
    HarmonyOS_Sans_SC_Regular,
    HarmonyOS_Sans_SC_Thin,
    MapleMono_NF_CN_Regular,
    Muyao_Softbrush,
    Quando_Regular
};

FontName FontNameFromString(const char* s);
const char* FontNameToString(FontName font);

class ConstDef {
public:
    // 路径定义
    static const fs::path workforldPath;  // 工作目录路径
    static const fs::path pathPrefix;     // 资源路径前缀

    static const std::unordered_map<FontName, std::string> fontFiles;

    // CR20261121001：标准加载器默认递归深度上限（可配置 1..64）
    static constexpr int MAX_PARSE_DEPTH = 8;
    // ListView 行/列前置槽内缩（槽尺寸 = 行高/表头高 - 2×inset）
    static constexpr float LIST_ICON_SLOT_INSET = 4.0f;

    // 缺省彩色定义
    static const SColor DEFAULT_DISABLED_COLOR;
    static const SColor DEFAULT_NORMAL_COLOR;
    static const SColor DEFAULT_HOVER_COLOR;
    static const SColor DEFAULT_DOWN_COLOR;

    static const SColor DEFAULT_BORDER_DISABLED_COLOR;
    static const SColor DEFAULT_BORDER_NORMAL_COLOR;
    static const SColor DEFAULT_BORDER_HOVER_COLOR;
    static const SColor DEFAULT_BORDER_DOWN_COLOR;

    static const SColor DEFAULT_TEXT_DISABLED_COLOR;
    static const SColor DEFAULT_TEXT_NORMAL_COLOR;
    static const SColor DEFAULT_TEXT_HOVER_COLOR;
    static const SColor DEFAULT_TEXT_DOWN_COLOR;

    // CR20261215003：placeholder 默认灰与 alpha 缩放常量
    static const SColor DEFAULT_PLACEHOLDER_COLOR;
    static constexpr int PLACEHOLDER_ALPHA_PERCENT = 55;
    static constexpr int PLACEHOLDER_ALPHA_DENOMINATOR = 100;

    static const SColor DEFAULT_TEXT_SHADOW_DISABLED_COLOR;
    static const SColor DEFAULT_TEXT_SHADOW_NORMAL_COLOR;
    static const SColor DEFAULT_TEXT_SHADOW_HOVER_COLOR;
    static const SColor DEFAULT_TEXT_SHADOW_DOWN_COLOR;

    // 按钮相关常量
    static const float BUTTON_CAPTION_SIZE;
    static const float LIST_HIGHLIGHT_OVERLAY_ALPHA;   // P0-63①：cell bg 行 hover/选中高亮叠加 alpha
    static const SColor BUTTON_NORMAL_COLOR;
    static const SColor BUTTON_HOVER_COLOR;
    static const SColor BUTTON_DOWN_COLOR;

    static const SColor BUTTON_NORMAL_TEXT_COLOR;
    static const SColor BUTTON_HOVER_TEXT_COLOR;
    static const SColor BUTTON_DOWN_TEXT_COLOR;

    // 文本标签相关常量
    static const Margin LABEL_CAPTION_MARGIN;

    // 菜单相关常量
    static const float MENU_BAR_HEIGHT;
    static const SColor MENU_BORDER_COLOR;
    static const SColor MENU_NORMAL_COLOR;
    static const SColor MENU_HOVER_COLOR;
    static const SColor MENU_DOWN_COLOR;
    static const SColor MENU_DISABLED_COLOR;
    static const SColor MENU_TEXT_NORMAL_COLOR;
    static const SColor MENU_TEXT_HOVER_COLOR;
    static const SColor MENU_TEXT_DOWN_COLOR;
    static const SColor MENU_TEXT_DISABLED_COLOR;
    static const float MENU_MAIN_MENU_HEIGHT;
    static const float MENU_TEXT_SIZE;

    static const Margin MENU_ITEM_MARGIN;
    static const Margin MENU_CAPTION_MARGIN;
    static const float MENU_SEPARATOR_HEIGHT;   // 横向菜单分隔符高度
    static const float MENU_SEPARATOR_WIDTH;    // 竖向菜单分隔符宽度

    // 窗口相关常量
    static const float WINDOW_TITLE_HEIGHT;

    // 字体相关常量
    static const float FONT_MARGIN;

    // 滚动条相关常量
    static const float SCROLLBAR_WIDTH;
    static const float SCROLLBAR_MIN_THUMB_SIZE;
    static const SColor SCROLLBAR_TRACK_COLOR;
    static const SColor SCROLLBAR_THUMB_COLOR;
    static const SColor SCROLLBAR_THUMB_HOVER_COLOR;
    static const SColor SCROLLBAR_THUMB_PRESSED_COLOR;

    // 编辑框相关常量
    static const float EDITBOX_DEFAULT_HEIGHT;
    static const float EDITBOX_BORDER_WIDTH;
    static const float EDITBOX_PADDING;
    static const float EDITBOX_CURSOR_WIDTH;
    static const int32_t EDITBOX_CURSOR_BLINK_INTERVAL;
    static const SColor EDITBOX_SELECTION_COLOR;
    static const char EDITBOX_DEFAULT_PASSWORD_CHAR;

    // 复选框相关常量
    static const float BOX_PEN_WIDTH;
    static const float MARK_PEN_WIDTH;
    static const Margin CHECKBOX_MARGIN;
    static const float CHECKBOX_SIZE_RATIO;
    static const Margin CHECKBOX_BOX_MARGIN;
    static const float CHECKBOX_DEFAULT_CAPTION_SIZE;
    static const SColor CHECKBOX_CHECK_COLOR;
    static const SColor CHECKBOX_CROSS_COLOR;
    static const SColor CHECKBOX_INDETERMINATE_COLOR;

    // 进度条相关常量
    static const float PROGRESSBAR_DEFAULT_HEIGHT;
    static const float PROGRESSBAR_MIN_HEIGHT;
    static const SColor PROGRESSBAR_DEFAULT_PROGRESS_COLOR;
    static const SColor PROGRESSBAR_DEFAULT_BACKGROUND_COLOR;
    static const float PROGRESSBAR_DEFAULT_ANIMATION_SPEED;
    static const SColor PROGRESSBAR_PROGRESS_COLOR;
    static const SColor PROGRESSBAR_BACKGROUND_COLOR;
    static const SColor PROGRESSBAR_TEXT_COLOR;
    static const float PROGRESSBAR_ANIMATION_SPEED;
    static const float PROGRESSBAR_DEFAULT_FONT_SIZE;
    static const float PROGRESSBAR_TEXT_MARGIN;

    // 滑块相关常量
    static const float SLIDER_TRACK_THICKNESS;
    static const float SLIDER_THUMB_SIZE;
    static const SColor SLIDER_TRACK_COLOR;
    static const SColor SLIDER_TRACK_FILL_COLOR;
    static const SColor SLIDER_THUMB_COLOR;
    static const SColor SLIDER_THUMB_BORDER_COLOR;
    static const SColor SLIDER_THUMB_HOVER_COLOR;
    static const SColor SLIDER_LABEL_COLOR;
    static const float SLIDER_TICK_INTERVAL;
    static const float SLIDER_TICK_LENGTH;
    static const SColor SLIDER_TICK_COLOR;

    // ComboBox 相关常量
    static const int     COMBOBOX_DEFAULT_MAX_VISIBLE_ITEMS;
    static const float   COMBOBOX_DEFAULT_ITEM_HEIGHT;
    static const float   COMBOBOX_DEFAULT_ARROW_WIDTH;
    static const float   COMBOBOX_DROPDOWN_OFFSET;
    static const float   COMBOBOX_LIST_PADDING;
    static const float   COMBOBOX_ARROW_WIDTH_RATIO;
    static const float   COMBOBOX_ARROW_HEIGHT_RATIO;
    static const float   COMBOBOX_ARROW_MARGIN;
    static const int     COMBOBOX_DEFAULT_FONT_SIZE;
    static const SColor  COMBOBOX_DEFAULT_ARROW_COLOR;
    static const SColor  COMBOBOX_DEFAULT_ARROW_HOVER_COLOR;
    static const SColor  COMBOBOX_DEFAULT_ITEM_SELECTED_COLOR;
    static const SColor  COMBOBOX_DEFAULT_ITEM_HOVER_COLOR;
    static const SColor  COMBOBOX_DEFAULT_ITEM_DISABLED_COLOR;
    static const SColor  COMBOBOX_DEFAULT_LIST_BG_COLOR;
    static const SColor  COMBOBOX_DEFAULT_LIST_BORDER_COLOR;

    // ColorPicker 相关常量
    static const float COLORPICKER_SWATCH_SIZE;
    static const float COLORPICKER_HEX_GAP;
    static const int   COLORPICKER_HEX_FONT_SIZE;
    static const float COLORPICKER_POPUP_WIDTH;
    static const float COLORPICKER_POPUP_HEIGHT;
    static const float COLORPICKER_POPUP_PADDING;
    static const float COLORPICKER_SLIDER_LABEL_W;
    static const float COLORPICKER_HEX_HASH_W;
    static const SColor COLORPICKER_POPUP_BG;
    static const SColor COLORPICKER_POPUP_BORDER;
    static const SColor COLORPICKER_SHADOW_COLOR;
    static const int   COLORPICKER_PRESET_COLS;
    static const int   COLORPICKER_PRESET_ROWS;
    static const float COLORPICKER_PRESET_CELL_W;
    static const float COLORPICKER_PRESET_CELL_H;
    static const float COLORPICKER_PRESET_GAP;
    static const SColor COLORPICKER_PRESET_SELECTED;
    static const SColor COLORPICKER_PRESET_NORMAL;
    static const float COLORPICKER_HEX_INPUT_H;
    static const float COLORPICKER_SLIDER_H;
    static const float COLORPICKER_SLIDER_GAP;
    static const float COLORPICKER_BTN_W;
    static const float COLORPICKER_BTN_H;
    static const float COLORPICKER_BTN_GAP;
    static const std::vector<SColor> COLORPICKER_DEFAULT_PRESETS;

    // NumericUpDown
    static const float NUMERICUPDOWN_BUTTON_WIDTH;
    static const float NUMERICUPDOWN_MIN_WIDTH_PADDING;
    static const float NUMERICUPDOWN_TRIANGLE_HEIGHT_RATIO;
    static const float NUMERICUPDOWN_TRIANGLE_WIDTH_RATIO;
    static const float NUMERICUPDOWN_ARROW_GAP;
    static const int   NUMERICUPDOWN_FONT_SIZE;
    static const int   NUMERICUPDOWN_DECIMALS_MAX;
    static const double NUMERICUPDOWN_REPEAT_DELAY_SEC;
    static const double NUMERICUPDOWN_REPEAT_INTERVAL_SEC;
    static const double NUMERICUPDOWN_DEFAULT_STEP;
    static const double NUMERICUPDOWN_DEFAULT_PAGESTEP;
    static const int    NUMERICUPDOWN_DEFAULT_DECIMALS;
    static const SColor NUMERICUPDOWN_BG_COLOR;
    static const SColor NUMERICUPDOWN_ARROW_BG;
    static const SColor NUMERICUPDOWN_ARROW_BG_HOVER;
    static const SColor NUMERICUPDOWN_ARROW_BG_PRESS;
    static const SColor NUMERICUPDOWN_SEPARATOR_COLOR;
    static const SColor NUMERICUPDOWN_ARROW_COLOR;
    static const SColor NUMERICUPDOWN_ARROW_HOVER_COLOR;
    static const SColor NUMERICUPDOWN_ARROW_PRESS_COLOR;

    // Splitter
    static const float SPLITTER_THICKNESS_H;
    static const float SPLITTER_THICKNESS_V;
    static const float SPLITTER_MIN_SIZE_DEFAULT;
    static const SColor SPLITTER_COLOR_NORMAL;
    static const SColor SPLITTER_COLOR_HOVER;
    static const SColor SPLITTER_COLOR_DRAG;
    static const int    SPLITTER_DOUBLE_CLICK_MS;
    static const float  SPLITTER_KEY_STEP;
    static const float  SPLITTER_KEY_FINE_STEP;

    // TreeView
    static const float   TREEVIEW_INDENT_WIDTH;
    static const float   TREEVIEW_DEFAULT_ROW_HEIGHT;
    static const SColor  TREEVIEW_BG_COLOR;
    static const SColor  TREEVIEW_BORDER_COLOR;
    static const SColor  TREEVIEW_SELECTED_COLOR;
    static const SColor  TREEVIEW_HOVER_COLOR;
    static const SColor  TREEVIEW_TEXT_COLOR;
    static const int     TREEVIEW_SCROLL_STEP_LINES;
    // CR20261127005：label-wrap 多行文本行间距 / 文本块上下留白（逻辑 px）
    static const float   TREEVIEW_LABEL_LINE_GAP;
    static const float   TREEVIEW_LABEL_VPAD;

    // CR20261127004：实例级 Tooltip 默认值与视觉常量（逻辑 px）
    static const int     TOOLTIP_DELAY_MS;
    static const float   TOOLTIP_MAX_WIDTH;
    static const int     TOOLTIP_FONT_SIZE;
    static const float   TOOLTIP_PADDING_X;
    static const float   TOOLTIP_PADDING_Y;
    static const float   TOOLTIP_CORNER_RADIUS;
    static const float   TOOLTIP_OFFSET_X;
    static const float   TOOLTIP_OFFSET_Y;
    static const SColor  TOOLTIP_BG_COLOR;
    static const SColor  TOOLTIP_BORDER_COLOR;
    static const SColor  TOOLTIP_TEXT_COLOR;
};

#endif // ConstDefH