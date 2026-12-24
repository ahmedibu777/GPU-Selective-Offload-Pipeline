#include "offload/experiment.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace offload {
namespace {

void append_cells(std::vector<ExperimentCell>& cells,
                  ExperimentId experiment,
                  OperatingMode mode,
                  double bandwidth,
                  std::size_t capacity,
                  double deadline_multiplier,
                  std::uint64_t seed_begin,
                  std::uint64_t seed_end) {
    for (std::uint64_t seed = seed_begin; seed <= seed_end; ++seed) {
        ExperimentCell cell;
        cell.experiment = experiment;
        cell.mode = mode;
        cell.seed = seed;
        cell.simulated_link_mbps = bandwidth;
        cell.queue_capacity = capacity;
        cell.deadline_multiplier = deadline_multiplier;
        cells.push_back(cell);
    }
}

const char* experiment_name(ExperimentId experiment) {
    switch (experiment) {
        case ExperimentId::E1BandwidthSweep:
            return "E1";
        case ExperimentId::E2QueueCapacity:
            return "E2";
        case ExperimentId::E3DeadlineMultiplier:
            return "E3";
    }
    return "unknown";
}

const char* mode_name(OperatingMode mode) {
    switch (mode) {
        case OperatingMode::Fifo:
            return "fifo";
        case OperatingMode::Guarded:
            return "guarded";
        case OperatingMode::GuardedNoFallback:
            return "guarded-nofallback";
    }
    return "unknown";
}

std::string csv_number(double value) {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(1);
    out << value;
    std::string text = out.str();
    if (text.size() >= 2 && text.compare(text.size() - 2, 2, ".0") == 0) {
        text.resize(text.size() - 2);
    }
    return text;
}

std::string csv_ratio(std::uint64_t numerator, std::uint64_t denominator) {
    if (denominator == 0) {
        return "0";
    }
    std::ostringstream out;
    out.precision(17);
    out << (static_cast<double>(numerator) / static_cast<double>(denominator));
    return out.str();
}

std::filesystem::path find_repo_root() {
    std::error_code error;
    std::filesystem::path current = std::filesystem::current_path(error);
    if (error) {
        return {};
    }
    for (int depth = 0; depth < 8; ++depth) {
        const std::filesystem::path protocol =
            current / "docs" / "evaluation" / "protocol-phase6.md";
        const std::filesystem::path cmake = current / "CMakeLists.txt";
        if (std::filesystem::is_regular_file(protocol) &&
            std::filesystem::is_regular_file(cmake)) {
            return current;
        }
        if (!current.has_parent_path() || current.parent_path() == current) {
            break;
        }
        current = current.parent_path();
    }
    return {};
}

std::string strip_cr(std::string text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        if (ch != '\r') {
            out.push_back(ch);
        }
    }
    return out;
}

bool read_file(const std::filesystem::path& path, std::string& contents) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    contents = buffer.str();
    return true;
}

bool protocol_is_committed(const std::filesystem::path& repo_root) {
    const std::filesystem::path protocol =
        repo_root / "docs" / "evaluation" / "protocol-phase6.md";
    std::string working;
    if (!read_file(protocol, working)) {
        std::cerr << "Live sweep refused: protocol-phase6.md is missing.\n";
        return false;
    }

    const std::string command =
        "git -C \"" + repo_root.string() +
        "\" show HEAD:docs/evaluation/protocol-phase6.md";
#ifdef _WIN32
    FILE* pipe = _popen(command.c_str(), "r");
#else
    FILE* pipe = popen(command.c_str(), "r");
#endif
    if (pipe == nullptr) {
        std::cerr << "Live sweep refused: could not query git for the committed protocol.\n";
        return false;
    }

    std::string committed;
    std::array<char, 4096> chunk{};
    while (std::fgets(chunk.data(), static_cast<int>(chunk.size()), pipe) !=
           nullptr) {
        committed.append(chunk.data());
    }
#ifdef _WIN32
    const int status = _pclose(pipe);
#else
    const int status = pclose(pipe);
#endif
    if (status != 0 || committed.empty()) {
        std::cerr << "Live sweep refused: docs/evaluation/protocol-phase6.md "
                     "is not committed at HEAD.\n";
        return false;
    }

    if (strip_cr(working) != strip_cr(committed)) {
        std::cerr << "Live sweep refused: working-tree protocol-phase6.md "
                     "does not match the committed file.\n";
        return false;
    }
    return true;
}

