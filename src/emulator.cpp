#include "../inc/emulator.hpp"
#include "../inc/terminal_helper.hpp"
#include "../inc/time_helper.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

/* ============================ helpers ============================ */

static inline uint8_t hex_to_byte(const std::string& s){
    return static_cast<uint8_t>(std::stoul(s, nullptr, 16));
}

static inline int32_t signext12(uint32_t x) {
    x &= 0xFFFu;
    return (x & 0x800u) ? static_cast<int32_t>(x | 0xFFFFF000u) : static_cast<int32_t>(x);
}

/* ============================ Memory ============================ */

uint8_t Memory::read8(uint32_t addr) const {
    if (addr == TERM_IN)  return term_in;
    if (addr == TIM_CFG)  return tim_cfg;
    auto it = mem.find(addr);
    return (it == mem.end()) ? 0 : it->second;
}

void Memory::write8(uint32_t addr, uint8_t val) {
    if (addr == TERM_OUT) {
        std::putchar(val & 0xFF);
        std::fflush(stdout);
        return;
    }
    if (addr == TIM_CFG) {
        tim_cfg = val;
        (void)configured_interval(tim_cfg);
    }
    mem[addr] = val;
}

uint32_t Memory::read32(uint32_t addr) const {
    uint32_t b0 = read8(addr + 0);
    uint32_t b1 = read8(addr + 1);
    uint32_t b2 = read8(addr + 2);
    uint32_t b3 = read8(addr + 3);
    return (b3 << 24) | (b2 << 16) | (b1 << 8) | b0;
}

void Memory::write32(uint32_t addr, uint32_t val) {
    if (addr == TERM_OUT) {
        std::putchar(static_cast<uint8_t>(val & 0xFF));
        std::fflush(stdout);
        return;
    }
    if (addr == TIM_CFG) {
        tim_cfg = static_cast<uint8_t>(val & 0xFF);
        (void)configured_interval(tim_cfg);
        return;
    }
    write8(addr + 0, static_cast<uint8_t>( val        & 0xFF));
    write8(addr + 1, static_cast<uint8_t>((val >> 8 ) & 0xFF));
    write8(addr + 2, static_cast<uint8_t>((val >> 16) & 0xFF));
    write8(addr + 3, static_cast<uint8_t>((val >> 24) & 0xFF));
}

void Memory::load_hex_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) { std::perror(("error opening " + path).c_str()); std::exit(1); }

    std::string line;
    while (std::getline(in, line)) {
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        if (line.empty()) continue;

        std::istringstream iss(line);
        std::string addr_hex;
        if (!(iss >> addr_hex)) continue;
        if (!addr_hex.empty() && addr_hex.back() == ':') addr_hex.pop_back();

        uint32_t addr = std::stoul(addr_hex, nullptr, 16);
        std::string byte_hex;
        while (iss >> byte_hex) {
            if (byte_hex.empty()) continue;
            uint8_t b = hex_to_byte(byte_hex);
            write8(addr++, b);
        }
    }
}

/* ============================ CPU ============================ */

void CPU::reset() {
    std::memset(gpr, 0, sizeof(gpr));
    std::memset(csr, 0, sizeof(csr));      // csr[0]=cause, csr[1]=status, csr[2]=handler
    gpr[15] = 0x40000000u;                 // PC
    gpr[14] = 0x40010000u;                 // SP (program may set its own)
}

/* ============================ Emulator ============================ */

void Emulator::load_program_hex(const std::string& path) {
    cpu.reset();
    last_timer_tick = std::chrono::steady_clock::now();
    mem.load_hex_file(path);
}

uint32_t Emulator::fetch32() {
    uint32_t pc = cpu.pc();
    uint32_t instr = mem.read32(pc);
    cpu.pc() = pc + 4;
    return instr;
}

void Emulator::push32(uint32_t v) {
    cpu.gpr[14] -= 4;
    mem.write32(cpu.gpr[14], v);
}

uint32_t Emulator::pop32() {
    uint32_t v = mem.read32(cpu.gpr[14]);
    cpu.gpr[14] += 4;
    return v;
}

