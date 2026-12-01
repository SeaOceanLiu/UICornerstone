// CR20261128001：Release Binding PropertyNames.h 常量编译探针。
// 必须使用 release/binding/include（CMake 目标额外 include 路径优先）。
#include <cstdio>

#include "PropertyNames.h"

int main() {
    static const char* const kProbe[] = {
        PropertyNames::kLabelWrap,
        PropertyNames::kLabelWrapMaxLines,
        PropertyNames::kThemeCatTooltip,
        PropertyNames::kTooltipThemeClass,
    };
    std::printf("release binding constants: %s %s %s %s\n",
                kProbe[0], kProbe[1], kProbe[2], kProbe[3]);
    return (kProbe[0] && kProbe[1] && kProbe[2] && kProbe[3]) ? 0 : 1;
}