bool path_is_inside(const std::filesystem::path& inner,
                    const std::filesystem::path& outer) {
    std::error_code error;
    const std::filesystem::path inner_canon =
        std::filesystem::weakly_canonical(inner, error);
    if (error) {
        return true;
    }
    const std::filesystem::path outer_canon =
        std::filesystem::weakly_canonical(outer, error);
    if (error) {
        return true;
    }
    const std::string inner_text = inner_canon.generic_string();
    const std::string outer_text = outer_canon.generic_string();
    if (inner_text == outer_text) {
        return true;
    }
    const std::string prefix = outer_text + "/";
    return inner_text.compare(0, prefix.size(), prefix) == 0;
}

constexpr const char* kCsvHeader =
    "experiment,mode,seed,bandwidth_mbps,queue_capacity,deadline_multiplier,"
    "generated,C1,C2,N1,N2,N3,N4,N5,N6,N7,N8,R,dcr,dcr_all,invariant\n";

void write_row(std::ostream& out,
               const ExperimentCell& cell,
               const PipelineResult& result,
               std::uint64_t generated) {
    const OutcomeCounts& c = result.counts;
    const std::uint64_t denom = c.dcr_denominator();
    out << experiment_name(cell.experiment) << ',' << mode_name(cell.mode) << ','
        << cell.seed << ',' << csv_number(cell.simulated_link_mbps) << ','
        << cell.queue_capacity << ',' << csv_number(cell.deadline_multiplier)
        << ',' << generated << ',' << c.c1 << ',' << c.c2 << ',' << c.n1 << ','
        << c.n2 << ',' << c.n3 << ',' << c.n4 << ',' << c.n5 << ',' << c.n6
        << ',' << c.n7 << ',' << c.n8 << ',' << c.r << ','
        << csv_ratio(c.compliant(), denom) << ','
        << csv_ratio(c.compliant(), generated) << ','
        << (result.invariant_holds ? "PASS" : "FAIL") << '\n';
}

}  // namespace

std::vector<Frame> generate_phase6_stream(std::uint64_t seed, double horizon_s) {
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::uniform_int_distribution<std::size_t> size_dist(4096, 65536);

    std::vector<Frame> frames;
    std::uint64_t id = 0;
    // Integer ticks avoid 0.1 accumulation landing a frame at t = 10.0.
    // Protocol window is [0.0, 10.0).
    for (std::uint64_t tick = 0; tick < 100000; ++tick) {
        const double t = static_cast<double>(tick) * 0.1;
        if (!(t < horizon_s)) {
            break;
        }
        Frame frame;
        frame.frame_id = id++;
        frame.timestamp_s = t;
        frame.deadline_s = t + 0.05 + unit(rng) * 0.45;
        frame.rarity = unit(rng);
        frame.uncertainty = unit(rng);
        frame.criticality = unit(rng);
        frame.similarity_penalty = unit(rng) * 0.5;
        frame.payload.assign(size_dist(rng), 7);
        frames.push_back(std::move(frame));
    }
    return frames;
}

std::vector<ExperimentCell> build_phase6_matrix() {
    std::vector<ExperimentCell> cells;
    const OperatingMode modes[] = {OperatingMode::Fifo, OperatingMode::Guarded,
                                   OperatingMode::GuardedNoFallback};

    const double e1_bandwidths[] = {1.0, 2.0, 5.0, 10.0, 20.0, 50.0};
    for (double bandwidth : e1_bandwidths) {
        for (OperatingMode mode : modes) {
            append_cells(cells, ExperimentId::E1BandwidthSweep, mode, bandwidth,
                         kDefaultQueueCapacity, 1.0, 101, 130);
        }
    }

    const std::size_t e2_capacities[] = {8, 256};
    const double e2_bandwidths[] = {2.0, 10.0};
    for (std::size_t capacity : e2_capacities) {
        for (double bandwidth : e2_bandwidths) {
            append_cells(cells, ExperimentId::E2QueueCapacity,
                         OperatingMode::Guarded, bandwidth, capacity, 1.0, 101,
                         130);
        }
    }

    const double e3_multipliers[] = {0.5, 2.0};
    const double e3_bandwidths[] = {2.0, 10.0};
    for (double multiplier : e3_multipliers) {
        for (double bandwidth : e3_bandwidths) {
            for (OperatingMode mode : modes) {
                append_cells(cells, ExperimentId::E3DeadlineMultiplier, mode,
                             bandwidth, kDefaultQueueCapacity, multiplier, 101,
                             130);
            }
        }
    }

    return cells;
}

