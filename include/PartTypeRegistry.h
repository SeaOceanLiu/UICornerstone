#pragma once
// CR20261214004：叶 part 类型/字段注册表（引擎侧从 docs/schema/part-types.json 构建期注入）。
#include <string>
#include <vector>
#include "ControlBase.h"

struct PartFieldSpec {
    std::string path;
    std::string type;      // string/integer/number/boolean/color/char
    std::string typeRef;   // 例如 #/$defs/colors-full
    std::string runtimeKey;// JSON 路径对应的运行时键（空 = 同名）
    std::vector<std::string> enumValues;
    int applyOrder = 0;
};

struct PartTypeSpec {
    std::string schema;
    ControlType controlType = ControlType::None;
    bool root = false;
    bool child = false;
    bool propertyMap = false;
    std::vector<PartFieldSpec> fields;
    std::string doc;
};

namespace PartTypeRegistry {
const std::vector<PartTypeSpec>& types();
const PartTypeSpec* find(const std::string& schema);
bool hasField(const PartTypeSpec& spec, const std::string& path);
const PartFieldSpec* fieldFor(const PartTypeSpec& spec, const std::string& path);
ControlType controlTypeForSchema(const std::string& schema);
// 表自检：version、重复 schema/字段、typeRef 合法性、字段 type 合法性。
bool selfCheck(std::string* err = nullptr);
} // namespace PartTypeRegistry
