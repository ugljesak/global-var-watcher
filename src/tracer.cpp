#include "tracer.h"

#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <cstring>
#include <cerrno>

#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h> // for struct user, user_regs_struct

// Local watchpoint 0
#define DR7_L0 (1 << 0)

// R/W bits for DR0
#define DR7_RW_0_EXEC (0 << 16)
#define DR7_RW_0_WRITE (1 << 16)
#define DR7_RW_0_RW (3 << 16)

// LEN bits for DR0
#define DR7_LEN_0_4 (2 << 18)
#define DR7_LEN_0_8 (3 << 18)

// Breakpoint 0 fired
#define DR6_B0 (1 << 0)


Tracer::Tracer(pid_t child_pid, const std::string& var_name, const SymbolInfo& symbol)
    : m_pid(child_pid), m_var_name(var_name), m_symbol(symbol) {}


bool Tracer::run(){
    if(!setup_watchpoint()){
        return false;
    }
    return loop();
}

bool Tracer::setup_watchpoint(){
    int status = 0;
    
    if (waitpid(m_pid, &status, 0) == -1) {
        std::cerr << "[gwatch] Error: waitpid (initial SIGSTOP) failed: " << strerror(errno) << std::endl; 
        return false;
    }

    if (!WIFSTOPPED(status) || WSTOPSIG(status) != SIGSTOP) {
        // stopped but not with SIGSTOP
        std::cerr << "[gwatch] Error: Child did not stop with SIGSTOP as expected." << std::endl;
        
        if(WIFEXITED(status)) std::cerr << "[gwatch] Debug: Child exited with code " << WEXITSTATUS(status) << "." << std::endl;
        if(WIFSIGNALED(status)) std::cerr << "[gwatch] Debug: Child was killed by signal " << WTERMSIG(status) << std::endl;
        if(WIFSTOPPED(status)) std::cerr << "[gwatch] Debug: Child was stopped by signal " << WSTOPSIG(status) << std::endl;
        
        return false;
    }

    if(ptrace(PTRACE_CONT, m_pid, nullptr, nullptr) == -1){
        std::cerr << "[gwatch] Error: ptrace(PTRACE_CONT) after SIGSTOP failed: " << strerror(errno) << std::endl;
        return false;
    }

    if(waitpid(m_pid, &status, 0) == -1){
        std::cerr << "[gwatch] Error: waitpid (execv SIGTRAP) failed: " << strerror(errno) << std::endl;
        return false;
    }

    if(!WIFSTOPPED(status) || WSTOPSIG(status) != SIGTRAP){
        std::cerr << "[gwatch] Error: Child did not stop on execv as expected (no SIGTRAP)." << std::endl;
        return false;
    }
    
    uint64_t base_addr = get_base_address();
    if (base_addr == 0) return false;

    std::cerr << "[gwatch] Base address found: 0x" << std::hex << base_addr << std::endl;

    m_absolute_addr = base_addr + m_symbol.vma;
    std::cerr << "[gwatch] Setting hardware watchpoint at 0x" << std::hex << m_absolute_addr << "(base address + Virtual Memory Address)." << std::endl;

    m_previous_value = read_memory(m_absolute_addr);
    
    if (!set_watchpoint(m_absolute_addr)) return false;

    // continue the child
    if(ptrace(PTRACE_CONT, m_pid, nullptr, nullptr) == -1){
        std::cerr << "[gwatch] Error: ptrace(PTRACE_CONT) failed after setup: " << strerror(errno) << std::endl; 
        return false;
    }

    return true;
}

bool Tracer::loop(){
    
    int status = 0;
    while(true){
        
        if(waitpid(m_pid, &status, 0) == -1){
            std::cerr << "[gwatch] Error: waitpid (loop) failed: " << strerror(errno) << std::endl;
            return false;
        }
        
        if(WIFEXITED(status)){
            std::cerr << "[gwatch] Target process exited." << std::endl;
            return true;
        }

        if(WIFSTOPPED(status)){
            
            if(WSTOPSIG(status) == SIGTRAP){
                // our hardware breakpoint
                if(!handle_trap()) return false;
                if(!set_watchpoint(m_absolute_addr)) return false;

                if(ptrace(PTRACE_CONT, m_pid, nullptr, nullptr) == -1){
                    std::cerr << "[gwatch] Error: ptrace(PTRACE_CONT) failed in loop: " << strerror(errno) << std::endl;
                    return false;
                }
            }
            else{
                // another signal (SIGSEGV, SIGINT ...)
                if(ptrace(PTRACE_CONT, m_pid, nullptr, (void*)(long)signal) == -1){
                    std::cerr << "[gwatch] Error: ptrace(PTRACE_CONT) forwarding signal failed: " << strerror(errno) << std::endl;
                    return false;
                }
            }
        }
    }
    return true;
}

