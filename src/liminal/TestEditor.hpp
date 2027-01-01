#pragma once
#include "SessionWriter.hpp"
#include <cassert>
#include <cstring>
using opxy::u32;
using opxy::u8;
struct Editor {
    pp::Record records[2]{};
    u32 count{1};
    u8 slot{};
    bool permit{true};
    bool scene(pp::Scene& out) {
        out={9,1,0,{},{}};
        out.rows[1]=slot;
        return true;
    }
    bool track(u32 t,const pp::Scene&,pp::View& v) {
        if (t!=1) return false;
        v={records,&count,1,1};
        return true;
    }
    bool other_ref(const pp::Scene&,u32,u32) { return false; }
    bool pitch_identity(u32,u32) { return permit; }
    void sync_writes() {}
    void publish(const u8* rows,u32 tracks) {
        assert(tracks==2);
        slot=rows[1];
    }
    void init() {
        pp::notes::Container empty{};
        u32 steps{};
        assert(pp::encode({},96,{nullptr,nullptr,1,1},empty,steps));
        std::memcpy(records[0].b+pp::NotesOffset,&empty,sizeof empty);
    }
};
