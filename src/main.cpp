#include <iostream>
#include <fstream>
#include "../inc/assembler.hpp"
#include "../inc/elf_writer.hpp"


int yyparse();
extern FILE* yyin;


Assembler assembler;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " [-o output.o] input.s\n";
        return 1;
    }

    std::string outFile = "out.o";
    std::string inFile;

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

    yyin = fopen(inFile.c_str(), "r");
    if (!yyin) {
        std::perror("fopen");
        return 1;
    }

    if (yyparse() == 0) {
        assembler.end(outFile, false);
        std::cout << "\nAssembly finished successfully.\n";
    } else {
        std::cerr << "Assembly failed.\n";
    }

    fclose(yyin);
    return 0;
}
