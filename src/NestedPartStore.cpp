// CR20261213002：嵌套组件 parts 运行期重放实现。
#include "UIContext.h"
#include "NestedPartStore.h"
#include "EmbeddedConfig.h"
#include "ControlBase.h"
#include "PlatformUtils.h"

#include <algorithm>

namespace {

std::string controlId(UIContext* ctx, Control* ctl) {
    if (!ctx || !ctl) return {};
    if (auto* impl = dynamic_cast<ControlImpl*>(ctl)) {
        const std::string& id = impl->getJsonId();
        if (!id.empty()) return id;
    }
    for (const auto& pair : ctx->controlsById)
        if (pair.second == reinterpret_cast<UIControlHandle>(ctl)) return pair.first;
    return {};
}

bool inSubtree(Control* root, Control* target) {
    if (!root || !target) return false;
    if (root == target) return true;
    auto* impl = dynamic_cast<ControlImpl*>(root);
    if (!impl) return false;
    for (const auto& child : impl->getChildren())
        if (inSubtree(child.get(), target)) return true;
    return false;
}

void warn(NestedPartStore& store, uint64_t rootKey, const std::string& path,
          const std::string& reason) {
    const std::string key = std::to_string(rootKey) + "|" + path + "|" + reason;
    if (store.warned.insert(key).second)
        Platform::Log("CR20261213002 nested parts [root=%llu path=%s]: %s",
                      (unsigned long long)rootKey, path.c_str(), reason.c_str());
}

void markDirty(NestedPartStore& store, uint64_t rootKey) {
    if (store.suppressDirty) return;
    auto it = store.activeRoots.find(rootKey);
    if (it == store.activeRoots.end()) return;
    ++it->second.epoch;
    store.dirty.insert(rootKey);
}

void addEntry(NestedPartStore& store, uint64_t rootKey, const NestedPartEntry& entry) {
    auto& vec = store.activeEntries[rootKey];
    for (auto& old : vec) {
        if (old.path == entry.path) {
            auto bt = store.activeByTarget.find(old.targetId);
            if (bt != store.activeByTarget.end()) {
                auto& refs = bt->second;
                refs.erase(std::remove_if(refs.begin(), refs.end(),
                    [&](const std::pair<uint64_t, std::string>& r) {
                        return r.first == rootKey && r.second == old.path;
                    }), refs.end());
                if (refs.empty()) store.activeByTarget.erase(bt);
            }
            old = entry;
            store.activeByTarget[entry.targetId].push_back({rootKey, entry.path});
            return;
        }
    }
    vec.push_back(entry);
    store.activeByTarget[entry.targetId].push_back({rootKey, entry.path});
}

void removeRootEntries(NestedPartStore& store, uint64_t rootKey) {
    auto it = store.activeEntries.find(rootKey);
    if (it != store.activeEntries.end()) {
        for (const auto& e : it->second) {
            auto bt = store.activeByTarget.find(e.targetId);
            if (bt == store.activeByTarget.end()) continue;
            auto& refs = bt->second;
            refs.erase(std::remove_if(refs.begin(), refs.end(),
                [&](const std::pair<uint64_t, std::string>& ref) {
                    return ref.first == rootKey && ref.second == e.path;
                }), refs.end());
            if (refs.empty()) store.activeByTarget.erase(bt);
        }
        store.activeEntries.erase(it);
    }
    auto rit = store.activeRoots.find(rootKey);
    if (rit != store.activeRoots.end()) {
        if (auto sp = rit->second.root.lock()) store.rootByControl.erase(sp.get());
        store.activeRoots.erase(rit);
    }
    store.dirty.erase(rootKey);
}

} // namespace

uint64_t UIContext::allocateNestedRootKey() {
    if (!nestedPartStore) nestedPartStore = std::make_unique<NestedPartStore>();
    return nestedPartStore->nextRootKey++;
}

void UIContext::beginNestedPartBuild() {
    if (!nestedPartStore) nestedPartStore = std::make_unique<NestedPartStore>();
    nestedPartStore->stagingRoots.clear();
    nestedPartStore->stagingEntries.clear();
    nestedPartStore->building = true;
}

