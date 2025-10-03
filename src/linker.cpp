#include "../inc/linker.hpp"
#include "../inc/elf_reader.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <unordered_map>
#include <vector>

static inline void wr32(std::vector<uint8_t>& b, uint32_t off, uint32_t v){
  b[off+0]=(uint8_t)(v      &0xFF);
  b[off+1]=(uint8_t)((v>>8 )&0xFF);
  b[off+2]=(uint8_t)((v>>16)&0xFF);
  b[off+3]=(uint8_t)((v>>24)&0xFF);
}
static inline uint32_t rd32(const std::vector<uint8_t>& b, uint32_t off){
  return (uint32_t)b[off] | ((uint32_t)b[off+1]<<8) | ((uint32_t)b[off+2]<<16) | ((uint32_t)b[off+3]<<24);
}

void Linker::setMode(LinkMode m){ mode=m; }
void Linker::setOutput(const std::string& p){ outFile=p; }
void Linker::addPlace(const std::string& sec, uint32_t addr){ places.push_back({sec,addr}); }
void Linker::addObject(const ObjectFile& obj){ objects.push_back(obj); }

bool Linker::run(){
  if(!buildIndex()) return false;
  if(!layoutSections()) return false;
  if(!assignSymbols()) return false;
  if(mode==LinkMode::Relocatable) return writeRelocatable();
  if(!applyRelocations()) return false;
  return writeHex();
}

bool Linker::buildIndex(){
  bySection.clear();
  globals.clear();
  undefined.clear();

  for(const auto& o:objects)
    for(const auto& kv:o.sections)
      bySection[kv.first].push_back(&kv.second);

  for(const auto& o:objects){
    for(const auto& kv:o.symbols){
      const ObjSymbol& s=kv.second;
      if(s.global && s.defined && !s.external){
        if(globals.count(s.name)){
          std::cerr<<"error: multiple definition of symbol "<<s.name<<"\n";
          return false;
        }
        globals.emplace(s.name,s);
      }
    }
  }

  for(const auto& o:objects){
    for(const auto& kv:o.symbols){
      const ObjSymbol& s=kv.second;
      if(s.external && !globals.count(s.name)) undefined.push_back(s.name);
    }
  }
  if(!undefined.empty() && mode!=LinkMode::Relocatable){
    std::cerr<<"error: undefined symbols:";
    for(const auto& n:undefined) std::cerr<<" "<<n;
    std::cerr<<"\n";
    return false;
  }
  return true;
}

bool Linker::layoutSections(){
  image.sectionChunks.clear();
  image.sectionBase.clear();
  image.sectionSize.clear();

  for(const auto& p:places) image.sectionBase[p.section]=p.addr;

  std::vector<std::string> names;
  names.reserve(bySection.size());
  for(const auto& kv:bySection) names.push_back(kv.first);
  std::sort(names.begin(),names.end());

  std::vector<std::string> placed,unplaced;
  for(const auto& n:names){
    if(image.sectionBase.count(n)) placed.push_back(n);
    else unplaced.push_back(n);
  }

  struct R{uint32_t s,e; std::string n;};
  std::vector<R> ranges;

  auto place_one=[&](const std::string& secName, uint32_t base){
    uint32_t cur=base;
    auto& chunks=image.sectionChunks[secName];
    const auto& vec=bySection[secName];
    for(const ObjSection* s:vec){
      chunks.push_back(PlacedChunk{s,cur});
      cur+=(uint32_t)s->data.size();
    }
    image.sectionBase[secName]=base;
    image.sectionSize[secName]=cur-base;
    ranges.push_back(R{base,cur,secName});
    return cur;
  };

  uint32_t hw=0;
  for(const auto& n:placed){
    uint32_t e=place_one(n,image.sectionBase[n]);
    hw=std::max(hw,e);
  }

  for(size_t i=0;i<ranges.size();++i)
    for(size_t j=i+1;j<ranges.size();++j)
      if(!(ranges[i].e<=ranges[j].s || ranges[j].e<=ranges[i].s)){
        std::cerr<<"error: placed sections overlap: "<<ranges[i].n<<" and "<<ranges[j].n<<"\n";
        return false;
      }

  for(const auto& n:unplaced){
    uint32_t e=place_one(n,hw);
    hw=std::max(hw,e);
  }
  return true;
}

