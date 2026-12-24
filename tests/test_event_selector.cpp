#include <cstdint>
#include <cstdlib>
#include <vector>

#include "offload/event_selector.hpp"
#include "test_check.hpp"

int main() {
    offload::EventSelector selector;
    selector.configure(
        offload::ValueWeights{0.3, 0.2, 0.4, 0.1},
        0.2,
        true);

    offload::Frame frame;
    frame.frame_id = 1;
    frame.timestamp_s = 0.0;
    frame.deadline_s = 0.5;
    frame.rarity = 0.8;
    frame.uncertainty = 0.7;
    frame.criticality = 0.9;
    frame.similarity_penalty = 0.1;
    frame.payload.assign(1024, 7);

    offload::Event event;
    CHECK(selector.select(frame, event));
    CHECK(event.payload.size() == frame.payload.size());
    CHECK(event.scheduling_priority > 0.0);

    frame.deadline_s = frame.timestamp_s;
    CHECK(!selector.select(frame, event));

    return EXIT_SUCCESS;
}
