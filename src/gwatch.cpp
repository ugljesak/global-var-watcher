#include "cli.h"

int main(int argc, char** argv){
    
    CLI application(argc, argv);
    
    int exit = application.run();
    return exit;
}