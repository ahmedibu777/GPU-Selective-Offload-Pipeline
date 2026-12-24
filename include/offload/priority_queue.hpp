#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>

#include "offload/common/frame.hpp"

namespace offload {

enum class AdmitResult : std::uint8_t {
    Admitted = 0,
    AdmittedAfterEviction = 1,
    Rejected = 2
};

// Highest scheduling_priority first. Equal priorities keep FIFO arrival_seq.
struct EventComparator {
    bool operator()(const Event& lhs, const Event& rhs) const;
};

class PriorityQueue {
public:
    static constexpr std::size_t kDefaultCapacity = kDefaultQueueCapacity;

    explicit PriorityQueue(std::size_t capacity = kDefaultCapacity);

    // If the queue is full and the new event is strictly higher priority than
    // the current lowest resident, the lowest event is evicted (N6) and the
    // new event is admitted. Otherwise a full queue rejects the new event (R).
    AdmitResult admit(Event event);

    // Compatibility wrapper: true when the event was admitted.
    bool push(const Event& event);
    bool push(Event&& event);

    std::optional<Event> pop();
    bool pop(Event& event);

    // Removes and returns the lowest-priority resident. Empty queue -> nullopt.
    std::optional<Event> evict_lowest();

    bool empty() const;
    std::size_t size() const;
    std::size_t capacity() const;
    std::uint64_t dropped_count() const;
    std::uint64_t evicted_count() const;
    const Event* lowest() const;
    const Event* highest() const;
    const std::optional<Event>& last_evicted() const;

private:
    void assign_arrival_seq(Event& event);

    std::multiset<Event, EventComparator> queue_;
    std::size_t capacity_;
    std::uint64_t next_arrival_seq_{};
    std::uint64_t dropped_count_{};
    std::uint64_t evicted_count_{};
    std::optional<Event> last_evicted_{};
};

}  // namespace offload
