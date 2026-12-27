# GPU Selective Offload Pipeline

This is a CPU-only C++17 simulation. It generates synthetic sensor frames, scores each frame with a fixed formula, queues frames by priority, and checks whether the remaining deadline is long enough to finish the work. A frame that passes the check is sent on a simulated link. A frame that fails the check is processed locally, unless local fallback is turned off. There is no GPU code in this repository.

## Prerequisites

Run these commands in an Ubuntu shell, including WSL Ubuntu.

You need CMake 3.20 or newer, a C++17 compiler, Ninja, Git, and Python 3.

```bash
sudo apt-get update
sudo apt-get install -y cmake ninja-build g++ git python3
```

If the packages are already installed, apt reports that they are already the newest version. Confirm they are installed:

```bash
dpkg -l cmake ninja-build g++ git python3
```

Expected output includes these installed packages. Version numbers on your machine may differ.

```text
+-- Desired=Unknown/Install/Remove/Purge/Hold
|+- Status=Not/Inst/Conf-files/Unpacked/halF-conf/Half-inst/trig-aWait/Trig-pend
||+ Err?=(none)/Reinst-required (Status,Err: uppercase=bad)
||| Name           Version             Architecture Description
+++-==============-===================-============-=========================================================================
ii  cmake          4.2.3-2ubuntu2      amd64        cross-platform, open-source make system
ii  g++            4:15.2.0-5ubuntu1   amd64        GNU C++ compiler
ii  git            1:2.53.0-1ubuntu1.2 amd64        fast, scalable, distributed revision control system
ii  ninja-build    1.13.2-1            amd64        small build system closest in spirit to Make
ii  python3        3.14.3-0ubuntu2     amd64        interactive high-level object-oriented language (default python3 version)
```

Confirm the tools are on PATH:

```bash
cmake --version
g++ --version
ninja --version
python3 --version
git --version
```

Expected output looks like this. Version numbers on your machine may differ.

```text
cmake version 4.2.3

CMake suite maintained and supported by Kitware (kitware.com/cmake).
g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0
Copyright (C) 2025 Free Software Foundation, Inc.
This is free software; see the source for copying conditions.  There is NO
warranty; not even for MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

1.13.2
Python 3.14.4
git version 2.53.0
```

## Build

From the repository root:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

A successful configure ends like this:

```text
-- The CXX compiler identification is GNU 15.2.0
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/bin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (1.9s)
-- Generating done (0.0s)
-- Build files have been written to: .../build
```

Then compile:

```bash
cmake --build build
```

A successful build ends like this:

```text
[1/32] Building CXX object CMakeFiles/offload_core.dir/src/attempt_key.cpp.o
[2/32] Building CXX object CMakeFiles/offload_core.dir/src/event_selector.cpp.o
...
[31/32] Linking CXX executable test_offload_worker
[32/32] Linking CXX executable test_accounting_invariant
```

The two programs you will run are `build/offload_pipeline` and `build/offload_sweep`.

## Unit tests

```bash
ctest --test-dir build --output-on-failure
```

Success looks like this:

```text
Test project .../build
    Start 1: event_selector
1/9 Test #1: event_selector ...................   Passed    0.00 sec
    Start 2: priority_queue
2/9 Test #2: priority_queue ...................   Passed    0.00 sec
    Start 3: offload_worker
3/9 Test #3: offload_worker ...................   Passed    0.00 sec
    Start 4: pipeline
4/9 Test #4: pipeline .........................   Passed    0.00 sec
    Start 5: outcome_precedence
5/9 Test #5: outcome_precedence ...............   Passed    0.00 sec
    Start 6: horizon_boundary
6/9 Test #6: horizon_boundary .................   Passed    0.00 sec
    Start 7: cross_mode_identity
7/9 Test #7: cross_mode_identity ..............   Passed    0.00 sec
    Start 8: retry_exhaustion
8/9 Test #8: retry_exhaustion .................   Passed    0.00 sec
    Start 9: accounting_invariant
9/9 Test #9: accounting_invariant .............   Passed    0.00 sec

100% tests passed, 0 tests failed out of 9

Total Test time (real) =   0.02 sec
```

If a test fails, CTest prints the failing test name. Fix that before you trust any later output.

## Simple demo

