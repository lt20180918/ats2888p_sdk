#!/bin/bash
#
# NVRAM Test Build Script
# Builds and runs NVRAM driver tests

set -e

# Configuration
PROJECT_ROOT=${1:-y:/falcon2_ref_sdk}
BUILD_DIR=${2:-build/nvram_test}
TEST_APP=${3:-test_nvram_acts}

echo "Building NVRAM driver tests..."
echo "Project root: $PROJECT_ROOT"
echo "Build directory: $BUILD_DIR"

# Create build directory
mkdir -p $BUILD_DIR
cd $BUILD_DIR

# Configure with test options
cmake -GNinja $PROJECT_ROOT \
    -DBOARD=qemu_cortex_m3 \
    -DCONF_FILE=$PROJECT_ROOT/hal/actions/drivers/nvram/test_nvram_acts.conf \
    -DOVERLAY_CONFIG=$PROJECT_ROOT/hal/actions/drivers/nvram/test_nvram_acts.conf

# Build the tests
echo "Building test application..."
ninja $TEST_APP

# Run tests on QEMU if available
if command -v qemu-system-arm &> /dev/null; then
    echo "Running NVRAM tests on QEMU..."
    ninja run
else
    echo "QEMU not found. Tests built but not executed."
    echo "To run tests manually:"
    echo "  qemu-system-arm -machine cortex-m3 -kernel zephyr/zephyr.elf -nographic"
fi

echo "Test build completed successfully!"