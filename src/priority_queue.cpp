#include "offload/priority_queue.hpp"

#include <iterator>
#include <utility>

namespace offload {

bool EventComparator::operator()(const Event& lhs, const Event& rhs) const {
    if (lhs.scheduling_priority != rhs.scheduling_priority) {
        return lhs.scheduling_priority > rhs.scheduling_priority;
    }
    return lhs.arrival_seq < rhs.arrival_seq;
}

PriorityQueue::PriorityQueue(std::size_t capacity) : capacity_{capacity} {}

void PriorityQueue::assign_arrival_seq(Event& event) {
    event.arrival_seq = next_arrival_seq_++;
}

AdmitResult PriorityQueue::admit(Event event) {
    assign_arrival_seq(event);
    last_evicted_.reset();

    if (capacity_ == 0) {
        ++dropped_count_;
        return AdmitResult::Rejected;
    }

    if (queue_.size() < capacity_) {
        queue_.insert(std::move(event));
        return AdmitResult::Admitted;
    }

    const Event& lowest_resident = *queue_.rbegin();
    if (event.scheduling_priority > lowest_resident.scheduling_priority) {
        last_evicted_ = *queue_.rbegin();
        queue_.erase(std::prev(queue_.end()));
        ++evicted_count_;
        queue_.insert(std::move(event));
        return AdmitResult::AdmittedAfterEviction;
    }

    ++dropped_count_;
    return AdmitResult::Rejected;
}

bool PriorityQueue::push(const Event& event) {
    return admit(event) != AdmitResult::Rejected;
}

bool PriorityQueue::push(Event&& event) {
    return admit(std::move(event)) != AdmitResult::Rejected;
}

std::optional<Event> PriorityQueue::pop() {
    if (queue_.empty()) {
        return std::nullopt;
    }

    Event event = *queue_.begin();
    queue_.erase(queue_.begin());
    return event;
}

bool PriorityQueue::pop(Event& event) {
    std::optional<Event> popped = pop();
    if (!popped.has_value()) {
        return false;
    }
    event = std::move(*popped);
    return true;
}

std::optional<Event> PriorityQueue::evict_lowest() {
    if (queue_.empty()) {
        return std::nullopt;
    }

    Event event = *queue_.rbegin();
    queue_.erase(std::prev(queue_.end()));
    ++evicted_count_;
    last_evicted_ = event;
    return event;
}

bool PriorityQueue::empty() const {
    return queue_.empty();
}

std::size_t PriorityQueue::size() const {
    return queue_.size();
}

std::size_t PriorityQueue::capacity() const {
    return capacity_;
}

std::uint64_t PriorityQueue::dropped_count() const {
    return dropped_count_;
}

std::uint64_t PriorityQueue::evicted_count() const {
    return evicted_count_;
}

const Event* PriorityQueue::lowest() const {
    if (queue_.empty()) {
        return nullptr;
    }
    return &(*queue_.rbegin());
}

const Event* PriorityQueue::highest() const {
    if (queue_.empty()) {
        return nullptr;
    }
    return &(*queue_.begin());
}

const std::optional<Event>& PriorityQueue::last_evicted() const {
    return last_evicted_;
}

}  // namespace offload
