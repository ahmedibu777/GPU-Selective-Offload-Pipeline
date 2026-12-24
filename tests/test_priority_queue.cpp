#include <cstdlib>

#include "offload/priority_queue.hpp"
#include "test_check.hpp"

int main() {
    offload::PriorityQueue queue(2);

    offload::Event low;
    low.scheduling_priority = 1.0;
    low.data_size_bytes = 10;

    offload::Event high;
    high.scheduling_priority = 10.0;
    high.data_size_bytes = 20;

    CHECK(queue.push(low));
    CHECK(queue.push(high));
    CHECK(!queue.push(low));
    CHECK(queue.dropped_count() == 1);

    offload::Event popped;
    CHECK(queue.pop(popped));
    CHECK(popped.scheduling_priority == 10.0);

    CHECK(queue.pop(popped));
    CHECK(popped.scheduling_priority == 1.0);

    CHECK(!queue.pop(popped));

    return EXIT_SUCCESS;
}
