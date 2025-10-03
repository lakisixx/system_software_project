#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "object_file.hpp"

struct Elf32_Ehdr{
  unsigned char e_ident[16];
  uint16_t e_type;
  uint16_t e_machine;
  uint32_t e_version;
  uint32_t e_entry;
  uint32_t e_phoff;
  uint32_t e_shoff;
  uint32_t e_flags;
  uint16_t e_ehsize;
  uint16_t e_phentsize;
  uint16_t e_phnum;
  uint16_t e_shentsize;
  uint16_t e_shnum;
  uint16_t e_shstrndx;
};

class ElfReader {
  public:
    bool open(const std::string& filename);
    const ObjectFile& get() const;
    void dump() const;
  
  private:
    Elf32_Ehdr header{};
    ObjectFile obj;

    bool readHeader(std::ifstream& in);
    bool readAll(std::ifstream& in);
    bool readSectionLine(std::ifstream& in, std::string& name, uint32_t& size);
    bool readLine(std::ifstream& in, std::string& line);
};