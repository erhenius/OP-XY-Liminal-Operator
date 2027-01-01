@MIC_PORT@
namespace opxy::platform::mic_source {
@MIC_SETTINGS@
}
namespace liminal::mic {
using namespace opxy::platform;
bool current(unsigned id,unsigned gen) {
    return id && !word(mic_source::loading) && word(mic_source::projectPtr)==id &&
           word(mic_source::generation)==gen;
}
bool settings(unsigned index,void* data,unsigned len,bool write) {
    if (index>1 || !data || !len) return false;
    const char* path=index?"/fat32/liminal-mic-b.cfg":"/fat32/liminal-mic-a.cfg";
    auto file=stock<void*(const char*,const char*)>(mic_source::fileOpen)(path,write?"wb":"rb");
    if (!file) return false;
    const u32 n=write?stock<u32(const void*,u32,u32,void*)>(mic_source::fileWrite)(data,1,len,file):
                      stock<u32(void*,u32,u32,void*)>(mic_source::fileRead)(data,1,len,file);
    return !stock<int(void*)>(mic_source::fileClose)(file) && n==len;
}
void update() {
    const auto track=byte(kSelectedTrack);
    const auto id=word(mic_source::loading)?0u:word(mic_source::projectPtr);
    frame(id,word(mic_source::generation),track,word(kScreen)==0 && track<8,true,
          !byte(mic_source::playing) && !byte(mic_source::playing+1) &&
          !byte(mic_source::playing+2) && !byte(mic_source::playing+3));
}
}
