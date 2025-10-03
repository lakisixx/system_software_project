#include "../inc/elf_reader.hpp"
#include <fstream>
#include <iostream>
#include <cstring>
#include <sstream>

static bool starts_with(const std::string& s, const char* p){
  return s.rfind(p, 0) == 0;
}

bool ElfReader::open(const std::string& filename){
  std::ifstream in(filename, std::ios::binary);
  if(!in.is_open()){
    std::cerr << "Error: cannot open " << filename << "\n";
    return false;
  }
  if(!readHeader(in)) return false;
  if(!readAll(in)) return false;
  return true;
}

const ObjectFile& ElfReader::get() const {return obj;}

bool ElfReader::readHeader(std::ifstream& in){
  in.read(reinterpret_cast<char*>(&header), sizeof(header));
  if(!in) return false;

  unsigned char m0 = header.e_ident[0];
  if( !((m0==0x0F || m0==0x7F) &&
        header.e_ident[1]=='E' &&
        header.e_ident[2]=='L' &&
        header.e_ident[3]=='F') ){
    std::cerr << "Not a valid ELF fille\n";
    return false;
  }
  return true;
}

bool ElfReader::readLine(std::ifstream& in, std::string& line){
  line.clear();
  std::getline(in,line);
  return static_cast<bool>(in);

}

bool ElfReader::readSectionLine(std::ifstream& in, std::string& name, uint32_t& size){
  std::string line;
  if(!readLine(in,line)) return false;
  if(!starts_with(line, "SECTION ")) return false;
  std::istringstream iss(line);
  std::string tok;
  iss >> tok;
  iss >> name;
  iss >> tok;
  if(tok.rfind("size=",0)!=0) return false;
  size = static_cast<uint32_t>(std::stoul(tok.substr(5)));
  return true;
}

bool ElfReader::readAll(std::ifstream& in){
  while(true){
    std::streampos pos = in.tellg();
    std::string line;
    if(!readLine(in, line)){
      return true;
    }
    if(starts_with(line, "SECTION ")){
      std::istringstream iss(line);
      std::string tok, name, sizeTok;
      iss >> tok >> name >> sizeTok;
      if(sizeTok.rfind("size=",0)!=0) return false;
      uint32_t sz = static_cast<uint32_t>(std::stoul(sizeTok.substr(5)));
      ObjSection& sec = obj.sections[name];
      sec.name = name;
      sec.data.resize(sz);
      in.read(reinterpret_cast<char*>(sec.data.data()), sz);
      if(!in) return false;
      continue;
    }
    if(starts_with(line, "SYMBOLS")){
      while(true){
        std::streampos p2 = in.tellg();
        std::string sline;
        if(!readLine(in, sline)) break;
        if(starts_with(sline, "RELOCS")){ in.seekg(p2); break; }
        if(sline.empty()) continue;
        std::istringstream iss(sline);
        std::string name, kv;
        iss >> name;
        if(name.empty()) continue;
        ObjSymbol sym{};
        sym.name = name;
        sym.equ = false;
        while(iss >> kv){
          auto eq = kv.find('=');
          if(eq==std::string::npos) continue;
          std::string k = kv.substr(0,eq);
          std::string v = kv.substr(eq+1);
          if(k=="sec") sym.section = v;
          else if(k=="val") sym.value = static_cast<uint32_t>(std::stoul(v));
          else if(k=="def") sym.defined = (v=="1" || v=="true");
          else if(k=="glob") sym.global = (v=="1" || v=="true");
          else if(k=="ext") sym.external = (v=="1" || v=="true");
        }
        obj.symbols[sym.name] = sym;
      }
      continue;
    }
    if(starts_with(line, "RELOCS")){
      while(true){
        std::streampos p2 = in.tellg();
        std::string rline;
        if(!readLine(in, rline)) break;
        if(rline.empty()) continue;
        if(starts_with(rline, "SECTION") || starts_with(rline, "SYMBOLS")){ in.seekg(p2); break; }
        if(!starts_with(rline, " sec=")) { continue; }
        ObjReloc r{};
        std::istringstream iss(rline);
        std::string kv;
        while(iss >> kv){
          auto eq = kv.find('=');
          if(eq==std::string::npos) continue;
          std::string k = kv.substr(0,eq);
          std::string v = kv.substr(eq+1);
          if(k=="sec") r.section = v;
          else if(k=="off") r.offset = static_cast<uint32_t>(std::stoul(v));
          else if(k=="sym") r.symbol = v;
          else if(k=="type") r.type = std::stoi(v);
          else if(k=="add") r.addend = std::stoi(v);
        }
        auto it = obj.sections.find(r.section);
        if(it != obj.sections.end()) it->second.relocs.push_back(r);
      }
      continue;
    }
    in.seekg(pos);
    std::string skip;
    if(!readLine(in, skip)) return true;
  }
}

void ElfReader::dump() const{
  std::cout << "Sections:\n";
  for(const auto& kv : obj.sections){
    const auto& s = kv.second;
    std::cout << " " << s.name << " size=" << s.data.size() << " relocs=" << s.relocs.size() << "\n";
  }
  std::cout << "Symbols:\n";
  for(const auto& kv : obj.symbols){
    const auto& s = kv.second;
    std::cout << " " << s.name << " sec=" << s.section << " val=" << s.value
              << " def=" << s.defined << " glob=" << s.global << " ext=" << s.external << "\n";
  }
  std::cout << "Relocs:\n";
  for(const auto& kv : obj.sections){
    for(const auto& r : kv.second.relocs){
      std::cout << " sec=" << r.section << " off=" << r.offset << " sym=" << r.symbol
                << " type=" << r.type << " add=" << r.addend << "\n";
    }
  }
}