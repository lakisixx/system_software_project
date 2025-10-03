ASSEMBLER=../../assembler
LINKER=../../linker
EMULATOR=../../emulator

${ASSEMBLER} -o main.o main.s
${ASSEMBLER} -o handler.o handler.s
${LINKER} -hex \
  -place=my_code_main@0x40000000 \
  -place=my_code_handler@0xC0000000 \
  -o program.hex handler.o main.o
${EMULATOR} program.hex