#include "cli.h"
#include "tracer.h"
#include "symbolFinder.h"
#include <iostream>
#include <cstring>
#include <cerrno>

// system includes for forking and tracing
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>


CLI::CLI(int argc, char** argv)
    : m_argc(argc), m_argv(argv) {}

    
int CLI::run(){
    
    if(!parse_args()){
        print_usage();
        return 1;
    }

    auto symbol_optional = SymbolFinder::find_global_symbol(m_args.exec_path, m_args.var_name);
    if(!symbol_optional) return 1;
    m_symbol = *symbol_optional;

    // Fork current program into 2 processes, one will be child,
    // the main program which is traced, and the other one will be
    // parent, which is going to trace it.
    pid_t child_pid = fork();

    if(child_pid < 0){
        std::cerr << "[gwatch] Error: fork() failed: " << strerror(errno) << std::endl;
        return 1;
    }
    else if(child_pid == 0){
        // --- child process ---
        run_child();
        // this should not be reached because parent is taking control of it and ending it
        exit(127);
    }
    else{
        // --- parent process ---
        return run_tracer(child_pid);
    }
}

void CLI::print_usage(){
    std::cerr << "Usage: " << m_argv[0] << " --var <symbol> --exec <path> [-- arg1 ... argN]" << std::endl;
    std::cerr << "  --var <symbol>: The global variable to watch (e.g., g_target_var)" << std::endl;
    std::cerr << "  --exec <path>:  Path to the executable to trace" << std::endl;
    std::cerr << "  -- [args...]:  Optional arguments to pass to the target executable" << std::endl;
}

bool CLI::parse_args(){
    
    for(int i=1;i<m_argc;++i){
        std::string arg = m_argv[i];

        if(arg == "--var"){
            if(i + 1 < m_argc){
                m_args.var_name = m_argv[i + 1];
                ++i;
            }
            else{
                std::cerr << "[gwatch] Error: --var requires a value" << std::endl;
                return false;
            }
        }
        else if(arg == "--exec"){
            if(i + 1 < m_argc){
                m_args.exec_path = m_argv[i + 1];
                ++i;
            }
            else{
                std::cerr << "[gwatch] Error: --exec requires a value" << std::endl;
                return false;
            }
        }
        else if(arg == "--"){
            // all remaining args are for the child
            m_args.target_argv.push_back(const_cast<char*>(m_args.exec_path.c_str()));
            ++i;
            while(i<m_argc) m_args.target_argv.push_back(m_argv[i++]);
            break;
        }
        else{
            std::cerr << "[gwatch] Error: Unknown argument: " << arg << std::endl;
            return false;
        }
    }

    if(m_args.var_name.empty()){
        std::cerr << "[gwatch] Error: Missing --var" << std::endl;
        return false;
    }
    if(m_args.exec_path.empty()){
        std::cerr << "[gwatch] Error: Missing --exec" << std::endl;
        return false;
    }
    if(m_args.target_argv.empty()) m_args.target_argv.push_back(const_cast<char*>(m_args.exec_path.c_str()));
    
    m_args.target_argv.push_back(nullptr);
    return true;
}

void CLI::run_child(){
    
    if(ptrace(PTRACE_TRACEME, 0, nullptr, nullptr) == -1){
        std::cerr << "[gwatch] Error: PTRACE_TRACEME failed: " << strerror(errno) << std::endl;
        exit(127);
    }

    // stop ourselves so parent can attach before executing
    raise(SIGSTOP);

    int dev_null = open("/dev/null", O_RDWR);
    dup2(dev_null, STDOUT_FILENO);
    dup2(dev_null, STDERR_FILENO);
    close(dev_null);

    execv(m_args.exec_path.c_str(), m_args.target_argv.data());
    
    std::cerr << "[gwatch] Error: execv failed: " << strerror(errno) << std::endl;
    exit(127);
}

int CLI::run_tracer(pid_t child_pid){

    Tracer tracer(child_pid, m_args.var_name, m_symbol);

    if(!tracer.run()){
        // an error occurred during tracing
        // tracer already printed the error (e.g., ptrace failed),
        // we just ensure the child process is dead
        std::cerr << "[gwatch] Tracing failed. Terminating child process." << std::endl;
        kill(child_pid, SIGKILL);
        return 1;
    }

    return 0;
}