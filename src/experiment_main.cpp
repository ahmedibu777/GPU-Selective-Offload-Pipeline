#include "offload/experiment.hpp"

int main() {
    offload::ExperimentOptions options;
    options.dry_run = true;
    return offload::run_experiment(options);
}
