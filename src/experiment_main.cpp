#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

#include "offload/experiment.hpp"

namespace {

void print_usage(const char* argv0) {
    std::cerr << "Usage: " << argv0
              << " [--dry-run | --live] [--output-dir DIR]"
              << " [--seed-begin N] [--seed-end N]\n";
}

bool parse_u64(const std::string& text, std::uint64_t& value) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0') {
        return false;
    }
    value = static_cast<std::uint64_t>(parsed);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    offload::ExperimentOptions options;
    options.dry_run = true;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            print_usage(argv[0]);
            return 0;
        }
        if (argument == "--dry-run") {
            options.dry_run = true;
            continue;
        }
        if (argument == "--live") {
            options.dry_run = false;
            continue;
        }
        if (argument == "--output-dir" && i + 1 < argc) {
            options.output_dir = argv[++i];
            continue;
        }
        if (argument == "--seed-begin" && i + 1 < argc) {
            if (!parse_u64(argv[++i], options.seed_begin)) {
                std::cerr << "Invalid --seed-begin\n";
                return 1;
            }
            continue;
        }
        if (argument == "--seed-end" && i + 1 < argc) {
            if (!parse_u64(argv[++i], options.seed_end)) {
                std::cerr << "Invalid --seed-end\n";
                return 1;
            }
            continue;
        }
        std::cerr << "Unknown argument: " << argument << "\n";
        print_usage(argv[0]);
        return 1;
    }

    if (options.seed_begin > options.seed_end) {
        std::cerr << "seed-begin must be <= seed-end\n";
        return 1;
    }

    return offload::run_experiment(options);
}
