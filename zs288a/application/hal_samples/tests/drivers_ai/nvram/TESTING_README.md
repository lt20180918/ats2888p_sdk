# NVRAM Driver Testing

This directory contains comprehensive test cases for the Actions Semiconductor ZS313AH_G12 NVRAM driver, based on the official test requirements document.

## Test Structure

### Priority Levels

- **P0 (Critical)**: 41 test cases - Core functionality (read/write/erase, partition access, size constraints)
- **P1 (Important)**: 35 test cases - Advanced functionality (data integrity, multiple items, boundary conditions)  
- **P2 (Enhanced)**: 12 test cases - Extended functionality (stress testing, error recovery)

### Test Categories

1. **Partition Access Tests** (`nvram_p0_partition`)
   - User partition read/write/erase
   - Factory read-only partition permissions
   - Factory write-read partition operations

2. **Basic Functionality Tests** (`nvram_p0_basic`)
   - Different data patterns (increment, decrement, fixed, random)
   - Various item sizes (16B to 512B)
   - Multiple write operations
   - Write-erase-read sequences

3. **Data Integrity Tests** (`nvram_p1_integrity`)
   - CRC and hash validation
   - Data consistency checks

4. **Multiple Item Tests** (`nvram_p1_multiple`)
   - Concurrent multiple item operations
   - Item-specific data patterns

5. **Boundary Condition Tests** (`nvram_p1_boundary`)
   - Zero-length data handling
   - Non-existent item access
   - Empty partition reading

## Prerequisites

- Zephyr RTOS development environment
- CMake and Ninja build systems
- QEMU for emulation testing (optional)
- Python 3 for test automation scripts

## Building and Running Tests

### Using the Build Scripts

**Linux/macOS:**
```bash
cd hal/actions/drivers/nvram
chmod +x test_build.sh
./test_build.sh
```

**Windows:**
```cmd
cd hal\actions\drivers\nvram
test_build.cmd
```

### Manual Build Steps

1. Configure the build:
```bash
mkdir build/nvram_test
cd build/nvram_test
cmake -GNinja ../../../.. \
    -DBOARD=qemu_cortex_m3 \
    -DCONF_FILE=hal/actions/drivers/nvram/test_nvram_acts.conf
```

2. Build the tests:
```bash
ninja test_nvram_acts
```

3. Run tests on QEMU:
```bash
ninja run
```

## Test Configuration

The test configuration (`test_nvram_acts.conf`) includes:

- ZTest framework enabled
- NVRAM driver configuration
- Increased stack sizes for testing
- Debug logging enabled
- Test pattern support
- Extended timeout settings

## Test Coverage

### P0 Priority Coverage (Critical Functions)

| Test Category | Test Cases Covered | Status |
|---------------|-------------------|--------|
| Partition Access | DDT_1_001 to DDT_1_012 | ✅ |
| Basic Read/Write | DDT_3_001 to DDT_3_012 | ✅ |
| Size Constraints | DDT_2_001 to DDT_2_017 | ⚠️ Partial |

### P1 Priority Coverage (Important Functions)

| Test Category | Test Cases Covered | Status |
|---------------|-------------------|--------|
| Data Integrity | DDT_7_001 to DDT_7_008 | ✅ |
| Multiple Items | DDT_5_001 to DDT_5_008 | ✅ |
| Boundary Conditions | DDT_6_001 to DDT_6_011 | ⚠️ Partial |

## Expected Results

- **P0 Tests**: Must pass 100%
- **P1 Tests**: Recommend ≥95% pass rate  
- **P2 Tests**: Optional based on requirements

## Debugging Failed Tests

1. Check test output for specific failure details
2. Enable debug logging: `CONFIG_NVRAM_CONFIG_LOG_LEVEL_DBG=y`
3. Verify NVRAM hardware configuration
4. Check partition permissions in device tree

## Adding New Tests

1. Follow the priority classification (P0/P1/P2)
2. Use existing test patterns and utilities
3. Add to appropriate test suite
4. Update test statistics tracking

## Test Results Analysis

After test execution, the framework provides:
- Individual test pass/fail status
- Test execution time
- Memory usage statistics
- Coverage statistics by priority level

## Support

For test-related issues, refer to:
- Zephyr test framework documentation
- NVRAM driver source code comments
- Test requirements document: `ZS313AH_G12_NVRAM驱动测试需求文档_V1.0.docm`