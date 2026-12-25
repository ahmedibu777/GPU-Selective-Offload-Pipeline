#pragma once

#include "offload/common/types.hpp"
#include "offload/outcome_audit.hpp"

namespace offload {

// Locked Phase 6 taxonomy lives in OutcomeCode. This header re-exports the
// names used by the boundary tests and the write-once OutcomeAudit.

inline const char* locked_outcome_name(OutcomeCode code) {
    return outcome_name(code);
}

}  // namespace offload
