# 测试用例规范

> 说明：完整测试体系、分层、运行命令与当前测试基线见 [`design/Testing_Design.md`](../Testing_Design.md)。

新控件或新功能的测试应包含以下三个层次，缺一不可：


| 层次              | 文件模式                             | 用途                                                                               | 验收标准                                          |
| ----------------- | ------------------------------------ | ---------------------------------------------------------------------------------- | ------------------------------------------------- |
| **标准 C++ 测试** | `test/test_xxxx.cpp`                 | 测试控件的 C++ 直接 API（Builder、setter、getter、回调）、UI 布局                  | SDL3 后端编译通过、运行无崩溃、所有功能可交互验证 |
| **集成测试**      | `test/test_fromsource_cabi.cpp` 追加 | 在 DLL 模式下的 fromsource 集成环境中验证控件的基本存在和交互                      | 三后端均能在 DLL 模式下创建控件并可见             |
| **C ABI 测试**    | `test/test_xxxx_cabi.cpp`            | 独立的 fromsource C ABI 测试文件，覆盖工厂函数、全部 C ABI setter/getter、事件回调 | SDL3 后端编译通过，控件可见可交互                 |

## C ABI 测试构建方式

C ABI 测试（`test_xxxx_cabi.cpp`）**必须使用 JSON 布局方式构建控件**，而非仅通过 C ABI 工厂函数直接创建。理由：

1. **LayoutParser 集成验证** — JSON 路径经过了 `parseControl` → `parseXxxx` → 属性解析 → 事件绑定的完整链路，确保 LayoutParser 对新控件的注册和解析正确。
2. **与 ComboBox 模式一致** — `test_combobox_cabi.cpp` 已使用 JSON 布局方式。
3. **运行时属性修改** — JSON 构建后，可在帧循环中通过 C ABI setter 修改运行时属性，验证 C ABI 函数的双向正确性。

```c
// ✓ 正确：使用 JSON 布局加载控件
const char* layoutJson = R"json({
    "version": "1.0",
    "controls": [
        {
            "type": "numeric-up-down",
            "id": "myNud",
            "rect": { "x": 20, "y": 80, "w": 200, "h": 26 },
            "value": 50,
            "range": { "min": 0, "max": 100 },
            ...
        }
    ]
})json";
uiLoadLayout(layoutJson);
void* nud = uiFindControl("myNud");
double v = uiGetNumericUpDownValue(nud);
```

```c
// ✗ 不推荐：仅通过工厂函数创建（不验证 LayoutParser）
UIControlHandle nud = UICornerstone_CreateNumericUpDown(10, 50, 120, 24);
```

## 测试脚本归档策略

1. 测试脚本（自动化回归脚本、批量运行脚本、数据准备/校验脚本等）统一归档在 `testing_scripts` 目录，不得散落在项目其他位置。
2. 应尽可能编写**可重复使用**的测试脚本（参数化输入、支持不同测试目标/后端/布局），避免一次性脚本。
3. 后续测试**优先通过修改这些测试脚本的适用性来完成测试**（复用已有脚本、调整参数与目标），而不是新建临时脚本；确需新建时也必须归档到 `testing_scripts` 并保持可重复使用。

## 执行顺序

1. 先实现**标准 C++ 测试**（单个控件、SDL3 后端），功能稳定后提交审核。
2. 审核通过后扩展 **test_fromsource_cabi.cpp 集成**（追加 ~20 行代码，验证 DLL 模式）。
3. 最后创建**独立的 `test_xxxx_cabi.cpp`**（完整覆盖 C ABI 接口）。
4. SFML/Raylib 后端的测试在 SDL3 确认通过后再启动。

## 自动化测试参数规范（所有测试强制）

所有 **标准 C++ 测试、集成测试（test_fromsource_cabi）、C ABI 测试** 必须支持命令行参数 `auto=<秒>` 实现无人值守自动化，且**参数必须支持任意顺序**（不限定位置）。无法识别的参数 WARN 提示后忽略，不得报错退出。

| 参数          | 语义                                                         | 要求             |
| ------------- | ------------------------------------------------------------ | ---------------- |
| `auto=<秒>`   | 无人值守自动退出：`auto=0`/缺省 = 人工模式（窗口驻留，关闭窗口退出）；`auto=N` = N 秒后超时自动退出 | 必须支持、任意顺序 |
| 其他参数      | 各测试专属（如 test_aniviewer 的 jsonc 路径、loop=/vsync=）  | 保持任意顺序     |