int run_experiment(const ExperimentOptions& options) {
    const std::vector<ExperimentCell> matrix = build_phase6_matrix();
    std::cout << "phase6_matrix_cells=" << matrix.size() << "\n";
    if (options.dry_run) {
        std::cout << "dry_run=true; 1,020-run sweep not executed\n";
        return matrix.size() == 1020 ? 0 : 1;
    }

    if (matrix.size() != 1020) {
        std::cerr << "Live sweep refused: matrix size is " << matrix.size()
                  << ", expected 1020.\n";
        return 2;
    }

    const std::filesystem::path repo_root = find_repo_root();
    if (repo_root.empty()) {
        std::cerr << "Live sweep refused: could not locate the repository root.\n";
        return 2;
    }
    if (!protocol_is_committed(repo_root)) {
        return 2;
    }

    std::error_code error;
    const std::filesystem::path output_dir =
        std::filesystem::absolute(options.output_dir, error);
    if (error) {
        std::cerr << "Live sweep refused: invalid output directory.\n";
        return 2;
    }
    if (path_is_inside(output_dir, repo_root)) {
        std::cerr << "Live sweep refused: output directory must be outside the "
                     "git repository: "
                  << output_dir.string() << "\n";
        return 2;
    }

    std::filesystem::create_directories(output_dir, error);
    if (error) {
        std::cerr << "Live sweep refused: could not create output directory.\n";
        return 2;
    }

    std::ofstream e1(output_dir / "e1.csv", std::ios::binary);
    std::ofstream e2(output_dir / "e2.csv", std::ios::binary);
    std::ofstream e3(output_dir / "e3.csv", std::ios::binary);
    std::ofstream all(output_dir / "phase6_runs.csv", std::ios::binary);
    if (!e1 || !e2 || !e3 || !all) {
        std::cerr << "Live sweep refused: could not open result CSV files.\n";
        return 2;
    }
    e1 << kCsvHeader;
    e2 << kCsvHeader;
    e3 << kCsvHeader;
    all << kCsvHeader;

    std::uint64_t executed = 0;
    std::uint64_t passed = 0;

    for (const ExperimentCell& cell : matrix) {
        if (cell.seed < options.seed_begin || cell.seed > options.seed_end) {
            continue;
        }

        PipelineConfig config;
        config.mode = cell.mode;
        config.seed = cell.seed;
        config.simulated_link_mbps = cell.simulated_link_mbps;
        config.packet_loss_percent = 0.5;
        config.queue_capacity = cell.queue_capacity;
        config.ingest_delay_s = 0.0;
        config.horizon_s = kSimulationHorizonS;
        config.deadline_multiplier = cell.deadline_multiplier;
        config.estimates.link_mbps = cell.simulated_link_mbps;
        config.estimates.ack_timeout_s = kAckTimeoutS;
        config.estimates.return_delay_s = 0.010;
        config.estimates.remote_processing_s = 0.005;
        config.estimates.local_processing_s = 0.020;
        config.estimates.valid = true;
        config.weights = ValueWeights{0.30, 0.25, 0.35, 0.10};

        std::vector<Frame> frames =
            generate_phase6_stream(cell.seed, config.horizon_s);
        const std::uint64_t generated =
            static_cast<std::uint64_t>(frames.size());

        OffloadPipeline pipeline(config);
        const PipelineResult result = pipeline.run(std::move(frames));
        ++executed;

        const std::uint64_t accounted = result.counts.generated();
        if (!result.invariant_holds || accounted != generated) {
            std::cerr << "INVARIANT VIOLATION: experiment="
                      << experiment_name(cell.experiment)
                      << " mode=" << mode_name(cell.mode)
                      << " seed=" << cell.seed
                      << " bandwidth=" << cell.simulated_link_mbps
                      << " capacity=" << cell.queue_capacity
                      << " multiplier=" << cell.deadline_multiplier
                      << " generated=" << generated
                      << " accounted=" << accounted << "\n";
            return 3;
        }
        ++passed;

        write_row(all, cell, result, generated);
        switch (cell.experiment) {
            case ExperimentId::E1BandwidthSweep:
                write_row(e1, cell, result, generated);
                break;
            case ExperimentId::E2QueueCapacity:
                write_row(e2, cell, result, generated);
                break;
            case ExperimentId::E3DeadlineMultiplier:
                write_row(e3, cell, result, generated);
                break;
        }
    }

    std::cout << "live_runs=" << executed << "\n";
    std::cout << "invariant_passed=" << passed << "\n";
    std::cout << "output_dir=" << output_dir.string() << "\n";
    return executed == passed && executed > 0 ? 0 : 4;
}

}  // namespace offload
