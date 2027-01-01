#pragma once
#include "Entries.hpp"

// Private SDK platform contract. These definitions are independent of project,
// editor and tool lifetimes. Only the platform has access to the board ABI.
namespace liminal::platform {
struct FinalNotes {
    LiminalSend* attack;
    LiminalSend* release;
    LiminalSend* clear;
};
const FinalNotes& finalNotes();
}
