#pragma once
#include <cstdint>
#include <cstring>

namespace por::mobile {

// AB2P, direct boot. Read only on the emulation thread between frames.
// Resolve guest pointers on each sample, since loading a save can replace RAM.
// A resident text table alone is not evidence of an open tutorial.
class TutorialReader {
    const uint8_t* data;
    uint32_t size;
    static constexpr uint32_t base=0x02000000, root=0x0213e040;
    bool valid(uint32_t p) const {
        return data && size==0x400000 && p>=base && p-base<=size-4 && !(p&3);
    }
    uint32_t word(uint32_t p) const {
        if(!valid(p))return 0;
        uint32_t value;
        std::memcpy(&value,data+(p-base),4);
        return value; // Android arm64 and the desktop test runner are little endian.
    }
public:
    TutorialReader(const uint8_t* ram,uint32_t length):data(ram),size(length){}
    // Zero hides the hint. Otherwise the high digits identify the lesson
    // (one-based) and the last two digits identify its three-line page.
    int read() const {
        if(word(root)!=0x0212374c)return 0;
        uint32_t node=word(root+4);
        for(int i=0;i<16 && node!=root && valid(node);++i,node=word(node+4)){
            if(word(node)!=0x02122d64)continue;
            const uint32_t control=word(node+16), text=word(node+20);
            if(word(control)!=0x02129434 || !valid(text) || word(text)!=0x20202020)return 0;
            const uint32_t panel=word(control+40);
            if(word(panel)!=0x02127dbc || word(panel+0xc4)!=text ||
               !valid(word(panel+0xc8)) || !valid(word(panel+0xac)))return 0;
            // Block header is stride 12, count 43. The table location and
            // actual strings depend on the selected language and allocation.
            const uint32_t lines=word(text+4), end=(word(panel+0xd8)>>16)&255;
            if(!end || end>lines || lines>60 || !valid(word(text+8)))return 0;
            for(int lesson=0;lesson<43;++lesson){
                uint32_t start=text-12*lesson;
                if(word(start-8)==12 && word(start-4)==43)
                    return 100*(lesson+1)+(end-1)/3;
                if(word(start-12)!=0x20202020)break;
            }
            return 0;
        }
        return 0;
    }
};
} // namespace por::mobile