bool Linker::assignSymbols(){
  image.symbolAddr.clear();
  for(size_t oi=0; oi<objects.size(); ++oi){
    const auto& o=objects[oi];
    for(const auto& kv:o.symbols){
      const ObjSymbol& s=kv.second;
      if(!s.defined) continue;
      if(s.section.empty()){
        image.symbolAddr[s.name]=s.value;
        continue;
      }
      if(!image.sectionBase.count(s.section)){
        std::cerr<<"error: symbol in unknown section: "<<s.name<<"\n";
        return false;
      }
      uint32_t prefix=0;
      for(size_t pj=0; pj<oi; ++pj){
        const auto& o2=objects[pj];
        auto it=o2.sections.find(s.section);
        if(it!=o2.sections.end()) prefix+=(uint32_t)it->second.data.size();
      }
      image.symbolAddr[s.name]=image.sectionBase[s.section] + prefix + s.value;
    }
  }
  return true;
}

bool Linker::applyRelocations(){
  std::unordered_map<std::string,std::vector<uint8_t>> merged;
  for(const auto& kv:image.sectionChunks){
    const auto& name=kv.first;
    auto total=image.sectionSize[name];
    merged[name].resize(total,0);
    uint32_t cur=0;
    for(const auto& ch:kv.second){
      const auto& s=*ch.src;
      std::memcpy(merged[name].data()+cur, s.data.data(), s.data.size());
      cur+=(uint32_t)s.data.size();
    }
  }

  for(size_t oi=0; oi<objects.size(); ++oi){
    const auto& o=objects[oi];
    for(const auto& kv:o.sections){
      const std::string& secName=kv.first;
      const ObjSection& sec=kv.second;
      auto mit=merged.find(secName);
      if(mit==merged.end()) continue;
      auto& out=mit->second;

      uint32_t prefix=0;
      for(size_t pj=0; pj<oi; ++pj){
        const auto& o2=objects[pj];
        auto it=o2.sections.find(secName);
        if(it!=o2.sections.end()) prefix+=(uint32_t)it->second.data.size();
      }
      uint32_t base=image.sectionBase[secName];

      for(const auto& r:sec.relocs){
        uint32_t patchOff=prefix + r.offset;
        uint32_t patchAddr=base + patchOff;

        auto sit=image.symbolAddr.find(r.symbol);
        if(sit==image.symbolAddr.end()){
          std::cerr<<"error: relocation refers undefined symbol "<<r.symbol<<"\n";
          return false;
        }
        uint32_t S=sit->second;

        if(r.type==0){
          uint32_t v=S + (uint32_t)r.addend;
          wr32(out,patchOff,v);
        }else if(r.type==1){
          int32_t disp=(int32_t)S + r.addend - (int32_t)(patchAddr + 4);
          if(disp < -2048 || disp > 2047){
            std::cerr<<"error: pcrel12 overflow for "<<r.symbol<<"\n";
            return false;
          }
          uint32_t w=rd32(out,patchOff);
          w=(w & ~0x0FFFu) | ((uint32_t)disp & 0x0FFFu);
          wr32(out,patchOff,w);
        }else{
          std::cerr<<"error: unknown reloc type "<<r.type<<"\n";
          return false;
        }
      }
    }
  }

  image.finalData.clear();
  for(auto& kv:merged){
    image.finalData[kv.first]=std::move(kv.second);
    image.sectionSize[kv.first]=(uint32_t)image.finalData[kv.first].size();
  }
  return true;
}

