#pragma once
#include <opxy/core/Types.hpp>
/// Narrow, synchronous GUI contract. The detector never sees project or player pointers.
namespace liminal::mic {
void frame(unsigned project,unsigned generation,unsigned track,bool onInstrument,bool playable,bool idle);
bool key(const opxy::u32* event,bool eligible,bool shift,unsigned track);
bool turn(opxy::u32 track,opxy::u32 slot,const opxy::i32* event,bool shift);
bool piano(unsigned track,unsigned pitch,unsigned velocity);
void stop();
bool heldHum();
bool current(unsigned project,unsigned generation);
bool settings(unsigned index,void*,unsigned size,bool write);
bool available(void*,unsigned,unsigned);
void note(void*,unsigned,unsigned,unsigned);
bool move(unsigned,unsigned,unsigned,unsigned);
void takeover(unsigned,unsigned);
void reset();
int lowest(unsigned track);
}
extern "C" unsigned liminal_panel_ms();
extern "C" void liminal_mic_panel_update();