`offload_pipeline` generates 100 synthetic frames with a fixed seed, applies one selection policy, and prints one line of counts. This demo does not write CSV files. It does not run the three evaluation modes.

```bash
./build/offload_pipeline --frames 100 --budget-bytes 262144 --policy combined
```

Exact output:

```text
policy=combined frames=100 selected=64 bytes_generated=262144 bytes_sent=262144 deadline_misses=0
```

`selected` is the number of frames that were queued and handed to the sender. `bytes_sent` cannot exceed `--budget-bytes`. Each demo payload is 4096 bytes, so a 262144-byte budget holds 64 frames.

Run the same command with a different policy:

```bash
./build/offload_pipeline --frames 100 --budget-bytes 262144 --policy random
```

Exact output:

```text
policy=random frames=100 selected=45 bytes_generated=184320 bytes_sent=184320 deadline_misses=1
```

Compare `selected`, `bytes_sent`, and `deadline_misses`. Other policy names are `upload-all`, `fifo`, `value-only`, and `deadline-only`.

## Evaluation binary

`offload_sweep` runs the Phase 6 matrix. By default it only counts the matrix cells and does not execute them:

```bash
./build/offload_sweep
```

Output:

```text
phase6_matrix_cells=1020
dry_run=true; 1,020-run sweep not executed
```

A live run needs `--live`. The output directory must sit outside the git repository. Git must be able to read the committed protocol file `docs/evaluation/protocol-phase6.md`.

This command runs one seed only. It finishes quickly:

```bash
./build/offload_sweep --live --output-dir ../eval-output-quick --seed-begin 101 --seed-end 101
```

Output:

```text
phase6_matrix_cells=1020
live_runs=34
invariant_passed=34
output_dir=.../eval-output-quick
```

One seed produces 34 runs: 18 from E1, 4 from E2, and 12 from E3. Omit the seed flags to run seeds 101 through 130. That is the full 1,020-run matrix.

The live run writes four CSV files into the output directory.

### What each file is

`phase6_runs.csv` holds every executed row from E1, E2, and E3. Open this file first if you only open one.

`e1.csv` holds the bandwidth sweep. Link speed is 1, 2, 5, 10, 20, or 50 megabits per second. Queue capacity is 64. Deadline multiplier is 1. Modes are fifo, guarded, and guarded-nofallback.

`e2.csv` holds the queue-capacity sweep. Capacity is 8 or 256. Link speed is 2 or 10 megabits per second. Only the guarded mode runs.

`e3.csv` holds the deadline-multiplier sweep. The multiplier is 0.5 or 2.0. Link speed is 2 or 10 megabits per second. All three modes run. A multiplier of 0.5 halves the time each frame has before its deadline. A multiplier of 2.0 doubles that time.

All four files use the same header.

```text
experiment,mode,seed,bandwidth_mbps,queue_capacity,deadline_multiplier,generated,C1,C2,N1,N2,N3,N4,N5,N6,N7,N8,R,dcr,dcr_all,invariant
```

One data row is one run: one experiment, one mode, one seed, and one set of numeric settings.

Example rows from a one-seed run:

```text
E1,fifo,101,1,64,1,100,2,0,30,32,0,0,0,0,36,0,0,0.02,0.02,PASS
E1,guarded,101,1,64,1,100,31,58,8,0,0,2,1,0,0,0,0,0.89000000000000001,0.89000000000000001,PASS
E1,guarded-nofallback,101,1,64,1,100,32,0,8,0,0,0,0,0,0,60,0,0.32000000000000001,0.32000000000000001,PASS
```

Read the first guarded row like this. Experiment E1. Mode guarded. Seed 101. Link 1 Mbps. Queue capacity 64. Deadline multiplier 1. The run generated 100 frames. 31 finished on time remotely. 58 finished on time locally. 8 were already late when selected. 2 started local work in time but finished late. 1 could not start local work before the deadline. The other outcome counts are 0. DCR is 0.89. The last field is PASS.

### Columns

`experiment` is E1, E2, or E3.

`mode` is fifo, guarded, or guarded-nofallback.

fifo sends frames in arrival order. It does not score them. It does not run the deadline check. It does not process locally.

guarded scores frames, queues by priority, checks the deadline, sends if the check passes, and processes locally if the check fails.

guarded-nofallback is the same as guarded, except a failed deadline check is recorded as N8 and the frame is not processed locally.

