#include "../inc/assembler.hpp"
#include "../inc/elf_writer.hpp"
#include <iostream>
#include <iomanip>
#include <fstream>

extern Assembler assembler;

Assembler::Assembler() : current(nullptr) {
    ensureSection("text");
    setCurrentSection("text");
}

void Assembler::ensureSection(const std::string& name){
    if(sectab.find(name) == sectab.end()){
        Section s;
        s.name = name;
        s.locationCounter = 0;
        sectab.emplace(name,s);
        sectionOrder.push_back(name);
    }
}

void Assembler::setCurrentSection(const std::string& name){
    ensureSection(name);
    current = &sectab[name];
}

void Assembler::defineLabel(const std::string& name){
    Symbol& sym = symtab[name];
    sym.name = name;
    sym.section = current ? current->name : "";
    sym.value = current ? current->locationCounter : 0;
    sym.defined = true;
}

void Assembler::declareExtern(const std::string& name){
    Symbol& sym = symtab[name];
    sym.name = name;
    sym.external = true;
    sym.defined = false;
}

void Assembler::declareGlobal(const std::string& name){
    Symbol& sym = symtab[name];
    sym.name = name;
    sym.global = true;
}

void Assembler::defineEqu(const std::string& name, uint32_t value){
    Symbol& sym = symtab[name];
    sym.name = name;
    sym.section = "";
    sym.value = value;
    sym.defined = true;
    sym.equ = true;
}

void Assembler::emitByte(uint8_t b){
    if(!current) return;
    current->data.push_back(b);
    current->locationCounter += 1;
}

void Assembler::emitWord(uint32_t w){
    if(!current) return;
    for(int i=0;i<4;i++) current->data.push_back((w>>(i*8))&0xFF);
    current->locationCounter += 4;
}

void Assembler::skipBytes(uint32_t n){
    if(!current) return;
    current->data.insert(current->data.end(), n, 0);
    current->locationCounter += n;
}

void Assembler::emitAscii(const std::string& s){
    if(!current) return;
    for(char c: s) current->data.push_back((uint8_t)c);
    current->locationCounter += (uint32_t)s.size();
}

void Assembler::addRelocation(const std::string& symbol, uint32_t offset, RelocType type, int addend){
    if(!current) return;
    current->relocs.push_back(Reloc{offset,symbol,type,addend});
}

void Assembler::end(const std::string& outFile, bool textFile){
    resolvePendingEqus();
    ElfWriter writer(*this);
    if(!writer.write(outFile)){ std::cerr<<"Error: failed to write "<<outFile<<"\n"; std::exit(1); }
    if(textFile){
        std::string txtFile = outFile;
        if (txtFile.size()>2 && txtFile.substr(txtFile.size()-2)==".o") txtFile = txtFile.substr(0,txtFile.size()-2)+".txt";
        else txtFile += ".txt";
        std::ofstream txt(txtFile);
        if(txt.is_open()){ dumpSymbolTable(txt); dumpSections(txt); }
    }
}

void Assembler::end(){
    resolvePendingEqus();
}

void Assembler::dumpSymbolTable(std::ostream& os) const{
    os << "\nSymbol Table:\n";
    for(auto& kv: symtab){
        const Symbol& s = kv.second;
        os << " " << s.name
           << " sec=" << s.section
           << " val=" << s.value
           << " def=" << s.defined
           << " glob=" << s.global
           << " ext=" << s.external << "\n";
    }
}

void Assembler::dumpSections(std::ostream& os) const{
    for(auto& kv: sectab){
        const Section& sec = kv.second;
        os << "\nSection " << sec.name << " size=" << sec.data.size() << "\n";
        for(size_t i=0;i<sec.data.size();i++){
            if(i%16==0) os << std::setw(4) << i << ": ";
            os << std::hex << std::setw(2) << std::setfill('0') << (int)sec.data[i] << " ";
            if(i%16==15) os << "\n";
        }
        os << std::dec << "\nRelocations:\n";
        for(auto& r: sec.relocs){
            os << " off="<<r.offset<<" sym="<<r.symbol<<" type="<<r.type<<" add="<<r.addend<<"\n";
        }
    }
}

uint32_t Assembler::encodeInstr(uint8_t oc, uint8_t mod, uint8_t A, uint8_t B, uint8_t C, int16_t D){
    if(D<-2048 || D>2047){ std::fprintf(stderr,"D out of range\n"); std::exit(1); }
    uint32_t w=0;
    w |= (uint32_t)(oc & 0xF) << 28;
    w |= (uint32_t)(mod& 0xF) << 24;
    w |= (uint32_t)(A  & 0xF) << 20;
    w |= (uint32_t)(B  & 0xF) << 16;
    w |= (uint32_t)(C  & 0xF) << 12;
    w |= ((uint32_t)D) & 0x0FFF;
    return w;
}

void Assembler::emitInstr(uint8_t oc, uint8_t mod, uint8_t A, uint8_t B, uint8_t C, int16_t D){
    emitWord(encodeInstr(oc,mod,A,B,C,D));
}

void Assembler::emitWordSymbol(const std::string& sym){
    if(!current) return;
    uint32_t off = current->locationCounter;
    emitWord(0);
    addRelocation(sym, off, R_ABS32, 0);
}

uint32_t Assembler::currentOffset() const { return current ? current->locationCounter : 0; }

const Symbol* Assembler::lookupSymbol(const std::string& name) const{
    auto it = symtab.find(name);
    return it==symtab.end() ? nullptr : &it->second;
}

void Assembler::emitLoadPoolImm(uint8_t dst, uint32_t imm){
    if(!current) return;
    emitInstr(0x9, 0x2, dst, 15, 0, 0);
    emitWord(imm);
}

void Assembler::emitLoadPoolSym(uint8_t dst, const std::string& sym){
    if(!current) return;
    emitInstr(0x9, 0x2, dst, 15, 0, 0);
    uint32_t litOff = currentOffset();
    emitWord(0);
    addRelocation(sym, litOff, R_ABS32, 0);
}

const std::unordered_map<std::string, Symbol>& Assembler::getSymbols() const { return symtab; }
const std::unordered_map<std::string, Section>& Assembler::getSections() const { return sectab; }
const std::vector<std::string>& Assembler::getSectionOrder() const { return sectionOrder; }

void Assembler::defineEquRel(const std::string& name,
                             const std::string& plusSym,
                             const std::string& minusSym,
                             int32_t addend){
    // create symbol entry now; value resolved at end()
    Symbol& sym = symtab[name];
    sym.name = name;
    sym.section = "";
    sym.value = 0;
    sym.defined = false;
    sym.equ = true;
    pendingEqus.push_back(EquRel{name, plusSym, minusSym, addend});
}

// new
void Assembler::resolvePendingEqus(){
    for(const auto& e : pendingEqus){
        const Symbol* ps = lookupSymbol(e.plusSym);
        if(!ps || !ps->defined){
            std::cerr << "Error: .equ " << e.name
                      << " references undefined symbol '" << e.plusSym << "'\n";
            std::exit(1);
        }
        const Symbol* ms = lookupSymbol(e.minusSym);
        if(!ms || !ms->defined){
            std::cerr << "Error: .equ " << e.name
                      << " references undefined symbol '" << e.minusSym << "'\n";
            std::exit(1);
        }
        int64_t v = (int64_t)ps->value - (int64_t)ms->value + (int64_t)e.addend;
        defineEqu(e.name, (uint32_t)v);
    }
    pendingEqus.clear();
}