bool Tracer::handle_trap(){
    
    user_regs_struct regs;
    if(ptrace(PTRACE_GETREGS, m_pid, nullptr, &regs) == -1){
        std::cerr << "[gwatch] Error: PTRACE_GETREGS failed: " << strerror(errno) << std::endl;
        return false;
    }

    errno = 0;
    long dr6 = ptrace(PTRACE_PEEKUSER, m_pid, offsetof(struct user, u_debugreg[6]), nullptr);
    if(errno){
        std::cerr << "[gwatch] Error: PTRACE_PEEKUSER(DR6) failed" << strerror(errno) << std::endl;
        perror("[gwatch] Error: PTRACE_PEEKUSER(DR6) failed");
        return false;
    }

    // just to check if it isn't our checkpoint
    if(!dr6 || !DR6_B0) return true;

    long current_value = read_memory(m_absolute_addr);

    // R/W is active when there is access, so we compare preovious value with new one
    // which is an indicator if it was read or write.
    // There is one flaw here:
    // int a = 200;
    // a = 200; <------ here
    // There was a write access but there is no way to easy discriminate it from write's
    // because value never changed, so it's registered like read which is okay because
    // of pros and cons of this implementation: it's blazingly fast and easy
    // one solution would be to decode machine code instructions and find address of this
    // particular line where we can identify what is the actual instruction,
    // but we need diassembler library or something similar.
    // It is significantly slower because of GETREGS call + memory reads and then
    // dissasembly for every trap, which I don't see as inevitable.
    if(current_value != m_previous_value)
        std::cout << m_var_name << "    write    " << std::dec << m_previous_value << " -> " << std::dec << current_value << std::endl;
    else
        std::cout << m_var_name << "    read     " << std::dec << current_value << std::endl;
    m_previous_value = current_value;

    // clear the trap flag in DR6
    if(!clear_watchpoint_status()) return false;
    
    return true;
}

uint64_t Tracer::get_base_address(){
    std::string maps_path = "/proc/" + std::to_string(m_pid) + "/maps";
    std::ifstream maps_file(maps_path);
    if(!maps_file.is_open()){
        std::cerr << "[gwatch] Error: Could not open " << maps_path << std::endl;
        return 0;
    }

    std::string line;
    if(std::getline(maps_file, line)){
        // line looks like: 55a5b51e4000-55a5b51e5000 r-xp 00000000 ... path/to/
        std::string range;
        std::stringstream ss(line);
        ss >> range; // get "55a5b51e4000-55a5b51e5000"

        size_t dash_pos = range.find('-');
        if(dash_pos == std::string::npos){
            std::cerr << "[gwatch] Error: Malformed line in maps file: " << line << std::endl;
            return 0;
        }
        
        std::string start_addr_string = range.substr(0, dash_pos); // get "55a5b51e4000"
        try{
            uint64_t start_addr = std::stoull(start_addr_string, nullptr, 16);
            if (start_addr != 0) return start_addr;
        }
        catch(const std::exception& e){
            std::cerr << "[gwatch] Error: Failed to parse address from maps file: " << e.what() << std::endl;
            return 0;
        }
    }

    std::cerr << "[gwatch] Error: Could not find base address in " << maps_path << std::endl;
    return 0;
}

long Tracer::read_memory(uint64_t addr){
    
    errno = 0;
    long value = ptrace(PTRACE_PEEKDATA, m_pid, (void*)addr, nullptr);
    if(errno){
        std::cerr << "[gwatch] Error: PTRACE_PEEKDATA failed: " << strerror(errno) << std::endl;
        return m_previous_value;
    }

    switch(m_symbol.size){
    case 4: 
        return (long)(value & 0xFFFFFFFF);
    case 8:
        return value;
    default:
        std::cerr << "[gwatch] Error: Value types not 4 or 8 bytes not of interest." << std::endl;
        return 0;
    }
}

bool Tracer::set_watchpoint(uint64_t addr){
    
    if(ptrace(PTRACE_POKEUSER, m_pid, offsetof(struct user, u_debugreg[0]), (void*)addr) == -1){
        std::cerr << "[gwatch] Error: PTRACE_POKEUSER(DR0) failed: " << strerror(errno) << std::endl; 
        return false;
    }

    // set DR7 to configure the watchpoint
    uint64_t dr7 = 0;
    dr7 |= DR7_L0; // enable local watchpoint 0
    dr7 |= DR7_RW_0_RW; // trap on R/W
    
    if(m_symbol.size == 4) dr7 |= DR7_LEN_0_4;
    else if (m_symbol.size == 8) dr7 |= DR7_LEN_0_8;
    else{
        std::cerr << "[gwatch] Internal Error: Invalid symbol size " << m_symbol.size << std::endl;
        return false;
    }

    if(ptrace(PTRACE_POKEUSER, m_pid, offsetof(struct user, u_debugreg[7]), (void*)dr7) == -1){
        std::cerr << "[gwatch] Error: PTRACE_POKEUSER(DR7) failed: " << strerror(errno) << std::endl;
        return false;
    }
    
    return true;
}

bool Tracer::clear_watchpoint_status(){
    
    errno = 0;
    long dr6 = ptrace(PTRACE_PEEKUSER, m_pid, offsetof(struct user, u_debugreg[6]), nullptr);
    if(errno){
        std::cerr << "[gwatch] Error: PTRACE_PEEKUSER(DR6) failed: " << strerror(errno) << std::endl;
        return false;
    }
    dr6 &= ~DR6_B0; 
    
    if(ptrace(PTRACE_POKEUSER, m_pid, offsetof(struct user, u_debugreg[6]), (void*)dr6) == -1){
        std::cerr << "[gwatch] Error: PTRACE_PEEKUSER(DR6) failed: " << strerror(errno) << std::endl;
        return false;
    }
    return true;
}