void UIContext::abortNestedPartBuild() {
    if (!nestedPartStore) return;
    nestedPartStore->stagingRoots.clear();
    nestedPartStore->stagingEntries.clear();
    nestedPartStore->building = false;
}

void UIContext::commitNestedPartBuild() {
    if (!nestedPartStore) return;
    auto& store = *nestedPartStore;
    if (!store.building) return;
    for (auto& pair : store.stagingRoots) {
        store.activeRoots[pair.first] = pair.second;
        if (auto sp = pair.second.root.lock()) store.rootByControl[sp.get()] = pair.first;
    }
    for (auto& pair : store.stagingEntries) {
        for (const auto& e : pair.second) {
            bool duplicate = false;
            auto bt = store.activeByTarget.find(e.targetId);
            if (bt != store.activeByTarget.end()) {
                for (const auto& ref : bt->second) {
                    if (ref.first != pair.first || ref.second != e.path) {
                        duplicate = true;
                        break;
                    }
                }
            }
            if (duplicate) {
                warn(store, pair.first, e.path, "duplicate targetId from different PathKey; rejected");
                continue;
            }
            addEntry(store, pair.first, e);
        }
    }
    store.stagingRoots.clear();
    store.stagingEntries.clear();
    store.building = false;
    for (const auto& pair : store.activeRoots) markDirty(store, pair.first);
}

void UIContext::releaseNestedPartActive() {
    if (!nestedPartStore) return;
    auto& store = *nestedPartStore;
    store.activeRoots.clear();
    store.activeEntries.clear();
    store.activeByTarget.clear();
    store.rootByControl.clear();
    store.dirty.clear();
    store.warned.clear();
}

void UIContext::registerNestedComponentRoot(
    uint64_t rootKey, const std::string& instanceId, const std::string& componentName,
    const std::shared_ptr<Control>& root, uint64_t parentRootKey, uint64_t outerRootKey) {
    if (!rootKey || !root) return;
    if (!nestedPartStore) nestedPartStore = std::make_unique<NestedPartStore>();
    NestedComponentRoot marker;
    marker.rootKey = rootKey;
    marker.parentRootKey = parentRootKey;
    marker.outerRootKey = outerRootKey ? outerRootKey : rootKey;
    marker.instanceId = instanceId;
    marker.componentName = componentName;
    marker.root = root;
    if (nestedPartStore->building) {
        nestedPartStore->stagingRoots[rootKey] = std::move(marker);
    } else {
        nestedPartStore->activeRoots[rootKey] = std::move(marker);
        nestedPartStore->rootByControl[root.get()] = rootKey;
        markDirty(*nestedPartStore, rootKey);
    }
}

void UIContext::stageNestedPartEntry(
    uint64_t outerRootKey, const std::string& canonicalPath, const std::string& targetId,
    const std::shared_ptr<const EmbeddedConfig>& config) {
    if (!outerRootKey || !config) return;
    if (!nestedPartStore) nestedPartStore = std::make_unique<NestedPartStore>();
    NestedPartEntry entry;
    entry.path = canonicalPath;
    entry.targetId = targetId;
    entry.schema = config->schema;
    entry.config = config;
    if (nestedPartStore->building) {
        auto& vec = nestedPartStore->stagingEntries[outerRootKey];
        for (auto& old : vec)
            if (old.path == canonicalPath) { old = entry; return; }
        vec.push_back(entry);
    } else {
        addEntry(*nestedPartStore, outerRootKey, entry);
        markDirty(*nestedPartStore, outerRootKey);
    }
}

void UIContext::markNestedPartDirty(uint64_t rootKey) {
    if (nestedPartStore) markDirty(*nestedPartStore, rootKey);
}

void UIContext::onControlCreated(Control* ctl) {
    if (!ctl || !nestedPartStore || nestedPartStore->building || nestedPartStore->processing) return;
    auto& store = *nestedPartStore;
    auto rit = store.rootByControl.find(ctl);
    if (rit != store.rootByControl.end()) {
        auto it = store.activeRoots.find(rit->second);
        if (it != store.activeRoots.end()) markDirty(store, it->second.outerRootKey);
    }
    auto bt = store.activeByTarget.find(controlId(this, ctl));
    if (bt == store.activeByTarget.end()) return;
    for (const auto& ref : bt->second) markDirty(store, ref.first);
}

