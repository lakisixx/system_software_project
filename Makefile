CXX = g++
CXXFLAGS = -I./inc -I./misc/bison -Wall -Wextra -std=c++17

AS_SRC = src/main.cpp src/assembler.cpp src/elf_writer.cpp misc/bison/parser.tab.c misc/flex/lex.yy.c
AS_BIN = assembler

LD_SRC = src/linker_main.cpp src/linker.cpp src/elf_reader.cpp
LD_BIN = linker

EMU_SRC = src/emulator_main.cpp src/emulator.cpp
EMU_BIN = emulator

all: $(AS_BIN) $(LD_BIN) $(EMU_BIN)

misc/bison/parser.tab.c misc/bison/parser.tab.h: misc/bison/parser.y
	bison -d -o misc/bison/parser.tab.c misc/bison/parser.y

misc/flex/lex.yy.c: misc/flex/lexer.l misc/bison/parser.tab.h
	flex -o misc/flex/lex.yy.c misc/flex/lexer.l

$(AS_BIN): $(AS_SRC)
	$(CXX) $(CXXFLAGS) -o $(AS_BIN) $(AS_SRC)

$(LD_BIN): $(LD_SRC)
	$(CXX) $(CXXFLAGS) -o $(LD_BIN) $(LD_SRC)

$(EMU_BIN): $(EMU_SRC)
	$(CXX) $(CXXFLAGS) -o $(EMU_BIN) $(EMU_SRC)

run-nivo-a: all
	cd tests/nivo-a && ./start.sh
run-nivo-b: all
	cd tests/nivo-b && ./start.sh
run-nivo-c: all
	cd tests/nivo-c && ./start.sh
run-primer: all
	cd tests/primer && ./start.sh

clean:
	rm -f $(AS_BIN) $(LD_BIN) $(EMU_BIN) misc/bison/parser.tab.* misc/flex/lex.yy.c
