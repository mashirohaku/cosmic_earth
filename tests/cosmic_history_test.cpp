#include "../apps/cosmic_earth/history.h"
#include <cassert>

int main() {
    CosmicHistory history;
    for (int i = 0; i < 12; ++i) {
        CosmicEvent event;
        event.kind = "ICECUBE";
        event.id = std::to_string(i);
        history.upsert(std::move(event));
    }
    assert(history.size() == 10);
    assert(history.at(0).id == "11");
    assert(history.at(9).id == "2");
    CosmicEvent update;
    update.kind = "ICECUBE";
    update.id = "5";
    update.retracted = true;
    const auto index = history.upsert(std::move(update));
    assert(history.size() == 10 && index == 6 && history.at(index).retracted);
    CosmicEvent other;
    other.kind = "CHIME";
    other.id = "5";
    history.upsert(std::move(other));
    assert(history.size() == 10 && history.at(0).kind == "CHIME");
    assert(history.find("ICECUBE", "2") == history.size());
}
