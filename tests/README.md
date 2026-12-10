# Siters Test Suite

This directory contains unit tests and GUI tests for the Siters PDF viewer application.

## Test Types

### 1. Unit Tests (CMocka)

Located in: `tests/unit/` (per-module suites), aggregate runner in `tests/unit/test_runner.c`

**Description:** Unit tests for core functionality using CMocka mocking framework.
The 39 tests are split into one file per module so each suite lives next to the
code it covers. Shared pieces live in `test_common.h` (headers for every suite),
`test_mocks.c/h` (the `__wrap_*` GTK stubs and `setup`/`teardown`), and
`test_util.c/h` (minimal-PDF writers and the shared `tests_log_dir`).
`test_core.c` is the only translation unit that `#include`s `src/main.c`, so
the self-pipe signal-handling internals are exercised from exactly one place.

**Suites included:**
- `test_window.c` - `create_main_window()` (6 tests)
- `test_links.c` - `has_link_at()` and `is_safe_link_scheme()` (6)
- `test_view.c` - `widget_to_page_coords()`, `cache_evict_idx()`, `clamp_double_to_int()` (6)
- `test_search.c` - `search_free()` and search hit-count clamping (3)
- `test_outline.c` - outline depth guard (3)
- `test_log.c` - hardened logging (3)
- `test_sessions.c` - session rename with a highlighted document row (1)
- `test_scroll.c` - scroll-driven page tracking and row layout (4)
- `test_document_state.c` - fresh-open vs session-restore state (4)
- `test_tab_lifecycle.c` - shared teardown helpers (`unload_tab_document`, `free_page_cached_arrays`) (2)
- `test_core.c` - async-signal-safe termination (1)

**Building unit tests:**
```bash
make -f Makefile.tests build-unit-tests
```

**Running unit tests:**
```bash
make -f Makefile.tests run-unit-tests
```

**Requirements:**
- GCC or Clang compiler
- CMocka library (`libcmocka-dev` on Ubuntu/Debian)
- GTK+3 development files (`libgtk-3-dev`)
- MuPDF development files

**Install dependencies (Ubuntu/Debian):**
```bash
sudo apt install libcmocka-dev libgtk-3-dev
# MuPDF: build from source (see Makefile.tests for MUPDF_DIR)
```

### 2. GUI Tests (Dogtail)

Located in: `tests/gui/`

**Description:** GUI tests use Dogtail and AT-SPI to cover application startup,
toolbar/sidebar behavior, PDF opening, and session management. Shared startup,
configuration isolation, accessibility helpers, and X11 input helpers live in
separate support modules. Session tests initialize their own configuration and
do not depend on test execution order.

**Running GUI tests:**
```bash
make -f Makefile.tests run-gui-tests
# Or run unittest discovery directly:
python3 -m unittest discover -s tests/gui -t tests -v
```

**Requirements:**
- Python 3, Dogtail, PyAtSpi, and PyGObject
- A working X11 display and AT-SPI accessibility daemon
- `xwininfo`, `wmctrl`, and Python Xlib for the PDF file chooser input helpers

GUI tests skip when the display or app startup is unavailable. Some AT-SPI
checks may also skip when the accessibility bridge cannot find the app.

**Run with Xvfb (headless):**
```bash
sudo apt install xvfb
xvfb-run -a python3 -m unittest discover -s tests/gui -t tests -v
```

## Configuration Isolation

The config file lives at `~/.config/siters/siters.json` by default.
When developing or running the GUI tests, **set `SITERS_CONFIG_DIR`** to
a different directory so the dev build never touches your real config:

```bash
# Build and run with isolated config
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
SITERS_CONFIG_DIR=/tmp/siters-dev ./build/siters
```

The GUI tests already do this automatically –
`SitersGUITestCase.setUpClass` creates a temp directory and sets
`SITERS_CONFIG_DIR` before any test method runs, then `tearDownClass`
cleans it up.

