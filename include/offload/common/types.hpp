#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace offload {

enum class EventType : std::uint8_t {
    Unknown = 0,
    Normal = 1,
    Anomaly = 2,
    SafetyCritical = 3
};

// Phase 6 operating modes. FIFO is the baseline; Guarded is selective
// priority with local fallback; GuardedNoFallback is the fallback ablation.
enum class OperatingMode : std::uint8_t {
    Fifo = 0,
    Guarded = 1,
    GuardedNoFallback = 2
};

// Mutually exclusive per-frame outcomes. C1/C2 are compliant. N1-N8 are
// non-compliant and enter the DCR denominator. R is reported separately.
enum class OutcomeCode : std::uint8_t {
    C1OnTimeRemote = 1,
    C2OnTimeLocal = 2,
    N1LateAtScheduling = 3,
    N2RemoteLate = 4,
    N3OffloadFailed = 5,
    N4LocalLate = 6,
    N5LocalBusyPastDeadline = 7,
    N6EvictedFromQueue = 8,
    N7PendingAtHorizon = 9,
    N8GuardRejectedNoFallback = 10,
    RAdmissionRejected = 11
};

inline const char* outcome_name(OutcomeCode code) {
    switch (code) {
        case OutcomeCode::C1OnTimeRemote:
            return "C1";
        case OutcomeCode::C2OnTimeLocal:
            return "C2";
        case OutcomeCode::N1LateAtScheduling:
            return "N1";
        case OutcomeCode::N2RemoteLate:
            return "N2";
        case OutcomeCode::N3OffloadFailed:
            return "N3";
        case OutcomeCode::N4LocalLate:
            return "N4";
        case OutcomeCode::N5LocalBusyPastDeadline:
            return "N5";
        case OutcomeCode::N6EvictedFromQueue:
            return "N6";
        case OutcomeCode::N7PendingAtHorizon:
            return "N7";
        case OutcomeCode::N8GuardRejectedNoFallback:
            return "N8";
        case OutcomeCode::RAdmissionRejected:
            return "R";
    }
    return "Unknown";
}

struct Imu {
    double acceleration_x{};
    double acceleration_y{};
    double acceleration_z{};
    double angular_velocity_x{};
    double angular_velocity_y{};
    double angular_velocity_z{};
};

struct Gps {
    double latitude{};
    double longitude{};
    double altitude{};
    double speed_mps{};
};

struct ValueWeights {
    double rarity{};
    double uncertainty{};
    double criticality{};
    double similarity{};
};

struct LinkProfile {
    std::string name;
    double bandwidth_mbps{};
    double latency_ms{};
    double packet_loss_percent{};
};

// Placeholder timing model used by SafetyGuard, OffloadWorker, and
// LocalProcessor. Invalid estimates force SafetyGuard to reject.
struct TimingEstimates {
    double link_mbps{8.0};
    double ack_timeout_s{0.100};
    double return_delay_s{0.010};
    double remote_processing_s{0.005};
    double local_processing_s{0.020};
    bool valid{true};
};

struct OffloadMetrics {
    std::uint64_t frames_seen{};
    std::uint64_t events_selected{};
    std::uint64_t events_dropped{};
    std::uint64_t bytes_generated{};
    std::uint64_t bytes_sent{};
    std::uint64_t deadline_misses{};
    double latency_p50_ms{};
    double latency_p95_ms{};
};

inline constexpr std::size_t kDefaultQueueCapacity = 64;
inline constexpr std::size_t kMaxChunkBytes = 64 * 1024;
inline constexpr double kAckTimeoutS = 0.100;
inline constexpr std::uint32_t kMaxAttempts = 3;
inline constexpr double kSlackEpsilonS = 0.001;
inline constexpr double kSimulationHorizonS = 10.0;

}  // namespace offload