void UIContext::onControlDestroyed(Control* ctl) {
    if (!ctl || !nestedPartStore || nestedPartStore->building) return;
    auto& store = *nestedPartStore;
    // P1-2：processing 期间仍执行清理，只抑制 markDirty，避免 stale marker/entry。
    const bool saveSuppress = store.suppressDirty;
    store.suppressDirty = store.processing;
    auto rit = store.rootByControl.find(ctl);
    if (rit != store.rootByControl.end()) {
        const uint64_t key = rit->second;
        auto rootIt = store.activeRoots.find(key);
        if (rootIt != store.activeRoots.end() && rootIt->second.outerRootKey == key) {
            std::vector<uint64_t> remove;
            for (const auto& pair : store.activeRoots)
                if (pair.second.outerRootKey == key) remove.push_back(pair.first);
            for (uint64_t k : remove) removeRootEntries(store, k);
        } else {
            uint64_t outer = rootIt != store.activeRoots.end() ? rootIt->second.outerRootKey : 0;
            std::vector<uint64_t> remove{key};
            for (size_t i = 0; i < remove.size(); ++i)
                for (const auto& pair : store.activeRoots)
                    if (pair.second.parentRootKey == remove[i]) remove.push_back(pair.first);
            for (uint64_t k : remove) {
                auto it = store.activeRoots.find(k);
                if (it != store.activeRoots.end()) {
                    if (auto sp = it->second.root.lock()) store.rootByControl.erase(sp.get());
                    store.activeRoots.erase(it);
                }
            }
            if (outer) markDirty(store, outer);
        }
    }
    store.rootByControl.erase(ctl);
    const std::string id = controlId(this, ctl);
    auto bt = store.activeByTarget.find(id);
    if (bt != store.activeByTarget.end()) {
        for (const auto& ref : bt->second) {
            auto eit = store.activeEntries.find(ref.first);
            if (eit == store.activeEntries.end()) continue;
            for (auto& e : eit->second) {
                if (e.path != ref.second) continue;
                auto tit = controlsById.find(e.targetId);
                if (tit == controlsById.end() || tit->second != reinterpret_cast<UIControlHandle>(ctl))
                    continue;
                e.detached = true;
                markDirty(store, ref.first);
            }
        }
    }
    for (auto it = controlsById.begin(); it != controlsById.end();) {
        if (it->second == reinterpret_cast<UIControlHandle>(ctl)) it = controlsById.erase(it);
        else ++it;
    }
    store.suppressDirty = saveSuppress;
}

void UIContext::onControlAttached(Control* ctl) {
    if (!ctl || !nestedPartStore || nestedPartStore->building || nestedPartStore->processing) return;
    auto& store = *nestedPartStore;
    auto rit = store.rootByControl.find(ctl);
    if (rit != store.rootByControl.end()) {
        auto it = store.activeRoots.find(rit->second);
        if (it != store.activeRoots.end()) {
            it->second.attached = true;
            markDirty(store, it->second.outerRootKey);
        }
    }
    auto bt = store.activeByTarget.find(controlId(this, ctl));
    if (bt != store.activeByTarget.end()) {
        for (const auto& ref : bt->second) {
            auto eit = store.activeEntries.find(ref.first);
            if (eit == store.activeEntries.end()) continue;
            for (auto& e : eit->second) {
                if (e.path != ref.second) continue;
                auto tit = controlsById.find(e.targetId);
                if (tit == controlsById.end() || tit->second != reinterpret_cast<UIControlHandle>(ctl))
                    continue;
                e.detached = false;
                markDirty(store, ref.first);
            }
        }
    }
    // 父容器 attach：恢复子树内所有 target entry。
    for (auto& pair : store.activeEntries) {
        for (auto& e : pair.second) {
            auto tit = controlsById.find(e.targetId);
            if (tit == controlsById.end() || !tit->second) continue;
            if (inSubtree(ctl, static_cast<Control*>(tit->second))) {
                if (e.detached) { e.detached = false; markDirty(store, pair.first); }
            }
        }
    }
}

