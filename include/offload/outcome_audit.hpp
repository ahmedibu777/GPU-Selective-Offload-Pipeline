#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>

#include "offload/common/types.hpp"

namespace offload {

struct OutcomeCounts {
    std::uint64_t c1{};
    std::uint64_t c2{};
    std::uint64_t n1{};
    std::uint64_t n2{};
    std::uint64_t n3{};
    std::uint64_t n4{};
    std::uint64_t n5{};
    std::uint64_t n6{};
    std::uint64_t n7{};
    std::uint64_t n8{};
    std::uint64_t r{};

    std::uint64_t generated() const;
    std::uint64_t compliant() const;
    std::uint64_t dcr_denominator() const;
};

class OutcomeAudit {
public:
    OutcomeAudit() = default;

    // Records exactly one outcome per frame_id. A second record for the same
    // frame is rejected and marks the audit invalid.
    bool record(std::uint64_t frame_id, OutcomeCode outcome);

    bool has_outcome(std::uint64_t frame_id) const;
    // Returns the recorded outcome for the frame, or std::nullopt when the
    // frame has no recorded outcome. N7PendingAtHorizon is a real terminal
    // outcome (frame still pending when the horizon closes); it is never used
    // as a missing-frame sentinel.
    std::optional<OutcomeCode> outcome_of(std::uint64_t frame_id) const;

    const OutcomeCounts& counts() const;
    bool invariant_holds(std::uint64_t generated_frames) const;

    // DCR = (C1 + C2) / (C1 + C2 + N1..N8). R is excluded.
    double dcr() const;
    // DCR_all = (C1 + C2) / generated.
    double dcr_all() const;

    void reset();

private:
    std::unordered_map<std::uint64_t, OutcomeCode> outcomes_;
    OutcomeCounts counts_{};
    bool duplicate_record_{false};
};

}  // namespace offload
