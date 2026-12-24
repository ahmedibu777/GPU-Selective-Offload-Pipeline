#include "offload/offload_pipeline.hpp"

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace offload {
namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

Event make_fifo_event(Frame frame) {
    Event event;
    event.event_id = frame.frame_id;
    event.frame_id = frame.frame_id;
    event.created_at_s = frame.timestamp_s;
    event.deadline_s = frame.deadline_s;
    event.value_score = 0.0;
    event.scheduling_priority = 0.0;
    event.payload = std::move(frame.payload);
    return event;
}

}  // namespace

OffloadPipeline::OffloadPipeline(PipelineConfig config)
    : config_{std::move(config)},
      queue_{config_.queue_capacity},
      worker_{config_.simulated_link_mbps, config_.seed,
              config_.packet_loss_percent} {
    selector_.configure(config_.weights, 0.0, false);
    selector_.set_ingest_delay_s(0.0);
    config_.estimates.link_mbps = config_.simulated_link_mbps;
}

const PipelineConfig& OffloadPipeline::config() const {
    return config_;
}

const OutcomeAudit& OffloadPipeline::audit() const {
    return audit_;
}

PipelineResult OffloadPipeline::run(std::vector<Frame> frames) {
    audit_.reset();
    local_.reset();
    queue_ = PriorityQueue(config_.queue_capacity);
    worker_ = OffloadWorker(config_.simulated_link_mbps, config_.seed,
                            config_.packet_loss_percent);

    std::vector<Frame> generated_frames;
    generated_frames.reserve(frames.size());
    for (Frame& frame : frames) {
        if (frame.timestamp_s < 0.0 || frame.timestamp_s >= config_.horizon_s) {
            continue;
        }
        if (config_.deadline_multiplier != 1.0) {
            const double slack = frame.deadline_s - frame.timestamp_s;
            frame.deadline_s =
                frame.timestamp_s + slack * config_.deadline_multiplier;
        }
        generated_frames.push_back(std::move(frame));
    }

    std::sort(generated_frames.begin(), generated_frames.end(),
              [](const Frame& lhs, const Frame& rhs) {
                  if (lhs.timestamp_s != rhs.timestamp_s) {
                      return lhs.timestamp_s < rhs.timestamp_s;
                  }
                  return lhs.frame_id < rhs.frame_id;
              });

    const std::uint64_t generated =
        static_cast<std::uint64_t>(generated_frames.size());

    auto admit_frame = [&](Frame frame, double now_s) {
        const std::uint64_t frame_id = frame.frame_id;
        if (frame.deadline_s - now_s <= 0.0) {
            audit_.record(frame_id, OutcomeCode::N1LateAtScheduling);
            return;
        }

        Event event;
        if (config_.mode == OperatingMode::Fifo) {
            event = make_fifo_event(std::move(frame));
        } else {
            SelectionOutcome selected =
                selector_.select_at(std::move(frame), now_s);
            if (selected.status != SelectionStatus::Selected) {
                audit_.record(frame_id, OutcomeCode::N1LateAtScheduling);
                return;
            }
            event = std::move(selected.event);
        }

        const AdmitResult admitted = queue_.admit(std::move(event));
        if (admitted == AdmitResult::Rejected) {
            audit_.record(frame_id, OutcomeCode::RAdmissionRejected);
        } else if (admitted == AdmitResult::AdmittedAfterEviction &&
                   queue_.last_evicted().has_value()) {
            audit_.record(queue_.last_evicted()->frame_id,
                          OutcomeCode::N6EvictedFromQueue);
        }
    };

    auto dispatch_one = [&](double now_s) -> double {
        std::optional<Event> popped = queue_.pop();
        if (!popped.has_value()) {
            return now_s;
        }
        Event event = std::move(*popped);

        if (now_s >= config_.horizon_s) {
            audit_.record(event.frame_id, OutcomeCode::N7PendingAtHorizon);
            return now_s;
        }

        if (config_.mode == OperatingMode::Fifo) {
            const DispatchResult dispatched =
                worker_.dispatch(event, config_.estimates, now_s);
            if (dispatched.finish_time_s > config_.horizon_s) {
                audit_.record(event.frame_id, OutcomeCode::N7PendingAtHorizon);
            } else {
                audit_.record(event.frame_id, dispatched.outcome);
            }
            return dispatched.finish_time_s;
        }

        const GuardResult guard = guard_.check(event, config_.estimates, now_s);
        if (guard.reachable) {
            const DispatchResult dispatched =
                worker_.dispatch(event, config_.estimates, now_s);
            if (dispatched.finish_time_s > config_.horizon_s) {
                audit_.record(event.frame_id, OutcomeCode::N7PendingAtHorizon);
            } else {
                audit_.record(event.frame_id, dispatched.outcome);
            }
            return dispatched.finish_time_s;
        }

        if (config_.mode == OperatingMode::GuardedNoFallback) {
            audit_.record(event.frame_id, OutcomeCode::N8GuardRejectedNoFallback);
            return now_s;
        }

        const LocalResult local = local_.run(event, config_.estimates, now_s);
        if (local.outcome != OutcomeCode::N5LocalBusyPastDeadline &&
            local.finish_time_s > config_.horizon_s) {
            audit_.record(event.frame_id, OutcomeCode::N7PendingAtHorizon);
        } else {
            audit_.record(event.frame_id, local.outcome);
        }
        return std::max(now_s, local.finish_time_s);
    };

    double now_s = 0.0;
    std::size_t index = 0;

    while (index < generated_frames.size() || !queue_.empty()) {
        const double next_arrival =
            index < generated_frames.size()
                ? generated_frames[index].timestamp_s + config_.ingest_delay_s
                : kInf;

        if (!queue_.empty() && now_s < config_.horizon_s &&
            now_s <= next_arrival) {
            now_s = dispatch_one(now_s);
            continue;
        }

        if (index < generated_frames.size()) {
            now_s = std::max(now_s, next_arrival);
            while (index < generated_frames.size()) {
                const double arrival =
                    generated_frames[index].timestamp_s + config_.ingest_delay_s;
                if (arrival > now_s) {
                    break;
                }
                admit_frame(std::move(generated_frames[index]), now_s);
                ++index;
            }
            continue;
        }

        break;
    }

    while (!queue_.empty()) {
        std::optional<Event> leftover = queue_.pop();
        if (leftover.has_value() && !audit_.has_outcome(leftover->frame_id)) {
            audit_.record(leftover->frame_id, OutcomeCode::N7PendingAtHorizon);
        }
    }

    PipelineResult result;
    result.counts = audit_.counts();
    result.metrics = worker_.metrics();
    result.metrics.frames_seen = generated;
    result.dcr = audit_.dcr();
    result.dcr_all = audit_.dcr_all();
    result.invariant_holds = audit_.invariant_holds(generated);
    return result;
}

}  // namespace offload
