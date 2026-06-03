# Deadline Monitoring Unit Tests

Unit tests for the deadline monitoring feature.

## Test Files

### test-service-deadline.c

Tests core deadline monitoring logic:

- **test_deadline_create** - Creating deadline structs
- **test_deadline_find** - Finding deadlines by name
- **test_deadline_timing_validation** - Min/max bounds checking
- **test_deadline_state_transitions** - State machine logic
- **test_deadline_memory_management** - Allocation/deallocation
- **test_deadline_concurrent** - Multiple active deadlines
- **test_deadline_limits** - Configuration validation
- **test_deadline_name_validation** - Name format checking
- **test_deadline_elapsed_time** - Time calculation

### test-deadline-config.c

Tests configuration file parsing:

- **test_parse_deadline_valid** - Valid deadline syntax
- **test_parse_deadline_multiple** - Multiple Deadline= entries
- **test_parse_deadline_time_units** - us/ms/s/min parsing
- **test_parse_deadline_update** - Updating existing deadline
- **test_parse_deadline_invalid** - Error handling for bad configs
- **test_parse_deadline_edge_cases** - Boundary conditions

## Building Tests

These tests are part of the systemd test suite. Build with meson:

```bash
cd systemd
meson setup build
meson compile -C build

# Build specific tests
meson compile -C build test-service-deadline
meson compile -C build test-deadline-config
```

## Running Tests

Run individual tests:

```bash
./build/test-service-deadline
./build/test-deadline-config
```

Run with verbose output:

```bash
./build/test-service-deadline --log-level=debug
```

Run all tests:

```bash
meson test -C build
```

Run deadline-specific tests:

```bash
meson test -C build --suite deadline
```

## Test Coverage

The tests cover:

✓ Deadline creation and deletion  
✓ Deadline lookup by name  
✓ Multiple concurrent deadlines  
✓ Timing validation (underrun/overrun)  
✓ State transitions  
✓ Memory management (no leaks)  
✓ Configuration parsing  
✓ Invalid input handling  
✓ Edge cases (min==max, very small/large durations)  
✓ Time unit parsing (us, ms, s, min)  
✓ Deadline updates  
✓ Name validation  

## Expected Test Results

All tests should pass:

```
test-service-deadline: 9/9 tests passed
test-deadline-config: 6/6 tests passed
```

## Integration Tests

See `test/deadline-test.c` for integration testing with a real service.

## Debugging Failed Tests

If tests fail:

1. Run with debug logging:
   ```bash
   ./build/test-service-deadline --log-level=debug
   ```

2. Check for memory leaks:
   ```bash
   valgrind ./build/test-service-deadline
   ```

3. Run under GDB:
   ```bash
   gdb ./build/test-service-deadline
   (gdb) run
   ```

## Adding New Tests

To add a new test:

1. Add TEST(test_name) block to appropriate file
2. Use assert_se() for assertions
3. Clean up resources with _cleanup_ attributes
4. Rebuild and verify test passes

Example:

```c
TEST(my_new_test) {
        ServiceDeadline *d;
        
        d = new(ServiceDeadline, 1);
        assert_se(d);
        
        /* Test logic here */
        
        free(d);
}
```

## Test Utilities

- `assert_se()` - Assert with side effects
- `ASSERT_STREQ()` - String equality
- `ASSERT_NULL()` - NULL check
- `_cleanup_()` - Automatic cleanup
- `LIST_FOREACH()` - Iterate linked list
- `DEFINE_TEST_MAIN()` - Test entry point
