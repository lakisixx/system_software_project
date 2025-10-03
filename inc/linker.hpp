#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include "object_file.hpp"

enum class LinkMode {
    Relocatable,
    Hex
};

struct PlaceRule {
    std::string section;
    uint32_t addr;
};

struct PlacedChunk {
    const ObjSection* src;
    uint32_t baseAddr;
};

struct LinkedImage {
    std::unordered_map<std::string, std::vector<PlacedChunk>> sectionChunks;
    std::unordered_map<std::string, uint32_t> sectionBase;
    std::unordered_map<std::string, uint32_t> sectionSize;
    std::unordered_map<std::string, uint32_t> symbolAddr;
    std::unordered_map<std::string, std::vector<uint8_t>> finalData;
};

class Linker {
public:
    void setMode(LinkMode m);
    void setOutput(const std::string& path);
    void addPlace(const std::string& section, uint32_t addr);
    void addObject(const ObjectFile& obj);
    bool run();

private:
    LinkMode mode = LinkMode::Hex;
    std::string outFile = "a.out";
    std::vector<PlaceRule> places;
    std::vector<ObjectFile> objects;
    std::unordered_map<std::string, std::vector<const ObjSection*>> bySection;
    std::unordered_map<std::string, ObjSymbol> globals;
    std::vector<std::string> undefined;
    LinkedImage image;

    bool buildIndex();
    bool layoutSections();
    bool assignSymbols();
    bool applyRelocations();
    bool writeRelocatable();
    bool writeHex();
};