void Emulator::trap_invalid_instruction() {
    fprintf(stderr, "trap_invalid_instruction at pc=0x%08X\n", cpu.pc());
    if (cpu.csr[2] == 0) { halted = true; return; }
    uint32_t next_pc = cpu.pc();
    uint32_t old_sr  = cpu.csr[1];
    push32(next_pc);
    push32(old_sr);
    cpu.csr[0]  = 1;                 // cause = invalid instruction
    cpu.csr[1] |= (1u << 15);        // disable GI while in ISR
    cpu.pc()    = cpu.csr[2];
}

void Emulator::raise_interrupt(uint32_t cause) {
    if (cpu.csr[2] == 0) return;
    uint32_t next_pc = cpu.pc();
    uint32_t old_sr  = cpu.csr[1];
    push32(old_sr);
    push32(next_pc);
    cpu.csr[0]  = cause;
    cpu.csr[1] |= (1u << 15);        // disable GI while in ISR
    cpu.pc()    = cpu.csr[2];
}

void Emulator::execute(uint32_t instr) {
    uint32_t OC  = (instr >> 28) & 0xF;
    uint32_t MOD = (instr >> 24) & 0xF;
    uint32_t A   = (instr >> 20) & 0xF;
    uint32_t B   = (instr >> 16) & 0xF;
    uint32_t C   = (instr >> 12) & 0xF;
    int32_t  D   = ::signext12(instr);

    switch (OC) {
        case 0x0:  // HALT
            halted = true;
            break;

        case 0x1:  // INT (software)
            raise_interrupt(4);
            break;

        case 0x2:  // CALL
            if (MOD == 0x0) {
                uint32_t tgt = cpu.gpr[A] + cpu.gpr[B] + D;
                push32(cpu.pc());
                cpu.pc() = tgt;
            } else if (MOD == 0x1) {
                uint32_t litpc = cpu.pc();
                uint32_t tgt   = mem.read32(cpu.gpr[A] + cpu.gpr[B] + D);
                push32(litpc + 4);
                cpu.pc() = tgt;
            } else {
                trap_invalid_instruction();
            }
            break;

        case 0x3:
            switch (MOD) {
                case 0x0: cpu.pc() = cpu.gpr[A] + D; break;
                case 0x1: if (cpu.gpr[B] == cpu.gpr[C]) cpu.pc() = cpu.gpr[A] + D; break;
                case 0x2: if (cpu.gpr[B] != cpu.gpr[C]) cpu.pc() = cpu.gpr[A] + D; break;
                case 0x3: if ((int32_t)cpu.gpr[B] > (int32_t)cpu.gpr[C]) cpu.pc() = cpu.gpr[A] + D; break;
                case 0x8: { uint32_t tgt = mem.read32(cpu.gpr[A] + D); cpu.pc() = tgt; } break;
                case 0x9: { uint32_t tgt = mem.read32(cpu.gpr[A] + D); if (cpu.gpr[B]==cpu.gpr[C]) cpu.pc()=tgt; else cpu.pc()+=4; } break;
                case 0xA: { uint32_t tgt = mem.read32(cpu.gpr[A] + D); if (cpu.gpr[B]!=cpu.gpr[C]) cpu.pc()=tgt; else cpu.pc()+=4; } break;
                case 0xB: { uint32_t tgt = mem.read32(cpu.gpr[A] + D); if ((int32_t)cpu.gpr[B]>(int32_t)cpu.gpr[C]) cpu.pc()=tgt; else cpu.pc()+=4; } break;
                default: trap_invalid_instruction(); break;
            }
            break;

        case 0x4: {
            uint32_t t = cpu.gpr[B];
            cpu.write_reg(B, cpu.gpr[C]);
            cpu.write_reg(C, t);
            break;
        }

        case 0x5:
            switch (MOD) {
                case 0x0: cpu.write_reg(A, cpu.gpr[B] + cpu.gpr[C]); break;
                case 0x1: cpu.write_reg(A, cpu.gpr[B] - cpu.gpr[C]); break;
                case 0x2: cpu.write_reg(A, cpu.gpr[B] * cpu.gpr[C]); break;
                case 0x3: if (cpu.gpr[C] == 0) trap_invalid_instruction();
                          else cpu.write_reg(A, cpu.gpr[B] / cpu.gpr[C]); break;
                default: trap_invalid_instruction(); break;
            }
            break;

        case 0x6:
            switch (MOD) {
                case 0x0: cpu.write_reg(A, ~cpu.gpr[B]); break;
                case 0x1: cpu.write_reg(A, cpu.gpr[B] & cpu.gpr[C]); break;
                case 0x2: cpu.write_reg(A, cpu.gpr[B] | cpu.gpr[C]); break;
                case 0x3: cpu.write_reg(A, cpu.gpr[B] ^ cpu.gpr[C]); break;
                default: trap_invalid_instruction(); break;
            }
            break;

        case 0x7:
            if (MOD == 0x0)      cpu.write_reg(A, cpu.gpr[B] << cpu.gpr[C]);
            else if (MOD == 0x1) cpu.write_reg(A, cpu.gpr[B] >> cpu.gpr[C]);
            else                 trap_invalid_instruction();
            break;

        case 0x8:
            if (MOD == 0x0) mem.write32(cpu.gpr[A] + cpu.gpr[B] + D, cpu.gpr[C]);
            else            trap_invalid_instruction();
            break;

        case 0x9:
            switch (MOD) {
                case 0x1: cpu.write_reg(A, cpu.gpr[B] + D); break;
                case 0x2: {
                    uint32_t addr = cpu.gpr[B] + D;
                    cpu.write_reg(A, mem.read32(addr));
                    if (B == 15 && D == 0) cpu.pc() += 4;
                } break;
                case 0x3: {
                    uint32_t addr = cpu.gpr[B];
                    cpu.write_reg(A, mem.read32(addr));
                    cpu.write_reg(B, cpu.gpr[B] + D);
                } break;
                default: trap_invalid_instruction(); break;
            }
            break;

        case 0xA:
            cpu.pc() = pop32();
            break;

        case 0xB: {
            uint32_t old_pc = pop32(); 
            uint32_t old_sr = pop32();   // top = sr
            cpu.pc()   = old_pc;
            cpu.csr[1] = old_sr;
            break;
        }

        case 0xC:
            push32(cpu.gpr[A]);
            break;

        case 0xD:
            cpu.write_reg(A, pop32());
            break;

        case 0xE:
            switch (MOD) {
                case 0x0: cpu.write_reg(A, cpu.csr[C]); break;
                case 0x1: cpu.csr[C] = cpu.gpr[A]; break;
                default:  trap_invalid_instruction(); break;
            }
            break;

        default:
            trap_invalid_instruction();
            break;
    }
}

