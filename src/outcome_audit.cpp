#include "offload/outcome_audit.hpp"

#include <optional>

namespace offload {

std::uint64_t OutcomeCounts::generated() const {
    return c1 + c2 + n1 + n2 + n3 + n4 + n5 + n6 + n7 + n8 + r;
}

std::uint64_t OutcomeCounts::compliant() const {
    return c1 + c2;
}

std::uint64_t OutcomeCounts::dcr_denominator() const {
    return c1 + c2 + n1 + n2 + n3 + n4 + n5 + n6 + n7 + n8;
}

bool OutcomeAudit::record(std::uint64_t frame_id, OutcomeCode outcome) {
    if (outcomes_.find(frame_id) != outcomes_.end()) {
        duplicate_record_ = true;
        return false;
    }

    outcomes_.emplace(frame_id, outcome);
    switch (outcome) {
        case OutcomeCode::C1OnTimeRemote:
            ++counts_.c1;
            break;
        case OutcomeCode::C2OnTimeLocal:
            ++counts_.c2;
            break;
        case OutcomeCode::N1LateAtScheduling:
            ++counts_.n1;
            break;
        case OutcomeCode::N2RemoteLate:
            ++counts_.n2;
            break;
        case OutcomeCode::N3OffloadFailed:
            ++counts_.n3;
            break;
        case OutcomeCode::N4LocalLate:
            ++counts_.n4;
            break;
        case OutcomeCode::N5LocalBusyPastDeadline:
            ++counts_.n5;
            break;
        case OutcomeCode::N6EvictedFromQueue:
            ++counts_.n6;
            break;
        case OutcomeCode::N7PendingAtHorizon:
            ++counts_.n7;
            break;
        case OutcomeCode::N8GuardRejectedNoFallback:
            ++counts_.n8;
            break;
        case OutcomeCode::RAdmissionRejected:
            ++counts_.r;
            break;
    }
    return true;
}

bool OutcomeAudit::has_outcome(std::uint64_t frame_id) const {
    return outcomes_.find(frame_id) != outcomes_.end();
}

std::optional<OutcomeCode> OutcomeAudit::outcome_of(
    std::uint64_t frame_id) const {
    const auto it = outcomes_.find(frame_id);
    if (it == outcomes_.end()) {
        return std::nullopt;
    }
    return it->second;
}

const OutcomeCounts& OutcomeAudit::counts() const {
    return counts_;
}

bool OutcomeAudit::invariant_holds(std::uint64_t generated_frames) const {
    return !duplicate_record_ && counts_.generated() == generated_frames &&
           outcomes_.size() == generated_frames;
}

double OutcomeAudit::dcr() const {
    const std::uint64_t denom = counts_.dcr_denominator();
    if (denom == 0) {
        return 0.0;
    }
    return static_cast<double>(counts_.compliant()) /
           static_cast<double>(denom);
}

double OutcomeAudit::dcr_all() const {
    const std::uint64_t generated = counts_.generated();
    if (generated == 0) {
        return 0.0;
    }
    return static_cast<double>(counts_.compliant()) /
           static_cast<double>(generated);
}

void OutcomeAudit::reset() {
    outcomes_.clear();
    counts_ = OutcomeCounts{};
    duplicate_record_ = false;
}

}  // namespace offload
