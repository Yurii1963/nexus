#pragma once
#include <cassert>
#include <cstdint>
#include <memory>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nx {

/// Сущность: младшие 24 бита — индекс, старшие 8 — поколение (устаревшие ссылки не «оживают»).
using Entity = std::uint32_t;
constexpr Entity kNullEntity = 0xFFFFFFFFu;
inline std::uint32_t entityIndex(Entity e) { return e & 0xFFFFFFu; }

class Registry {
    struct PoolBase { virtual ~PoolBase() = default; virtual void remove(Entity e) = 0; virtual bool has(Entity e) const = 0; };
    template <class T> struct Pool : PoolBase {
        std::vector<std::uint32_t> sparse;   // индекс сущности → позиция в dense (+1; 0 — нет)
        std::vector<Entity> entities;
        std::vector<T> data;
        bool has(Entity e) const override { const auto i = entityIndex(e); return i < sparse.size() && sparse[i] && entities[sparse[i] - 1] == e; }
        void remove(Entity e) override {
            if (!has(e)) return;
            const auto pos = sparse[entityIndex(e)] - 1, last = std::uint32_t(entities.size() - 1);
            if (pos != last) { entities[pos] = entities[last]; data[pos] = std::move(data[last]); sparse[entityIndex(entities[pos])] = pos + 1; }
            entities.pop_back(); data.pop_back(); sparse[entityIndex(e)] = 0;
        }
    };
    template <class T> Pool<T>* pool() const {
        auto it = pools_.find(std::type_index(typeid(T)));
        return it == pools_.end() ? nullptr : static_cast<Pool<T>*>(it->second.get());
    }
    template <class T> Pool<T>& poolOrCreate() {
        auto& p = pools_[std::type_index(typeid(T))];
        if (!p) p = std::make_unique<Pool<T>>();
        return *static_cast<Pool<T>*>(p.get());
    }
public:
    Entity create() {
        std::uint32_t idx;
        if (!free_.empty()) { idx = free_.back(); free_.pop_back(); }
        else { idx = std::uint32_t(gen_.size()); gen_.push_back(0); }
        return (std::uint32_t(gen_[idx]) << 24) | idx;
    }
    bool alive(Entity e) const { const auto i = entityIndex(e); return e != kNullEntity && i < gen_.size() && gen_[i] == (e >> 24); }
    void destroy(Entity e) {
        if (!alive(e)) return;
        for (auto& kv : pools_) kv.second->remove(e);
        const auto i = entityIndex(e);
        gen_[i] = std::uint8_t(gen_[i] + 1);
        free_.push_back(i);
        ++destroyed_;
    }
    template <class T, class... A> T& add(Entity e, A&&... a) {
        assert(alive(e));
        auto& p = poolOrCreate<T>();
        const auto i = entityIndex(e);
        if (p.sparse.size() <= i) p.sparse.resize(i + 1, 0);
        if (p.has(e)) { p.data[p.sparse[i] - 1] = T{std::forward<A>(a)...}; return p.data[p.sparse[i] - 1]; }
        p.entities.push_back(e); p.data.push_back(T{std::forward<A>(a)...});
        p.sparse[i] = std::uint32_t(p.entities.size());
        return p.data.back();
    }
    template <class T> bool has(Entity e) const { auto* p = pool<T>(); return p && p->has(e); }
    template <class T> T* get(Entity e) { auto* p = pool<T>(); return p && p->has(e) ? &p->data[p->sparse[entityIndex(e)] - 1] : nullptr; }
    template <class T> void remove(Entity e) { if (auto* p = pool<T>()) p->remove(e); }
    template <class T> std::size_t count() const { auto* p = pool<T>(); return p ? p->entities.size() : 0; }
    std::size_t aliveCount() const { return gen_.size() - free_.size(); }

    /// Обход всех сущностей, у которых есть все компоненты T... Безопасно создавать/удалять сущности внутри fn.
    template <class First, class... Rest, class Fn> void each(Fn&& fn) {
        auto* p = pool<First>();
        if (!p) return;
        const std::vector<Entity> snapshot = p->entities;
        for (Entity e : snapshot) {
            if (!alive(e) || !has<First>(e) || !(has<Rest>(e) && ...)) continue;
            fn(e, *get<First>(e), *get<Rest>(e)...);
        }
    }
private:
    std::unordered_map<std::type_index, std::unique_ptr<PoolBase>> pools_;
    std::vector<std::uint8_t> gen_;
    std::vector<std::uint32_t> free_;
    std::size_t destroyed_ = 0;
};

}  // namespace nx