`seed` is the random seed that built the synthetic frame stream. The same seed produces the same frames for every mode.

`bandwidth_mbps` is the simulated link speed.

`queue_capacity` is how many frames the waiting queue can hold.

`deadline_multiplier` scales each frame's allowed time.

`generated` is how many frames the run created. In the current generator that number is 100 for a 10-second run.

The next eleven columns are outcome counts. Every generated frame gets exactly one of these codes.

C1: the frame was sent and finished on or before its deadline.

C2: the frame was processed locally and finished on or before its deadline.

N1: the deadline had already passed when the frame was selected. It never entered the queue.

N2: the frame was sent, but it finished after its deadline.

N3: a chunk of the frame failed three send attempts.

N4: local processing started in time, but it finished after the deadline.

N5: the local processor was still busy at the deadline, so processing could not start in time.

N6: the frame was waiting in the queue and a strictly higher-priority frame pushed it out.

N7: the 10-second run ended while the frame was still waiting, sending, or being processed.

N8: guarded-nofallback rejected the frame at the deadline check. Local processing was disabled.

R: the queue was full and the new frame was not higher priority than the lowest frame already waiting, so the new frame was refused.

`dcr` is the deadline compliance rate:

```text
DCR = (C1 + C2) / (C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8)
```

C1 and C2 are the successes. N1 through N8 are the misses. R is left out of this fraction. A DCR of 1 means every counted frame finished on time. On the guarded example row above, the DCR denominator is 100, so 0.89 means 89 frames finished on time.

`dcr_all` uses the same numerator, but divides by `generated`:

```text
DCR_all = (C1 + C2) / generated
```

If R is 0, `dcr` and `dcr_all` match.

`invariant` is PASS or FAIL. PASS means the eleven outcome counts add up to `generated`.

### Check the accounting invariant

Every generated frame must receive exactly one outcome. The identity is:

```text
C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated
```

Quick check: look at the last column. Every data row must say PASS.

Manual check on the first guarded example row:

```text
31 + 58 + 8 + 0 + 0 + 2 + 1 + 0 + 0 + 0 + 0 = 100
```

That equals `generated`.

Script check:

```bash
python3 scripts/verify_accounting.py ../eval-output-quick/phase6_runs.csv
```

A clean file prints one PASS line per data row, then:

```text
PASS: row 2: C1=2 + C2=0 + N1=30 + N2=32 + N3=0 + N4=0 + N5=0 + N6=0 + N7=36 + N8=0 + R=0 = 100 (generated=100)
PASS: row 3: C1=31 + C2=58 + N1=8 + N2=0 + N3=0 + N4=2 + N5=1 + N6=0 + N7=0 + N8=0 + R=0 = 100 (generated=100)
...
PASS: row 35: C1=100 + C2=0 + N1=0 + N2=0 + N3=0 + N4=0 + N5=0 + N6=0 + N7=0 + N8=0 + R=0 = 100 (generated=100)
ALL ROWS PASS
```

If any row fails, do not use that CSV.

## Source layout

`src/` holds the implementation. `main.cpp` is the demo. `experiment_main.cpp` is `offload_sweep`.

`include/offload/` holds the headers.

`tests/` holds the CTest programs.

`docs/` holds the architecture notes and the Phase 6 protocol.

## Scoring formula

Each frame carries four numbers. The selector clamps each one into the range 0 to 1.

R_i is rarity.

U_i is uncertainty.

C_i is safety criticality.

A_i is similarity to recent frames. It is a redundancy penalty.

The value score is:

```text
S_i = 0.30 * R_i + 0.25 * U_i + 0.35 * C_i - 0.10 * A_i
```

D_i is the remaining time until the deadline, in seconds. If that remaining time is below 0.001 seconds, D_i is set to 0.001. If the deadline has already passed, the frame is N1 and is not queued.

The scheduling priority is:

```text
P_i = S_i / D_i
```

Higher P_i leaves the queue first. Equal priorities keep arrival order.

The deadline check used before a remote send is:

```text
T_tx + T_remote + N_chunks * T_ret <= D_i
```

T_tx is the time to send the payload at the simulated link speed. T_remote is remote processing time. N_chunks is the payload size split into chunks of at most 65536 bytes. T_ret is the return delay per chunk. If the left side is larger than D_i, guarded mode processes the frame locally. guarded-nofallback records N8.
