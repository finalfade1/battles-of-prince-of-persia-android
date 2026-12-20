#include "mobile_color.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <iostream>

using namespace por::mobile;

// Construct both six-bit variants of every possible RGB555 color using
// the runner's 6-to-8 bit expansion. Check all eight channel combinations.
static uint32_t source(unsigned rgb,unsigned low){
    unsigned pixel=0x7d000000;
    for(int i=0;i<3;++i){
        unsigned c=(((rgb>>(5*i))&31u)<<1)|((low>>i)&1);
        pixel|=((c<<2)|(c>>4))<<(8*i);
    }
    return pixel;
}
int main(){
    static_assert(stable_argb(0xffefd786u)==stable_argb(0xffebd382u));
    static_assert(stable_argb(0xff000000u)==0xff000000u);
    static_assert(stable_argb(0xffffffffu)==0xffffffffu);
    for(unsigned color=0;color<32768;++color){
        unsigned expected=0x7d000000;
        for(int i=0;i<3;++i){
            unsigned c=(color>>(5*i))&31u;
            expected|=((c<<3)|(c>>2))<<(8*i);
        }
        for(unsigned variant=0;variant<8;++variant)
            assert(stable_argb(source(color,variant))==expected);
        assert(stable_argb(expected)==expected);
    }

    static DisplayPanel top,bottom;
    std::array<uint32_t,256*192> input;
    input.fill(0xffefd786u);
    auto initial=input;
    assert(top.prepare(input.data(),512,192)==input.data());
    assert(top.prepare(input.data(),256,191)==input.data());
    assert(top.prepare(nullptr,256,192)==nullptr);
    const auto* a=top.prepare(input.data(),256,192);
    assert(a!=input.data() && input==initial);
    input.fill(0xffebd382u);
    const auto* b=bottom.prepare(input.data(),256,192);
    assert(a!=b && std::equal(a,a+input.size(),b));
    input.back()=0xff000000u;
    b=bottom.prepare(input.data(),256,192);
    assert(b[input.size()-1]==0xff000000u && a[input.size()-1]!=b[input.size()-1]);
    assert(std::equal(a,a+input.size()-1,b));
    std::cout<<"All 32768 colors x 8 channel variants, panel isolation, motion and source integrity passed.\n";
}
