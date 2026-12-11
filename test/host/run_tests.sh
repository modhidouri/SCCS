#!/usr/bin/env bash
# Host-side logic test (no ESP32, no PlatformIO toolchain needed): needs only g++.
# Usage:  bash test/host/run_tests.sh      (from the project root)
set -e
cd "$(dirname "$0")/../.."
g++ -std=gnu++17 -DARDUINO=10812 -Wall -Wextra -Itest/host/mock -Iinclude \
    test/host/test_sim.cpp test/host/mock/mock_impl.cpp -o /tmp/sccs_sim
/tmp/sccs_sim          > /tmp/sccs_serial_log.txt
/tmp/sccs_sim rollover > /dev/null
echo "Serial log of the simulated run: /tmp/sccs_serial_log.txt"
