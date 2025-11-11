#ifndef CLI_H
#define CLI_H

#include <string>
#include <vector>
#include <optional>

#include "symbolFinder.h"
#include <sys/types.h>

struct Args {
    std::string var_name;
    std::string exec_path;
    std::vector<char*> target_argv;
};

class CLI {

public:
    CLI(int argc, char** argv);
    int run();

private:
    int m_argc;
    char** m_argv;
    
    Args m_args;
    SymbolInfo m_symbol;

    // prints usage
    void print_usage();

    // process agrc and argv, returns true on success, false on failure
    bool parse_args();

    // the child process which calls PTRACE_TRACEME
    void run_child();

    // the parent process, needs `child_pid` so it can trace it, returns 1 on success, 0 on failure
    int run_tracer(pid_t child_pid);
};


#endif  // CLI_H