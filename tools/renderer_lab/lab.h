#pragma once
#include <string>
// Performs actual software-rasterizer A/B tests and isolated renderer timings.
// Returns a plain-text report, beginning with PASS or FAIL.
std::string run_renderer_lab(unsigned trials = 3);
