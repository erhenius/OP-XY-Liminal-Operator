#if LO_PRINT
#include "TestEditor.hpp"
namespace print_fixture {
namespace rc=opxy::platform::r31;
bool editing{},enabled{},shortWrite{},badReadback{},transpose{};
u32 parked{},commits{},notifications{},scaleOne=1,recordBusy{};
u8 files[2][6]{};
pp::Record records[8][16]{};
constexpr u32 base=0x10000+0xd7c, stride=0x53f44;
u8* rows() { return memory+0x98+33*memory[6]; }
u32 pattern(u32 t) {
    assert(t<8 && rows()[t]<patternCounts[t]);
    return base+t*stride+rows()[t]*pp::RecordBytes;
}
u32 steps(u32 t) { return records[t][rows()[t]].b[0]; }
u32 rate(u32 t) { return records[t][rows()[t]].b[8]; }
u32 pitch(u32 t,u32 k) { assert(t<8 && k<128); return k+transpose; }
void begin(u32 e) { assert(e==rc::editor); }
void notify(const void* replacement) {
    ++notifications;
    std::memcpy(rows(),replacement,pp::SceneBytes);
}
void refresh(u32 t) { assert(t<8 && rows()[t]<patternCounts[t]); }
void commit(u32 e,u32 t) { begin(e); refresh(t); ++commits; }
void* openFile(const char* path,const char* mode) {
    const bool b=!std::strcmp(path,"/fat32/print-player-b.cfg");
    if (!b && std::strcmp(path,"/fat32/print-player-a.cfg"))
        return reinterpret_cast<decltype(&openFile)>(project_map(rc::fileOpen))(path,mode);
    if (!std::strcmp(mode,"wb")) std::memset(files[b],0,6);
    else { assert(!std::strcmp(mode,"rb")); if (!files[b][0]) return nullptr; }
    return files[b];
}
u32 readFile(void* p,u32 size,u32 n,void* f) {
    if (f!=files[0] && f!=files[1])
        return reinterpret_cast<decltype(&readFile)>(project_map(rc::fileRead))(p,size,n,f);
    assert(size==1 && n==6);
    std::memcpy(p,f,n);
    return n;
}
u32 writeFile(const void* p,u32 size,u32 n,void* f) {
    if (f!=files[0] && f!=files[1])
        return reinterpret_cast<decltype(&writeFile)>(project_map(rc::fileWrite))(p,size,n,f);
    assert(size==1 && n==6);
    if (shortWrite) n=2;
    std::memcpy(f,p,n);
    if (badReadback) static_cast<u8*>(f)[5]^=1;
    return n;
}
int closeFile(void* f) {
    if (f==files[0] || f==files[1]) return 0;
    return reinterpret_cast<decltype(&closeFile)>(project_map(rc::fileClose))(f);
}
void pref(unsigned slot,u8 seq,u8 setting,u8 listen) {
    u8 p[]={'P','6',seq,setting,listen,u8(0xae^seq^setting^listen)};
    std::memcpy(files[slot],p,sizeof p);
}
Address map(Address a) {
    if (!enabled) return 0;
    if (a==rc::fileOpen) return reinterpret_cast<Address>(&openFile);
    if (a==rc::fileRead) return reinterpret_cast<Address>(&readFile);
    if (a==rc::fileWrite) return reinterpret_cast<Address>(&writeFile);
    if (a==rc::fileClose) return reinterpret_cast<Address>(&closeFile);
    if (!editing) return 0;
    if (a>=base && a<base+8*stride) {
        const auto relative=a-base;
        if (relative%stride<sizeof records[0])
            return reinterpret_cast<Address>(records[relative/stride])+relative%stride;
    }
    if (a==rc::playing+2) return reinterpret_cast<Address>(&recordBusy);
    if (a==rc::tickNumerator || a==rc::tickDenominator) return reinterpret_cast<Address>(&scaleOne);
    if (a==rc::patternAddr) return reinterpret_cast<Address>(&pattern);
    if (a==rc::currentSlot) return reinterpret_cast<Address>(&steps);
    if (a==rc::rateIndex) return reinterpret_cast<Address>(&rate);
    if (a==rc::pitchKey) return reinterpret_cast<Address>(&pitch);
    if (a==rc::beginEdit) return reinterpret_cast<Address>(&begin);
    if (a==rc::notifyPattern) return reinterpret_cast<Address>(&notify);
    if (a==rc::refreshTrack) return reinterpret_cast<Address>(&refresh);
    if (a==rc::commitEdit) return reinterpret_cast<Address>(&commit);
    return 0;
}
}
extern "C" bool sdk_bar_has_parked(const void* project,unsigned t) {
    assert(project==memory && t<8);
    return (print_fixture::parked & (1u<<t))!=0;
}
#endif
