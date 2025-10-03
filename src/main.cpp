#include <iostream>
#include <fstream>
#include "../inc/assembler.hpp"
#include "../inc/elf_writer.hpp"

// flex/bison
int yyparse();
extern FILE* yyin;

// Global assembler instance
Assembler assembler;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " [-o output.o] input.s\n";
        return 1;
    }

    std::string outFile = "out.o";
    std::string inFile;

    // parse args
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "-o" && i + 1 < argc) {
            outFile = argv[++i];
        } else {
            inFile = argv[i];
        }
    }

    if (inFile.empty()) {
        std::cerr << "Error: no input file specified\n";
        return 1;
    }

    // open input file for flex
    yyin = fopen(inFile.c_str(), "r");
    if (!yyin) {
        std::perror("fopen");
        return 1;
    }

    // run parser
    if (yyparse() == 0) {
        // generate ELF + optional .txt dump
        assembler.end(outFile, false);
        std::cout << "\nAssembly finished successfully.\n";
    } else {
        std::cerr << "Assembly failed.\n";
    }

    fclose(yyin);
    return 0;
}
