#include "emulator.hpp"
#include <iostream>

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: emulator <input_hex_file>\n";
    return 1;
  }
  Emulator emu;
  emu.load_program_hex(argv[1]);
  emu.run();
  return 0;
}