#include "renderer_lab/recovery_model.h"
#include <iostream>
int main(){
    if(!recovery033::self_test()){std::cerr<<"FAIL: model invariants\n";return 1;}
    std::ostringstream out;
    if(!recovery033::matrix(out)){std::cerr<<"FAIL: stress matrix invariants\n";return 1;}
    std::cout<<"PASS: sample conservation, bounded skips, reserve/callback stress, forced-stall recovery\n"<<out.str();
}
