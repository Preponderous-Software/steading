// The play milestones the browser game announces: each one once, at the tick a
// colony first reaches it and not before.
#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "colony/generate.h"
#include "colony/milestones.h"

using namespace steading;

int main() {
    GenParams params;
    params.seed = 42;
    Colony c = generate(params);
    Derived d = derive(c);
    const Stats stats{};
    Milestones milestones;
    bool ordered = false;
    CHECK(milestonesReached(c, ordered) == 0);
    std::vector<std::string> said;
    const auto watch = [&] {
        milestones.watch(milestonesReached(c, ordered), [&](const char* id) {
            said.push_back(id);
            std::printf("%s at tick %lld with %d huts, %zu settlers\n", id, static_cast<long long>(c.globals.tick),
                        huts(c), c.settlers.size());
        });
    };
    watch();
    CHECK(said.empty());

    // The first order: plan the first hut that fits. (Left to it, this colony lives to win.)
    bool planned = false;
    for (int32_t y = 0; y < 256 && !planned; ++y)
        for (int32_t x = 0; x < 256 && !planned; ++x)
            if (c.grid.inBounds(x, y)) planned = planHut(c, d, x, y);
    CHECK(planned);
    ordered = true;
    watch();
    CHECK(said == std::vector<std::string>{"first-order"});

    for (int t = 0; t < 2000000 && outcome(c) == Outcome::Playing; ++t) {
        const int hutsBefore = huts(c);
        const int64_t wintersBefore = wintersSurvived(c);
        const size_t told = said.size();
        tick(c, d, stats);
        watch();
        if (said.size() > told && said.back() == "first-hut") CHECK(hutsBefore == 0 && huts(c) == 1);
        if (said.size() > told && said.back() == "first-winter") CHECK(wintersBefore == 0);
        CHECK(milestonesReached(c, false) == 0);  // only watched: nothing counts
        if (said.size() < 4) CHECK(outcome(c) != Outcome::Won);
    }
    CHECK(outcome(c) == Outcome::Won);
    const std::vector<std::string> all(std::begin(kMilestoneIds), std::end(kMilestoneIds));
    CHECK(said == all);

    // A new colony in the same sitting says nothing twice.
    c = generate(params);
    ordered = false;
    milestones.start(milestonesReached(c, ordered));
    ordered = true;
    watch();
    CHECK(said.size() == all.size());
    return check::finish();
}
