// Play milestones: how far a player has got, in the order they are met. The
// rules know nothing about them; the browser game watches the colony and tells
// the arcade's page about each one once (app/web_main.cpp).
#pragma once

#include "colony/systems.h"

namespace steading {

constexpr const char* kMilestoneIds[] = {"first-order", "first-hut", "first-winter", "colony-won"};

// Huts standing (a plan is not one yet).
inline int huts(const Colony& c) {
    int n = 0;
    for (int32_t k : c.buildings.kind) n += k == static_cast<int32_t>(BuildingKind::Hut);
    return n;
}

// The ones this colony has reached: bit i for kMilestoneIds[i]. `ordered` is
// whether the player has given it an order (designate or plan a hut). Without
// one nothing counts: a colony left alone builds, winters and can win unaided.
inline unsigned milestonesReached(const Colony& c, bool ordered) {
    const bool reached[] = {ordered, ordered && huts(c) > 0, ordered && wintersSurvived(c) >= 1,
                            ordered && outcome(c) == Outcome::Won};
    unsigned bits = 0, bit = 1;
    for (bool r : reached) {
        if (r) bits |= bit;
        bit <<= 1;
    }
    return bits;
}

class Milestones {
public:
    // What a colony already has when it begins is not news.
    void start(unsigned reached) { announced_ |= reached; }
    // Calls announce(id) for each milestone reached for the first time.
    template <class Announce>
    void watch(unsigned reached, Announce announce) {
        const unsigned fresh = reached & ~announced_;
        announced_ |= reached;
        unsigned bit = 1;
        for (const char* id : kMilestoneIds) {
            if (fresh & bit) announce(id);
            bit <<= 1;
        }
    }

private:
    unsigned announced_ = 0;
};

}  // namespace steading
