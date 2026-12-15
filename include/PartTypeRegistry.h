#pragma once
// CR20261214004：叶 part 类型/字段注册表（引擎侧从 docs/schema/part-types.json 构建期注入）。
#include <string>
#include <vector>

struct PartFieldSpec {
    std::string path;
    std::string type;     // scalar type（与 typeRef 二选一）
    std::string typeRef;  // 例如 #/$defs/colors-full
};

struct PartTypeSpec {
    std::string schema;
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
// 表自检：version、重复 schema/字段、typeRef 合法性、字段 type 合法性。
bool selfCheck(std::string* err = nullptr);
} // namespace PartTypeRegistry
