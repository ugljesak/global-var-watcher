#ifndef TRACER_H
#define TRACER_H

#include "symbolFinder.h"
#include <string>

class Tracer {
    
public:
    // Constructor to save process id, variable name, and symbol inforamtions.
    Tracer(pid_t child_pid, const std::string& var_name, const SymbolInfo& symbol);

    // Runs main loop, untill all child processes don't end after it returns true/false depending on the success of tracing.
    bool run();

private:
    // Waits for the child's first trap and sets up the watchpoint, returns true on success, false on failure.
    bool setup_watchpoint();

    // Main event loop for tracing traps from the child, returns true on success, false on failure.
    bool loop();

    // Finds and returns address of the executable in the child's memory, or 0 on error.
    uint64_t get_base_address();

    // Reads memory from `addr` and returns it.
    long read_memory(uint64_t addr);

    // Sets hardware watcpoints to watch `addr`, returns true on success, false on failure.
    bool set_watchpoint(uint64_t addr);

    // Clears the watchpoint status, true on success, false on failure.
    bool clear_watchpoint_status();

    // Handles `SIGTRAP` from the child, returns true to continue, false to exit loop.
    bool handle_trap();

    pid_t m_pid;
    std::string m_var_name;
    SymbolInfo m_symbol;
    uint64_t m_absolute_addr = 0;
    long m_previous_value = 0;
};

#endif  // TRACER_H