void UIContext::onControlDetached(Control* ctl) {
    if (!ctl || !nestedPartStore || nestedPartStore->building || nestedPartStore->processing) return;
    auto& store = *nestedPartStore;
    auto rit = store.rootByControl.find(ctl);
    if (rit != store.rootByControl.end()) {
        auto it = store.activeRoots.find(rit->second);
        if (it != store.activeRoots.end()) {
            it->second.attached = false;
            markDirty(store, it->second.outerRootKey);
        }
    }
    auto bt = store.activeByTarget.find(controlId(this, ctl));
    if (bt != store.activeByTarget.end()) {
        for (const auto& ref : bt->second) {
            auto eit = store.activeEntries.find(ref.first);
            if (eit == store.activeEntries.end()) continue;
            for (auto& e : eit->second) {
                if (e.path != ref.second) continue;
                auto tit = controlsById.find(e.targetId);
                if (tit == controlsById.end() || tit->second != reinterpret_cast<UIControlHandle>(ctl))
                    continue;
                e.detached = true;
                markDirty(store, ref.first);
            }
        }
    }
    // 父容器 detach：标记子树内所有 target entry。
    for (auto& pair : store.activeEntries) {
        for (auto& e : pair.second) {
            auto tit = controlsById.find(e.targetId);
            if (tit == controlsById.end() || !tit->second) continue;
            if (inSubtree(ctl, static_cast<Control*>(tit->second))) {
                if (!e.detached) { e.detached = true; markDirty(store, pair.first); }
            }
        }
    }
}

void UIContext::onControlIdChanged(Control* ctl, const std::string& oldId,
                                   const std::string& newId) {
    if (!ctl || !nestedPartStore || nestedPartStore->building || nestedPartStore->processing) return;
    auto& store = *nestedPartStore;
    auto rit = store.rootByControl.find(ctl);
    if (rit != store.rootByControl.end()) {
        auto it = store.activeRoots.find(rit->second);
        if (it != store.activeRoots.end()) it->second.instanceId = newId;
    }
    if (!oldId.empty() && !newId.empty() && oldId != newId && embeddedConfigStore) {
        for (auto& hostPair : embeddedConfigStore->configs) {
            for (auto& partPair : hostPair.second) {
                auto cfg = partPair.second;
                if (!cfg || cfg->id != oldId) continue;
                auto clone = std::make_shared<EmbeddedConfig>(*cfg);
                clone->id = newId;
                partPair.second = clone;
            }
        }
    }
    auto targetAttached = [&](Control* c) -> bool {
        for (const auto& rp : store.activeRoots) {
            if (!rp.second.attached) continue;
            auto root = rp.second.root.lock();
            if (root && inSubtree(root.get(), c)) return true;
        }
        return false;
    };
    auto clearDetachedFor = [&](const std::string& id) {
        auto it = store.activeByTarget.find(id);
        if (it == store.activeByTarget.end()) return;
        for (const auto& ref : it->second) {
            auto eit = store.activeEntries.find(ref.first);
            if (eit == store.activeEntries.end()) continue;
            for (auto& e : eit->second) {
                if (e.path != ref.second || e.targetId != id) continue;
                if (e.detached && targetAttached(ctl)) e.detached = false;
                markDirty(store, ref.first);
            }
        }
    };
    if (oldId.empty()) {
        if (!newId.empty()) clearDetachedFor(newId);
        return;
    }
    if (oldId == newId) {
        clearDetachedFor(newId);
        return;
    }
    auto bt = store.activeByTarget.find(oldId);
    if (bt == store.activeByTarget.end()) return;
    if (newId.empty() || (controlsById.count(newId) &&
        controlsById[newId] != reinterpret_cast<UIControlHandle>(ctl))) {
        warn(store, bt->second.empty() ? 0 : bt->second.front().first, oldId,
             "target id change conflict/empty; entry kept");
        return;
    }
    auto refs = bt->second;
    for (const auto& ref : refs) {
        auto eit = store.activeEntries.find(ref.first);
        if (eit == store.activeEntries.end()) continue;
        for (auto& e : eit->second) {
            if (e.path != ref.second || e.targetId != oldId) continue;
            e.targetId = newId;
            if (e.detached && targetAttached(ctl)) e.detached = false;
            if (e.config) {
                auto clone = std::make_shared<EmbeddedConfig>(*e.config);
                clone->id = newId;
                e.config = clone;
            }
            markDirty(store, ref.first);
        }
    }
    auto& nr = store.activeByTarget[newId];
    for (const auto& ref : refs) {
        bool found = false;
        for (const auto& n : nr)
            if (n.first == ref.first && n.second == ref.second) { found = true; break; }
        if (!found) nr.push_back(ref);
    }
    store.activeByTarget.erase(oldId);
}

