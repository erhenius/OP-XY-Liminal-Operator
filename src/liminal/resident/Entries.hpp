#pragma once
#include <opxy/core/Types.hpp>

// Platform-only ABI. The resident service owns these symbols even without a tool.
extern "C" {
using LiminalSend=opxy::u32(void*,opxy::u32,const opxy::u8*,opxy::u32,opxy::u32,opxy::u32,opxy::u32);
LiminalSend liminal_final_attack __asm__("liminal_final_attack");
LiminalSend liminal_final_release __asm__("liminal_final_release");
LiminalSend liminal_final_clear __asm__("liminal_final_clear");
}
