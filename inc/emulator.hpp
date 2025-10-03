#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <chrono>

struct Memory{
  std::unordered_map<uint32_t, uint8_t> mem;
  static constexpr uint32_t TERM_OUT = 0xFFFFFF00;
  static constexpr uint32_t TERM_IN  = 0xFFFFFF04;
  static constexpr uint32_t TIM_CFG  = 0xFFFFFF10;
  uint32_t term_in = 0;
  bool term_irq_pending = false;
  uint32_t tim_cfg = 0;
  bool timer_irq_pending = false;

  uint8_t  read8(uint32_t addr) const;
  void     write8(uint32_t addr, uint8_t val);
  uint32_t read32(uint32_t addr) const;
  void     write32(uint32_t addr, uint32_t val);
  void     load_hex_file(const std::string& path);
};

struct CPU{
  uint32_t gpr[16]{};
  uint32_t csr[3]{}; // 0=cause, 1=status, 2=handler

  void reset();
  uint32_t& pc(){ return gpr[15]; }
  uint32_t& sp(){ return gpr[14]; }
  void write_reg(unsigned idx, uint32_t val){ if(idx!=0) gpr[idx]=val; }
};

class Emulator{
public:
  Memory mem;
  CPU cpu;
  bool halted = false;

  void load_program_hex(const std::string& path);
  void run();

private:
  uint32_t fetch32();
  void execute(uint32_t instruction);
  static int32_t signext12(uint32_t x);
  void push32(uint32_t v);
  uint32_t pop32();
  void trap_invalid_instruction();
  void raise_interrupt(uint32_t cause);
  void print_final_state() const;
  std::chrono::steady_clock::time_point last_timer_tick;
};
