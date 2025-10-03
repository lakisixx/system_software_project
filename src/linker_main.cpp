#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include "../inc/elf_reader.hpp"
#include "../inc/linker.hpp"

static bool parse_place(const std::string& s, std::string& sec, uint32_t& addr){
  auto eq = s.find('=');
  if(eq==std::string::npos) return false;
  auto at = s.find('@', eq+1);
  if(at==std::string::npos) return false;
  sec = s.substr(eq+1, at-(eq+1));
  std::string v = s.substr(at+1);
  if(v.rfind("0x",0)==0 || v.rfind("0X",0)==0) addr = (uint32_t)strtoul(v.c_str(), nullptr, 16);
  else addr = (uint32_t)strtoul(v.c_str(), nullptr, 10);
  return true;
}

int main(int argc, char** argv){
  if(argc < 3){
    std::cerr << "Usage: " << argv[0] << " [-hex | -relocatable] [-o out] [–place=sec@addr] file1.o [file2.o ...]\n";
    return 1;
  }

  std::string out = "a.out";
  int modeCount = 0;
  Linker linker;
  std::vector<std::string> inputs;

  for(int i=1;i<argc;i++){
    std::string a = argv[i];
    if(a == "-hex"){ linker.setMode(LinkMode::Hex); modeCount++; }
    else if(a == "-relocatable"){ linker.setMode(LinkMode::Relocatable); modeCount++; }
    else if(a == "-o"){
      if(i+1 >= argc){ std::cerr << "error: -o requires arg\n"; return 1; }
      out = argv[++i];
    }else if(a.rfind("-place=",0)==0 || a.rfind("–place=",0)==0){
      std::string sec; uint32_t addr=0;
      if(!parse_place(a, sec, addr)){ std::cerr << "error: bad -place\n"; return 1; }
      linker.addPlace(sec, addr);
    }else{
      inputs.push_back(a);
    }
  }

  if(modeCount != 1){
    std::cerr << "error: exactly one of -hex or -relocatable must be provided\n";
    return 1;
  }
  if(inputs.empty()){
    std::cerr << "error: no input files\n";
    return 1;
  }

  for(const auto& f : inputs){
    ElfReader r;
    if(!r.open(f)){ std::cerr << "error: cannot open " << f << "\n"; return 1; }
    linker.addObject(r.get());
  }
  linker.setOutput(out);

  if(!linker.run()) return 1;
  return 0;
}
