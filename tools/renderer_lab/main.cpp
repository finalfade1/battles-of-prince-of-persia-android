#include "lab.h"
#include <iostream>
#include <cstdlib>
int main(int argc,char** argv) {
    const auto report=run_renderer_lab(argc>1?static_cast<unsigned>(std::atoi(argv[1])):3);
    std::cout<<report;
    return report.rfind("PASS:",0)==0?0:1;
}