void UIContext::setNestedPartAutoFlush(bool enabled) {
    if (!nestedPartStore) nestedPartStore = std::make_unique<NestedPartStore>();
    nestedPartStore->autoFlush = enabled;
}

std::string UIContext::nestedPartDebugSnapshot() const {
    if (!nestedPartStore) return "nested{empty}";
    const auto& store = *nestedPartStore;
    size_t entries = 0, detached = 0, refs = 0;
    uint64_t epoch = 0;
    for (const auto& pair : store.activeEntries) {
        entries += pair.second.size();
        for (const auto& e : pair.second)
            if (e.detached) ++detached;
    }
    for (const auto& pair : store.activeByTarget) refs += pair.second.size();
    for (const auto& pair : store.activeRoots) epoch += pair.second.epoch;
    return "nested{roots=" + std::to_string(store.activeRoots.size()) +
        ",stagingRoots=" + std::to_string(store.stagingRoots.size()) +
        ",entries=" + std::to_string(entries) +
        ",refs=" + std::to_string(refs) +
        ",markers=" + std::to_string(store.rootByControl.size()) +
        ",epoch=" + std::to_string(epoch) +
        ",applied=" + std::to_string(store.applied) +
        ",detached=" + std::to_string(detached) +
        ",dirty=" + std::to_string(store.dirty.size()) +
        ",warned=" + std::to_string(store.warned.size()) +
        ",autoFlush=" + std::to_string((int)store.autoFlush) +
        ",building=" + std::to_string((int)store.building) +
        ",processing=" + std::to_string((int)store.processing) + "}";
}

void UIContext::flushNestedPartReapply(bool force) {
    if (!nestedPartStore) return;
    auto& store = *nestedPartStore;
    if ((!force && !store.autoFlush) || store.building || store.processing || store.dirty.empty()) return;
    struct ProcessingGuard {
        bool& flag;
        explicit ProcessingGuard(bool& f) : flag(f) { flag = true; }
        ~ProcessingGuard() { flag = false; }
    } processingGuard(store.processing);
    for (int pass = 0; pass < 8 && !store.dirty.empty(); ++pass) {
        auto roots = store.dirty;
        store.dirty.clear();
        for (uint64_t rootKey : roots) {
            auto rit = store.activeRoots.find(rootKey);
            if (rit == store.activeRoots.end()) continue;
            auto root = rit->second.root.lock();
            if (!root) { warn(store, rootKey, "", "component root expired"); continue; }
            if (!rit->second.attached) { warn(store, rootKey, "", "component root detached"); continue; }
            auto eit = store.activeEntries.find(rootKey);
            if (eit == store.activeEntries.end()) continue;
            auto entries = eit->second;
            for (auto& e : entries) {
                if (e.detached) { warn(store, rootKey, e.path, "target detached"); continue; }
                auto tit = controlsById.find(e.targetId);
                if (tit == controlsById.end() || !tit->second) {
                    warn(store, rootKey, e.path, "target missing");
                    continue;
                }
                Control* target = static_cast<Control*>(tit->second);
                if (!inSubtree(root.get(), target)) {
                    warn(store, rootKey, e.path, "target outside outer root");
                    continue;
                }
                bool applied = e.config && applyNestedPartConfig(root.get(), e.config, target);
                if (applied) ++store.applied;
                else warn(store, rootKey, e.path, "apply rejected");
            }
        }
    }
}