规则：

1. **标准 C++ 测试**：main 走 `TestRunMain<AppT>(argc, argv)`（test/TestInstance.h），其 `scheduleAutoQuit` 已统一实现任意顺序 `auto=<秒>` 解析（定时线程经 `UICornerstone_PushUIEvent` 投递 WINDOW_CLOSE 退出）。新标准测试必须保持此入口。
2. **CABI / 集成测试**：main 需 `int main(int argc, char* argv[])`，自行按任意顺序循环解析 `auto=<秒>`；窗口循环中达到秒数后退出（或经 PushUIEvent 投递 WINDOW_CLOSE）。无窗口循环的有限步骤逻辑测试也必须解析并接受该参数（不改变行为）。
3. **test_aniviewer 例外规则**：路径参数**不限定为第 1 个位置**——任何非 `key=` 键值且非纯 `0`/`1` 的参数视为 jsonc 路径（任意位置）；**未提供路径时使用缺省路径** `assets/animations/rotateBtn/rotateBtn.jsonc`（相对 exe 同目录解析）。
4. **样例程序**：`binding/samples/sample_*` 与标准测试统一支持 `auto=<秒>`（共享解析头 `binding/samples/auto_args.h`，计时起点为窗口/后端创建后的首帧，初始化耗时不计入），同时**必须支持**命令行参数 `backend=<后端名>`（sdl3/sfml/raylib，任意顺序）设定加载哪个后端，缺省 sdl3；未知参数 WARN 后忽略。自动模式下手动注入鼠标事件（点击/拖动）供 CI 回归，满时长干净退出（exit=0）。

**多实例渲染能力约定（强制）**：多窗口/多实例视觉测试（`test_multiinstance_visual_cabi`、`test_multi_instance_cabi`、`sample_cpp_multiinstance`）在渲染第二个实例前**必须查询后端能力位** `UICornerstone_GetBackendCapabilities`，仅当 `UICORN_BACKEND_CAP_MULTI_WINDOW` 存在时才对其渲染/交换；否则该实例为 headless（无窗口），渲染会串扰到主实例窗口（raylib 单窗口架构，见 BackendAbstraction_Design.md §20）。非 MULTI_WINDOW 后端下渲染冒烟断言弱化为 SKIP（打印 SKIP 即通过），其余断言不受影响。测试头部打印后端能力信息，方便人工模式识别单窗口限制。

## C ABI 测试常见陷阱

### 属性名不匹配

C ABI Setter/Getter 使用属性名字符串，与 C++ 内部属性常量必须一致：


| 问题                | 错误用法                          | 正确用法                                  |
| ------------------- | --------------------------------- | ----------------------------------------- |
| 对 Label 设文字内容 | `uiSetString(lbl, "text", ...)`   | `uiSetString(lbl, "caption", ...)`        |
| 对 WinFrame 设标题  | `uiSetString(wf, "caption", ...)` | `uiSetString(wf, "title", ...)`           |
| 读取 Splitter 比例  | `uiGetFloat(sp, "value", &r)`     | `uiGetFloat(sp, "ratio", &r)` — 两者均可 |

**规则**：Label/Button/MenuItem 用 `"caption"`，EditBox/TextArea 用 `"text"`，WinFrame 用 `"title"`。

### Getter/Setter 不对称

`setFloatProperty("ratio")` 已实现但 `getFloatProperty("ratio")` 缺失，导致 C ABI 写成功、读失败。**每次添加 setter 时必须同时实现 getter**。

### void* userData 的读写

TreeView JSON 加载将 `"userData"` 存为 `new std::string(...)` → `void*`，C ABI 回调中**必须用 `GetPtr("selected-user-data")` 获取 `void*` 再转回 `std::string*`**，不可用 `GetString`。

### 子控件遮挡阻断事件分发

`ControlImpl::handleEvent` 中位置类事件（MouseDown/Up）**逆序遍历子控件**，并做遮挡检查：若上层同辈控件覆盖了点击位置，下层控件被跳过。因此在 WinFrame 中将 Label 放在关闭按钮附近时，Label 的 `(x, y, w, h)` 不得覆盖关闭按钮区域（y < 标题栏高度 30px 且 x 在右上角范围）。
