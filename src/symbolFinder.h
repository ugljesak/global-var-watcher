#ifndef SYMBOL_FINDER_H
#define SYMBOL_FINDER_H

#include <optional>
#include <string>


struct SymbolInfo {
    unsigned long vma;  // Virtual Memory Address (relative)
    size_t size;  // size of data
};


class SymbolFinder {

public:
    /*
    Finds a global variable symbol in an executable.
    Args:
    - exec_path: Path to the executable file.
    - symbol_name: The name of the global variable to find.
    Returns:
    - SymbolInfo containing the symbol's address and size, or std::nullopt on failure.
    */
    static std::optional<SymbolInfo> find_global_symbol(const std::string& exec_path, const std::string& symbol_name);
};

#endif  // SYMBOL_FINDER_H