#!/usr/bin/env bash
# Builds the project (program and tests) and runs every test.
# Usage: ./run_tests.sh
set -euo pipefail

# Always run from the repository root, even if called from elsewhere.
cd "$(dirname "$0")"

./build.sh

echo
echo "===== Running tests ====="
ctest --test-dir build --output-on-failure