## Using CMake

Instead of Makefile, you can use CMake:

```bash
# Configure
cmake -B build

# Build
cmake --build build

# Run tests
ctest --test-dir build --verbose
```

**Using CMake:**
```bash
cmake -B build && cmake --build build && ctest --test-dir build --verbose
```

## Running All Tests

cmake commands need to be run in order to access build files in the ./build directory.

**Using Makefile:**
```bash
make -f Makefile.tests test          # Run unit tests only
make -f Makefile.tests run-gui-tests # Run GUI tests
make -f Makefile.tests all           # Display help
```

## CI/CD Integration

### GitHub Actions Example

```yaml
name: Tests
on: [push, pull_request]

jobs:
  unit-tests:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v2
      - name: Install dependencies
        run: sudo apt install libcmocka-dev libgtk-3-dev
      - name: Build and test
        run: make -f Makefile.tests run-unit-tests

  gui-tests:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v2
      - name: Install dependencies
        run: |
          sudo apt install libgtk-3-dev
          pip install dogtail python3-pyatspi
      - name: Build and test
        run: make -f Makefile.tests run-gui-tests
```

## Test Output

### Unit Tests Output Example:
```
[==========] Running 39 test(s).
[       OK ] test_create_main_window_calls_gtk_window_new
[       OK ] test_has_link_at_inside_rectangle
[       OK ] test_widget_to_page_coords_inside_page
...
[==========] 39 test(s) run.
[  PASSED  ] 39 test(s).
```

### GUI Tests Output Example:
```
test_application_is_process (gui.test_basic.TestSitersBasicOperation) ... ok
test_application_starts (gui.test_basic.TestSitersBasicOperation) ... ok
...
```

## Troubleshooting

### CMocka tests won't compile
- Ensure `libcmocka-dev` is installed
- Check that pkg-config can find cmocka: `pkg-config --cflags cmocka`

### GUI tests can't find the application
- Ensure the application is built: `make -f Makefile.tests build-app`
- Check that the app is in PATH or use absolute path
- Verify AT-SPI is running: `ps aux | grep at-spi`

### AT-SPI not available
- Install AT-SPI daemon: `sudo apt install at-spi2-core`
- Start service: `systemctl --user start at-spi-dbus-bus.service`

### Tests timeout or fail
- Check system resources (CPU, memory)
- Increase timeouts in test files if necessary
- Run one test module: `python3 -m unittest discover -s tests/gui -t tests -p 'test_sessions.py' -v`

## Adding New Tests

### Adding Unit Tests (CMocka)

1. Add a new test function to the matching suite in `tests/unit/` (e.g. a
   `widget_to_page_coords()` test goes in `test_view.c`). Test functions are
   `void test_...(void **state)` (external linkage) so the runner can call them:
```c
void test_new_feature(void **state) {
    (void) state;

    // Setup
    // Test code

    assert_int_equal(expected, actual);
}
```

2. Declare the function in `tests/unit/test_runner.c` and register it in the
   `tests[]` array:
```c
void test_new_feature(void **state);

...
        cmocka_unit_test(test_new_feature),
```

### Adding GUI Tests (Dogtail)

1. Add a test class to the relevant module under `tests/gui/` (or create a
   focused `test_*.py` module):
```python
class TestNewFeature(SitersGUITestCase):
    def test_new_behavior(self):
        try:
            siters_app = root.application("siters")
            # Test code
            self.assertTrue(condition)
        except Exception as e:
            self.fail(f"Test failed: {e}")
```

2. Unittest discovery will find the class and its `test_*` methods automatically.

## Resources

- [CMocka Documentation](https://cmocka.org/)
- [Dogtail Documentation](https://accessibility.dev/dogtail/)
- [AT-SPI Specification](https://wiki.gnome.org/Accessibility)
- [GTK+ Documentation](https://developer.gnome.org/gtk3/)
