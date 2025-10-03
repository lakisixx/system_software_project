#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>

enum RelocType {
  R_ABS32 = 0,
  R_PCREL12 = 1
};

struct ForwardRef {
  uint32_t patchOffset;
  std::string section;
  ForwardRef* next;
};

struct Symbol {
  std::string name;
  uint32_t value;
  std::string section;
  bool defined;
  bool global;
  bool external;
  bool equ;
  ForwardRef* fwdRefs;

  Symbol() : value(0), defined(false), global(false), external(false), equ(false), fwdRefs(nullptr) {}
};

struct Reloc {
  uint32_t offset;
  std::string symbol;
  RelocType type;
  int addend;
};

struct Section {
  std::string name;
  std::vector<uint8_t> data;
  std::vector<Reloc> relocs;
  uint32_t locationCounter = 0;
};

class Assembler {
public:
  Assembler();

  void setCurrentSection(const std::string& name);
  void defineLabel(const std::string& name);
  void declareExtern(const std::string& name);
  void declareGlobal(const std::string& name);
  void defineEqu(const std::string& name, uint32_t value);

  void emitByte(uint8_t b);
  void emitWord(uint32_t w);
  void emitWordSymbol(const std::string& sym);
  void skipBytes(uint32_t n);
  void emitAscii(const std::string& s);

  void addRelocation(const std::string& symbol, uint32_t offset, RelocType type, int addend);
  uint32_t encodeInstr(uint8_t oc, uint8_t mod, uint8_t A, uint8_t B, uint8_t C, int16_t D);
  void emitInstr(uint8_t oc, uint8_t mod, uint8_t A, uint8_t B, uint8_t C, int16_t D);
  uint32_t currentOffset() const;
  const Symbol* lookupSymbol(const std::string& name) const;

  void emitLoadPoolImm(uint8_t dst, uint32_t imm);
  void emitLoadPoolSym(uint8_t dst, const std::string& sym);

  void end();
  void end(const std::string& outFile, bool textFile = true);

  void dumpSymbolTable(std::ostream& os) const;
  void dumpSections(std::ostream& os) const;
  void defineEquRel(const std::string& name,
    const std::string& plusSym,
    const std::string& minusSym,
    int32_t addend);

  const std::unordered_map<std::string, Symbol>& getSymbols() const;
  const std::unordered_map<std::string, Section>& getSections() const;
  const std::vector<std::string>& getSectionOrder() const;

private:
  std::unordered_map<std::string, Symbol> symtab;
  std::unordered_map<std::string, Section> sectab;
  std::vector<std::string> sectionOrder;
  Section* current;

  void ensureSection(const std::string& name);
  struct EquRel {
    std::string name;
    std::string plusSym;
    std::string minusSym;
    int32_t addend;
  };
  std::vector<EquRel> pendingEqus;
  void resolvePendingEqus();
};