bool Linker::writeRelocatable(){
  std::ofstream out(outFile,std::ios::binary);
  if(!out.is_open()){ std::cerr<<"error: cannot open "<<outFile<<"\n"; return false; }

  Elf32_Ehdr hdr{};
  std::memset(&hdr,0,sizeof(hdr));
  hdr.e_ident[0]=0x0F; hdr.e_ident[1]='E'; hdr.e_ident[2]='L'; hdr.e_ident[3]='F';
  hdr.e_type=1; hdr.e_machine=0; hdr.e_version=1; hdr.e_ehsize=sizeof(Elf32_Ehdr);
  out.write(reinterpret_cast<const char*>(&hdr),sizeof(hdr));

  std::unordered_map<std::string,std::vector<uint8_t>> merged;
  for(const auto& kv:bySection){
    const std::string& sec=kv.first;
    auto& buf=merged[sec];
    size_t total=0;
    for(const ObjSection* s:kv.second) total+=s->data.size();
    buf.resize(total,0);
    uint32_t cur=0;
    for(const ObjSection* s:kv.second){
      if(!s) continue;
      std::memcpy(buf.data()+cur,s->data.data(),s->data.size());
      cur+=(uint32_t)s->data.size();
    }
  }

  std::vector<std::string> names;
  for(const auto& kv:merged) names.push_back(kv.first);
  std::sort(names.begin(),names.end());

  for(const auto& n:names){
    const auto& d=merged[n];
    out<<"SECTION "<<n<<" size="<<d.size()<<"\n";
    out.write(reinterpret_cast<const char*>(d.data()),d.size());
    out<<"\n";
  }

  out<<"SYMBOLS\n";
  for(size_t oi=0; oi<objects.size(); ++oi){
    const auto& o=objects[oi];
    for(const auto& kv:o.symbols){
      const ObjSymbol& s=kv.second;
      uint32_t val=s.value;
      if(s.defined && !s.section.empty()){
        uint32_t prefix=0;
        for(size_t pj=0; pj<oi; ++pj){
          const auto& o2=objects[pj];
          auto it=o2.sections.find(s.section);
          if(it!=o2.sections.end()) prefix+=(uint32_t)it->second.data.size();
        }
        val=prefix + s.value;
      }
      out<<s.name
         <<" sec="<<s.section
         <<" val="<<val
         <<" def="<<(s.defined?1:0)
         <<" glob="<<(s.global?1:0)
         <<" ext="<<(s.external?1:0)
         <<"\n";
    }
  }

  out<<"RELOCS\n";
  for(size_t oi=0; oi<objects.size(); ++oi){
    const auto& o=objects[oi];
    for(const auto& kv:o.sections){
      const std::string& secName=kv.first;
      const ObjSection& sec=kv.second;
      uint32_t prefix=0;
      for(size_t pj=0; pj<oi; ++pj){
        const auto& o2=objects[pj];
        auto it=o2.sections.find(secName);
        if(it!=o2.sections.end()) prefix+=(uint32_t)it->second.data.size();
      }
      for(const auto& r:sec.relocs){
        out<<" sec="<<secName
           <<" off="<<(prefix + r.offset)
           <<" sym="<<r.symbol
           <<" type="<<r.type
           <<" add="<<r.addend
           <<"\n";
      }
    }
  }

  out<<"END\n";
  return true;
}

bool Linker::writeHex(){
  std::ofstream out(outFile);
  if(!out.is_open()){ std::cerr<<"error: cannot open "<<outFile<<"\n"; return false; }

  struct Span{ uint32_t base; const std::vector<uint8_t>* data; };
  std::vector<Span> spans;
  for(const auto& kv:image.finalData){
    auto it=image.sectionBase.find(kv.first);
    if(it==image.sectionBase.end()) continue;
    spans.push_back({it->second,&kv.second});
  }
  std::sort(spans.begin(),spans.end(),[](const Span&a,const Span&b){return a.base<b.base;});

  const size_t BPL=8;
  for(const auto& s:spans){
    uint32_t addr=s.base;
    const auto& d=*s.data;
    for(size_t i=0;i<d.size();i+=BPL){
      out<<std::uppercase<<std::hex
         <<std::setw(8)<<std::setfill('0')<<(addr + (uint32_t)i)
         <<": ";
      size_t n=std::min(BPL, d.size()-i);
      for(size_t j=0;j<n;++j){
        out<<std::setw(2)<<std::setfill('0')<<(int)d[i+j];
        if(j+1<n) out<<' ';
      }
      out<<"\n";
    }
  }
  return true;
}
