#include "../inc/elf_writer.hpp"
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <iostream>
#include <cstring>

ElfWriter::ElfWriter(const Assembler& as): assembler(as){}


bool ElfWriter::write(const std::string& filename){
  std::ofstream out(filename, std::ios::binary);
  if(!out.is_open()){
    std::cerr << "Failed to open " << filename << " for writing\n";
    return false;
  }

  std::vector<SecView> order;
  buildSectionOrder(order);
  writeHeader(out);
  writeSections(out, order);
  writeSymbols(out);
  writeRelocs(out,order);

  out << "END\n";
  return true;
};

void ElfWriter::buildSectionOrder(std::vector<SecView>& out) const{
  const auto& order = assembler.getSectionOrder();
  const auto& st = assembler.getSections();
  out.clear();
  out.reserve(order.size());
  for(const auto& name: order){
    auto it = st.find(name);
    if( it != st.end()){
      out.push_back(SecView{ &it->first, &it->second});
    }
  }
}

void ElfWriter::writeHeader(std::ofstream& out){
  Elf32_Ehdr hdr{};
  std::memset(&hdr, 0, sizeof(hdr));

  hdr.e_ident[0] = 0x0F;
  hdr.e_ident[1] = 'E';
  hdr.e_ident[2] = 'L';
  hdr.e_ident[3] = 'F';

  hdr.e_type = 1;
  hdr.e_machine = 0;
  hdr.e_version = 1;
  hdr.e_ehsize = sizeof(Elf32_Ehdr);
  out.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
}

void ElfWriter::writeSections(std::ofstream& out, const std::vector<SecView>& order){
  for (auto& sv : order) {
    const Section* sec = sv.sec;
    out << "SECTION " << *sv.name << " size=" << sec->data.size() << "\n";
    out.write(reinterpret_cast<const char*>(sec->data.data()), sec->data.size());
    out << "\n";
  }
}

void ElfWriter::writeSymbols(std::ofstream& out){
  const auto& syms = assembler.getSymbols();
  out << "SYMBOLS\n";
  for (auto& kv : syms) {
    const Symbol& s = kv.second;
    out << s.name
        << " sec="  << s.section
        << " val="  << s.value
        << " def="  << (s.defined  ? 1 : 0)
        << " glob=" << (s.global   ? 1 : 0)
        << " ext="  << (s.external ? 1 : 0)
        << "\n";
  }
}

void ElfWriter::writeRelocs(std::ofstream& out, const std::vector<SecView>& order){
  out << "RELOCS\n";
  for (auto& sv : order) {
    const Section* sec = sv.sec;
    for (const auto& r : sec->relocs) {
      out << " sec="  << *sv.name
          << " off="  << r.offset
          << " sym="  << r.symbol
          << " type=" << r.type
          << " add="  << r.addend
          << "\n";
    }
  }
}