void Emulator::print_final_state() const {
    std::printf("-----------------------------------------------------------------\n");
    std::printf("Emulated processor executed halt instruction\n");
    std::printf("Emulated processor state:\n");
    for (int i = 0; i < 16; ++i) {
        char lab[8];
        if (i == 14) std::snprintf(lab, sizeof(lab), "r14");
        else if (i == 15) std::snprintf(lab, sizeof(lab), "r15");
        else std::snprintf(lab, sizeof(lab), "r%d", i);
        std::printf("%3s=0x%08X", lab, cpu.gpr[i]);
        if ((i % 4) != 3) std::printf("    "); else std::printf("\n");
    }
}

void Emulator::run() {
    setup_terminal();
    while (!halted) {
        uint32_t instr = fetch32();
        execute(instr);

        char c;
        if (nonblocking_read(&c)) {
            mem.term_in = static_cast<uint8_t>(c);
            mem.term_irq_pending = true;
        }

        bool gi_enabled = (cpu.csr[1] & (1u << 15)) == 0;
        if (gi_enabled && cpu.csr[2] != 0) {
            if (mem.term_irq_pending) {
                bool term_enabled = (cpu.csr[1] & (1u << 14)) == 0;
                if (term_enabled) { raise_interrupt(3); mem.term_irq_pending = false; }
            }
            auto interval = configured_interval(mem.tim_cfg);
            if (interval != std::chrono::milliseconds::zero()) {
                auto now = std::chrono::steady_clock::now();
                if (now - last_timer_tick >= interval) {
                    mem.timer_irq_pending = true;
                    last_timer_tick = now;
                }
            }
            if (mem.timer_irq_pending) {
                bool tim_enabled = (cpu.csr[1] & (1u << 13)) == 0;
                if (tim_enabled) {
                  raise_interrupt(2); 
                  mem.timer_irq_pending = false; 
                }
            }
        }
    }
    reset_terminal();
    print_final_state();
}