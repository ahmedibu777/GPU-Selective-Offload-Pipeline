#pragma once

#include "offload/common/frame.hpp"
#include "offload/common/types.hpp"

namespace offload {

enum class SelectionStatus : std::uint8_t {
    Selected = 0,
    LateAtScheduling = 1,
    EmptyPayload = 2
};

struct SelectionOutcome {
    SelectionStatus status{SelectionStatus::EmptyPayload};
    Event event{};
};

class EventSelector {
public:
    EventSelector() = default;

    void configure(const ValueWeights& weights,
                   double minimum_value_score,
                   bool require_safety_guard);

    // Existing Review 1 API. Phase 6 selection should prefer select_at().
    bool select(const Frame& frame, Event& event) const;

    // Computes S_i, D_i = max(1 ms, deadline - now), P_i = S_i / D_i.
    // deadline - now <= 0 is LateAtScheduling (N1). Payload is moved.
    SelectionOutcome select_at(Frame frame, double now_s) const;

    double ingest_delay_s() const;
    void set_ingest_delay_s(double ingest_delay_s);

private:
    static double clamp01(double value);

    ValueWeights weights_{0.30, 0.25, 0.35, 0.10};
    double minimum_value_score_{0.0};
    bool require_safety_guard_{true};
    double ingest_delay_s_{0.0};
};

}  // namespace offload
