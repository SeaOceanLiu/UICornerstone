// CR20261213002：嵌套组件 parts 运行期重放存储（UIContext pimpl 内部定义）。
#ifndef NESTEDPARTSTORE_H
#define NESTEDPARTSTORE_H

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

class Control;
struct EmbeddedConfig;

struct NestedPartEntry {
    std::string path;
    std::string targetId;
    std::string schema;
    std::shared_ptr<const EmbeddedConfig> config;
    bool detached = false;
};

struct NestedComponentRoot {
    uint64_t rootKey = 0;
    uint64_t parentRootKey = 0;
    uint64_t outerRootKey = 0;
    std::string instanceId;
    std::string componentName;
    std::weak_ptr<Control> root;
    bool attached = true;
    uint64_t epoch = 0;
};

struct NestedPartStore {
    uint64_t nextRootKey = 1;
    bool building = false;
    bool processing = false;
    bool suppressDirty = false;
    bool autoFlush = true;
    uint64_t applied = 0;
    std::unordered_map<uint64_t, NestedComponentRoot> activeRoots;
    std::unordered_map<uint64_t, NestedComponentRoot> stagingRoots;
    std::unordered_map<uint64_t, std::vector<NestedPartEntry>> activeEntries;
    std::unordered_map<uint64_t, std::vector<NestedPartEntry>> stagingEntries;
    std::unordered_map<std::string,
        std::vector<std::pair<uint64_t, std::string>>> activeByTarget;
    std::unordered_map<Control*, uint64_t> rootByControl;
    std::unordered_set<uint64_t> dirty;
    std::unordered_set<std::string> warned;
};

#endif // NESTEDPARTSTORE_H
