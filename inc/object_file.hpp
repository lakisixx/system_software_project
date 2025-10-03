#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>

struct ObjReloc{
  std::string section;
  uint32_t offset;
  int type;
  int addend;
  std::string symbol;
};

struct ObjSection{
  std::string name;
  std::vector<uint8_t> data;
  std::vector<ObjReloc> relocs;
  int ownerIndex = -1;
};

struct ObjSymbol{
  std::string name;
  std::string section;
  uint32_t value;
  bool defined;
  bool global;
  bool external;
  bool equ;
};

struct ObjectFile{
  std::unordered_map<std::string, ObjSection> sections;
  std::unordered_map<std::string, ObjSymbol> symbols;
};