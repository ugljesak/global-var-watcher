#include "symbolFinder.h"
#include <iostream>
#include <memory>
#include <string>

#include <elfutils/libdwfl.h>
#include <gelf.h> 
#include <fcntl.h>
#include <unistd.h>

struct DwflDeleter {
    void operator()(Dwfl* dwfl){
        if(dwfl) dwfl_end(dwfl);
    }
};

std::optional<SymbolInfo> SymbolFinder::find_global_symbol(const std::string& exec_path, const std::string& symbol_name){
    int fd = open(exec_path.c_str(), O_RDONLY);
    if(fd < 0){
        std::cerr << "[gwatch] Error: Could not open executable file '" << exec_path << "'." << std::endl;
        return std::nullopt;
    }

    static const Dwfl_Callbacks callbacks = {
        .find_elf = dwfl_linux_proc_find_elf,
        .find_debuginfo = dwfl_standard_find_debuginfo,
        .section_address = dwfl_offline_section_address,
    };

    std::unique_ptr<Dwfl, DwflDeleter> dwfl(dwfl_begin(&callbacks));
    if(!dwfl){
        std::cerr << "[gwatch] Error: dwfl_begin() failed." << std::endl;
        close(fd);
        return std::nullopt;
    }

    Dwfl_Module *module = dwfl_report_elf(
        dwfl.get(),         // dwfl instance
        exec_path.c_str(),  // name
        exec_path.c_str(),  // file_name
        fd,                 // file descriptor
        0,                  // base (ignore)
        false               // add_p_vaddr (idk)
    );            

    if(!module){
        std::cerr << "[gwatch] Error: dwfl_report_elf() failed." << std::endl;
        close(fd);
        return std::nullopt;
    }
    
    int n = 0;
    while(true){
        
        GElf_Sym sym;
        const char* name = dwfl_module_getsym(module, n++, &sym, nullptr);
        
        if(name == nullptr) break; // there is nothing so we end

        if(name == symbol_name){
            
            if(GELF_ST_TYPE(sym.st_info) == STT_OBJECT && GELF_ST_BIND(sym.st_info) == STB_GLOBAL){
                
                if(sym.st_size != 4 && sym.st_size != 8){
                    std::cerr << "[gwatch] Warning: Symbol '" << symbol_name << "' found, but has unsupported size "
                        << sym.st_size << "Only 4 or 8 byte integers are fully supported." << std::endl;            
                }
                
                SymbolInfo sym_info;
                sym_info.vma = sym.st_value;
                sym_info.size = sym.st_size;

                std::cerr << "[gwatch] Watching symbol '" << symbol_name << "' (" 
                    << sym_info.size << " bytes) at Virtual Memory Address" << std::hex <<  "0x" <<  sym_info.vma << std::endl;
                return sym_info;
            }
        }
    }

    std::cerr << "[gwatch] Error: Symbol '" << symbol_name << "' not found or is not a global object." << std::endl;
    std::cerr << "Ensure the target is compiled with debug symbols (-g)." << std::endl;
    
    // libdw owns fd now so it's automatically closed.
    return std::nullopt;
}