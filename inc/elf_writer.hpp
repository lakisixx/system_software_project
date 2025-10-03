#pragma once
#include "assembler.hpp"
#include <string>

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

class ElfWriter{
  public:
    ElfWriter(const Assembler& as);
    bool write(const std::string& filename);
  
  private:
    const Assembler& assembler;

    struct SecView{
      const std::string* name;
      const Section* sec;
    };

    void buildSectionOrder(std::vector<SecView>& out) const; 
    void writeHeader(std::ofstream& out);
    void writeSections(std::ofstream& out, const std::vector<SecView>& order);
    void writeSymbols(std::ofstream& out);
    void writeRelocs(std::ofstream& out,const std::vector<SecView>& order);
    static const char* relocTypeName(RelocType t);
};