#include <iostream>

/*
Important args for compiler:
    -g: To include debug symbols
    -O0: To prevent compiler from optimizing away the variable
 */

// Use volatile to be extra sure the compiler doesn't
// optimize away the reads and writes.
// 8-byte long
volatile long var_1 = 100;
// 4-byte int
volatile int var_2 = 1000;  

int main() {
    std::cout << "[Target] Process started." << std::endl;
    
    std::cout << "[Target] Writing 200..." << std::endl;
    var_2 = var_1 = 200; // WRITE

    std::cout << "[Target] Reading..." << std::endl;
    long local_var = var_1; // READ

    std::cout << "[Target] Writing 300..." << std::endl;
    var_1 = 300; // WRITE

    std::cout << "[Target] Reading..." << std::endl;
    local_var = var_1; // READ
    local_var = var_2; // READ

    // Suppress "unused variable" warning
    (void)local_var;

    std::cout << "[Target] Finished. Final value: " << var_1 << std::endl; // READ
    return 0;
}