#pragma once
// CR20261228001：核心内部包/映射表 JSON 字段键常量。
// 不加入 include/PropertyNames.h（避免扩大 LayoutValidator 的布局键全集）；
// ComponentValidation.{h,cpp} 自包含校验所需键常量、不依赖此头，便于 tools 独立构建。
#include "ComponentValidation.h"

namespace component_keys = ui_component_validation::keys;
