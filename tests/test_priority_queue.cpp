#include <cstdlib>

#include "offload/priority_queue.hpp"
#include "test_check.hpp"

int main() {
    offload::PriorityQueue queue(2);

    offload::Event low;
    low.frame_id = 1;
    low.scheduling_priority = 1.0;
    low.payload.assign(10, 1);

    offload::Event high;
    high.frame_id = 2;
    high.scheduling_priority = 10.0;
    high.payload.assign(20, 2);

    CHECK(queue.push(low));
    CHECK(queue.push(high));
    CHECK(!queue.push(low));
    CHECK(queue.dropped_count() == 1);
    CHECK(queue.size() == 2);

    offload::Event popped;
    CHECK(queue.pop(popped));
    CHECK(popped.scheduling_priority == 10.0);

    CHECK(queue.pop(popped));
    CHECK(popped.scheduling_priority == 1.0);

    CHECK(!queue.pop(popped));

    offload::PriorityQueue evict_queue(2);
    offload::Event first = low;
    offload::Event second = high;
    offload::Event higher;
    higher.frame_id = 3;
    higher.scheduling_priority = 20.0;
    higher.payload.assign(8, 3);

    CHECK(evict_queue.admit(first) == offload::AdmitResult::Admitted);
    CHECK(evict_queue.admit(second) == offload::AdmitResult::Admitted);
    CHECK(evict_queue.admit(higher) ==
          offload::AdmitResult::AdmittedAfterEviction);
    CHECK(evict_queue.evicted_count() == 1);
    CHECK(evict_queue.last_evicted().has_value());
    CHECK(evict_queue.last_evicted()->scheduling_priority == 1.0);

    CHECK(evict_queue.pop(popped));
    CHECK(popped.scheduling_priority == 20.0);
    CHECK(evict_queue.pop(popped));
    CHECK(popped.scheduling_priority == 10.0);

    offload::PriorityQueue fifo_queue(3);
    offload::Event a;
    a.frame_id = 10;
    a.scheduling_priority = 5.0;
    offload::Event b = a;
    b.frame_id = 11;
    offload::Event c = a;
    c.frame_id = 12;
    CHECK(fifo_queue.push(a));
    CHECK(fifo_queue.push(b));
    CHECK(fifo_queue.push(c));
    CHECK(fifo_queue.pop(popped));
    CHECK(popped.frame_id == 10);
    CHECK(fifo_queue.pop(popped));
    CHECK(popped.frame_id == 11);
    CHECK(fifo_queue.pop(popped));
    CHECK(popped.frame_id == 12);

    return EXIT_SUCCESS;
}
