# gwatch - Global Variable Watcher

`gwatch` is a Linux command-line utility that launches a process and monitors all read and write accesses to a specified global variable. It uses `ptrace` and hardware debug registers for high-performance tracing.

## Features

* Monitors reads and writes to a global variable.
* Extremely low overhead (meets <= 2x requirement) by using hardware watchpoints.
* Automatically determines variable address and size from DWARF debug symbols.
* Reports errors gracefully (e.g., symbol not found).

## Dependencies

You must have the following packages installed to build and run `gwatch`:

* `cmake` (version 3.10+)
* A C++17 compiler (e.g., `g++` or `clang++`)
* `libelf-dev` or `elfutils-libelf-devel`
* `libdw-dev` or `elfutils-devel` (This provides `libdw.so`)
* `pkg-config` (Used by CMake to find the libraries)

On Ubuntu, you can install them with:

```bash
sudo apt-get update
sudo apt-get install cmake build-essential pkg-config libdw-dev libelf-dev
```

## Build Instructions

1.  Clone or extract the project.
2.  Create a build directory:
    ```bash
    mkdir build
    cd build
    ```
3.  Run CMake and build the project:
    ```bash
    cmake ..
    make
    ```
4.  This will create two executables in the `build` directory:
    * `gwatch`: The main utility.
    * `test_target`: A test program used by the test script.

## Usage

```bash
./gwatch --var <symbol_name> --exec <path_to_executable> [-- arg1 arg2 ...]
```

* `--var <symbol_name>`: The name of the global variable to watch.
* `--exec <path_to_executable>`: The path to the target executable. This executable **must** be compiled with debug information (`-g`) and as non-PIE (`-no-pie`).
* `[-- arg1 arg2 ...]`: Optional arguments to pass to the target executable. The `--` is important to separate `gwatch` args from target args.

### Example

1.  First, ensure `test_target` is built (it's built by `make`).
2.  Run `gwatch` on the `test_target`:
    ```bash
    ./gwatch --var g_target_var --exec ./test_target
    ```
3.  **Expected Output:**
    ```
    [gwatch] Watching symbol 'g_target_var' (8 bytes) at VMA 0x...
    [gwatch] Target process started with PID ...
    [gwatch] Base address found: 0x...
    [gwatch] Setting hardware watchpoint at 0x...
    g_target_var    write    100 -> 200
    g_target_var    read     200
    g_target_var    write    200 -> 300
    g_target_var    read     300
    g_target_var    read     300
    [gwatch] Target process exited.
    ```

## How to Run Tests

The repository includes an autotest script that builds the projects and verifies the output of `gwatch` against the `test_target`.

From the `build` directory (after running `make`):

```bash
../test/run_tests.sh
```

You should see a "TEST PASSED" message.