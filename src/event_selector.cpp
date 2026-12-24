#include "offload/event_selector.hpp"

#include <algorithm>
#include <utility>

namespace offload {

double EventSelector::clamp01(double value) {
    return std::min(1.0, std::max(0.0, value));
}

void EventSelector::configure(const ValueWeights& weights,
                              double minimum_value_score,
                              bool require_safety_guard) {
    weights_ = weights;
    minimum_value_score_ = minimum_value_score;
    require_safety_guard_ = require_safety_guard;
}

double EventSelector::ingest_delay_s() const {
    return ingest_delay_s_;
}

void EventSelector::set_ingest_delay_s(double ingest_delay_s) {
    ingest_delay_s_ = ingest_delay_s;
}

bool EventSelector::select(const Frame& frame, Event& event) const {
    const double slack = frame.deadline_s - frame.timestamp_s;
    if (require_safety_guard_ && slack <= 0.0) {
        return false;
    }

    if (frame.payload.empty()) {
        return false;
    }

    const double rarity = clamp01(frame.rarity);
    const double uncertainty = clamp01(frame.uncertainty);
    const double criticality = clamp01(frame.criticality);
    const double similarity = clamp01(frame.similarity_penalty);

    const double value =
        weights_.rarity * rarity +
        weights_.uncertainty * uncertainty +
        weights_.criticality * criticality -
        weights_.similarity * similarity;

    if (value < minimum_value_score_) {
        return false;
    }

    const double clamped_slack = std::max(slack, kSlackEpsilonS);
    event.event_id = frame.frame_id;
    event.frame_id = frame.frame_id;
    event.created_at_s = frame.timestamp_s;
    event.deadline_s = frame.deadline_s;
    event.value_score = value;
    event.scheduling_priority = value / clamped_slack;
    event.payload = frame.payload;

    return true;
}

SelectionOutcome EventSelector::select_at(Frame frame, double now_s) const {
    SelectionOutcome outcome;
    const double selection_time = now_s + ingest_delay_s_;

    if (frame.payload.empty()) {
        outcome.status = SelectionStatus::EmptyPayload;
        return outcome;
    }

    if (frame.deadline_s - selection_time <= 0.0) {
        outcome.status = SelectionStatus::LateAtScheduling;
        outcome.event.event_id = frame.frame_id;
        outcome.event.frame_id = frame.frame_id;
        outcome.event.created_at_s = frame.timestamp_s;
        outcome.event.deadline_s = frame.deadline_s;
        outcome.event.payload = std::move(frame.payload);
        return outcome;
    }

    const double rarity = clamp01(frame.rarity);
    const double uncertainty = clamp01(frame.uncertainty);
    const double criticality = clamp01(frame.criticality);
    const double similarity = clamp01(frame.similarity_penalty);

    const double value =
        weights_.rarity * rarity +
        weights_.uncertainty * uncertainty +
        weights_.criticality * criticality -
        weights_.similarity * similarity;

    const double slack =
        std::max(frame.deadline_s - selection_time, kSlackEpsilonS);

    outcome.status = SelectionStatus::Selected;
    outcome.event.event_id = frame.frame_id;
    outcome.event.frame_id = frame.frame_id;
    outcome.event.created_at_s = frame.timestamp_s;
    outcome.event.deadline_s = frame.deadline_s;
    outcome.event.value_score = value;
    outcome.event.scheduling_priority = value / slack;
    outcome.event.payload = std::move(frame.payload);
    return outcome;
}

}  // namespace offload
