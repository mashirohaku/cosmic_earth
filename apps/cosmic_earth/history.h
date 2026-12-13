#pragma once
#include <cstddef>
#include <string>
#include <vector>
#include <utility>

struct CosmicEvent {
    std::string id, kind, grade;
    float ra = 0, dec = 0, probability = -1;
    int rarity = -1;
    bool has_position = false, retracted = false;
};

class CosmicHistory {
public:
    static constexpr std::size_t capacity = 10;
    std::size_t size() const { return events_.size(); }
    const CosmicEvent& at(std::size_t i) const { return events_.at(i); }
    std::size_t find(const std::string& kind, const std::string& id) const {
        for (std::size_t i = 0; i < events_.size(); ++i)
            if (events_[i].kind == kind && events_[i].id == id) return i;
        return events_.size();
    }
    std::size_t upsert(CosmicEvent event) {
        auto pos = find(event.kind, event.id);
        if (pos < events_.size()) { events_[pos] = std::move(event); return pos; }
        events_.insert(events_.begin(), std::move(event));
        if (events_.size() > capacity) events_.pop_back();
        return 0;
    }
    void clear() { events_.clear(); }
private:
    std::vector<CosmicEvent> events_;
};
