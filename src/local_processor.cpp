#include "offload/local_processor.hpp"

#include <algorithm>
#include <cmath>

namespace offload {

LocalProcessor::LocalProcessor(const LocalProcessorConfig& config)
    : config_{config} {}

double LocalProcessor::compute_service_time_s(std::size_t payload_bytes) const noexcept {
    return config_.base_service_time_s +
           static_cast<double>(payload_bytes) * config_.per_byte_time_s;
}

void LocalProcessor::retire_finished(double arrival_time_s) {
    while (!active_completion_times_.empty() &&
           active_completion_times_.front() <= arrival_time_s) {
        active_completion_times_.pop_front();
    }
}

LocalJobResult LocalProcessor::submit(const LocalJob& job) {
    LocalJobResult result;
    result.frame_id = job.frame_id;
    result.deadline_s = job.deadline_s;

    const bool bad_config =
        !std::isfinite(config_.base_service_time_s) || config_.base_service_time_s < 0.0 ||
        !std::isfinite(config_.per_byte_time_s) || config_.per_byte_time_s < 0.0;
    const bool bad_job =
        job.payload_bytes == 0 ||
        !std::isfinite(job.arrival_time_s) ||
        !std::isfinite(job.deadline_s);

    if (bad_config || bad_job) {
        result.admitted = false;
        result.invalid_input = true;
        ++rejected_count_;
        return result;
    }

    retire_finished(job.arrival_time_s);

    if (config_.queue_capacity > 0 &&
        active_completion_times_.size() >= config_.queue_capacity) {
        result.admitted = false;
        ++rejected_count_;
        return result;
    }

    const double service_time_s = compute_service_time_s(job.payload_bytes);
    const double start_time_s = std::max(job.arrival_time_s, busy_until_s_);
    const double completion_time_s = start_time_s + service_time_s;

    if (!std::isfinite(completion_time_s)) {
        result.admitted = false;
        result.invalid_input = true;
        ++rejected_count_;
        return result;
    }

    busy_until_s_ = completion_time_s;
    active_completion_times_.push_back(completion_time_s);
    ++admitted_count_;

    result.admitted = true;
    result.start_time_s = start_time_s;
    result.service_time_s = service_time_s;
    result.completion_time_s = completion_time_s;
    return result;
}

void LocalProcessor::reset() noexcept {
    busy_until_s_ = 0.0;
    active_completion_times_.clear();
    admitted_count_ = 0;
    rejected_count_ = 0;
}

double LocalProcessor::busy_until_s() const noexcept {
    return busy_until_s_;
}

std::uint64_t LocalProcessor::admitted_count() const noexcept {
    return admitted_count_;
}

std::uint64_t LocalProcessor::rejected_count() const noexcept {
    return rejected_count_;
}

}  // namespace offload
