#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "offload/outcome.hpp"
#include "test_check.hpp"

namespace {

struct QueueItem {
    std::uint64_t frame_id{};
    double priority{};
};

// Bounded priority queue with explicit admission drop (N2) vs eviction (N6) counters.
struct EvictingQueue {
    std::size_t capacity{};
    std::vector<QueueItem> items;
    std::vector<std::uint64_t> admitted_drops;  // N2
    std::vector<std::uint64_t> evicted;         // N6

    void push(const QueueItem& incoming) {
        if (items.size() < capacity) {
            items.push_back(incoming);
            return;
        }
        auto victim = std::min_element(
            items.begin(), items.end(),
            [](const QueueItem& a, const QueueItem& b) {
                return a.priority < b.priority;
            });
        if (incoming.priority > victim->priority) {
            evicted.push_back(victim->frame_id);
            *victim = incoming;
        } else {
            admitted_drops.push_back(incoming.frame_id);
        }
    }
};

}  // namespace

int main() {
    using offload::Outcome;
    offload::OutcomeLedger ledger;

    // Register 13 generated frames inside [0, 10.0 s) covering all 11 MECE buckets.
    for (std::uint64_t id = 0; id < 13; ++id) {
        CHECK(ledger.register_generated(id, static_cast<double>(id) * 0.5, offload::kPhase6HorizonS));
    }

    // Queue accounting sub-test: capacity 2, 4 pushes -> 2 resident, 1 eviction (N6), 1 drop (N2).
    EvictingQueue q{2};
    q.push({5, 1.0});   // resident
    q.push({0, 5.0});   // resident
    q.push({3, 10.0});  // evicts frame 5 (lowest priority 1.0 < 10.0) -> N6
    q.push({1, 2.0});   // dropped on admission (2.0 <= min resident 5.0) -> N2

    CHECK(q.items.size() == 2);
    CHECK(q.evicted.size() == 1 && q.evicted[0] == 5);
    CHECK(q.admitted_drops.size() == 1 && q.admitted_drops[0] == 1);
    CHECK(q.items.size() + q.evicted.size() + q.admitted_drops.size() == 4);

    // Assign exactly one outcome to every generated frame (exercises all 11 buckets >= 1).
    CHECK(ledger.record_outcome(0,  Outcome::C1_CompletedRemoteOnTime));
    CHECK(ledger.record_outcome(1,  Outcome::N2_QueueAdmissionDrop));
    CHECK(ledger.record_outcome(2,  Outcome::C2_CompletedLocalOnTime));
    CHECK(ledger.record_outcome(3,  Outcome::C1_CompletedRemoteOnTime));
    CHECK(ledger.record_outcome(4,  Outcome::N1_GuardRejectedNoFallback));
    CHECK(ledger.record_outcome(5,  Outcome::N6_QueueEvicted));
    CHECK(ledger.record_outcome(6,  Outcome::N3_RetryExhausted));
    CHECK(ledger.record_outcome(7,  Outcome::N4_DeadlineMissRemote));
    CHECK(ledger.record_outcome(8,  Outcome::N5_DeadlineMissLocal));
    CHECK(ledger.record_outcome(9,  Outcome::N7_LocalQueueDropOrReject));
    CHECK(ledger.record_outcome(10, Outcome::N8_SelectorFilteredOut));
    CHECK(ledger.record_outcome(11, Outcome::R_ResidualInHorizon));
    CHECK(ledger.record_outcome(12, Outcome::C1_CompletedRemoteOnTime));

    // Double-finalization must be rejected and leave counts untouched.
    CHECK(!ledger.record_outcome(0, Outcome::N4_DeadlineMissRemote));
    CHECK(!ledger.record_outcome(999, Outcome::C1_CompletedRemoteOnTime));

    // Every single outcome bucket must be populated (no dead/untested codes).
    for (std::size_t i = 0; i < static_cast<std::size_t>(Outcome::Count); ++i) {
        CHECK(ledger.count(static_cast<Outcome>(i)) >= 1);
    }

    // Core conservation invariant: C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated.
    const std::uint64_t lhs =
        ledger.count(Outcome::C1_CompletedRemoteOnTime) +
        ledger.count(Outcome::C2_CompletedLocalOnTime) +
        ledger.count(Outcome::N1_GuardRejectedNoFallback) +
        ledger.count(Outcome::N2_QueueAdmissionDrop) +
        ledger.count(Outcome::N3_RetryExhausted) +
        ledger.count(Outcome::N4_DeadlineMissRemote) +
        ledger.count(Outcome::N5_DeadlineMissLocal) +
        ledger.count(Outcome::N6_QueueEvicted) +
        ledger.count(Outcome::N7_LocalQueueDropOrReject) +
        ledger.count(Outcome::N8_SelectorFilteredOut) +
        ledger.count(Outcome::R_ResidualInHorizon);

    CHECK(ledger.generated() == 13);
    CHECK(lhs == ledger.generated());
    CHECK(ledger.invariant_holds());

    // Exact DCR definition: (C1 + C2) / generated = (3 + 1) / 13.
    const double expected_dcr = 4.0 / 13.0;
    CHECK(std::fabs(ledger.dcr() - expected_dcr) < 1e-12);

    return EXIT_SUCCESS;
}
