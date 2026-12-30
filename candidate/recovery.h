#pragma once
#include <string>
struct BpopRetry {
    bool pending = false;
    unsigned remaining = 0;
    unsigned take(unsigned request, bool advanced) {
        if (request) {
            pending = false;
            remaining = request == 1 ? 2 : 0;
            return request;
        }
        if (!pending || !advanced) return 0;
        pending = false;
        --remaining;
        return 1;
    }
    bool retry(unsigned request, bool success, const std::string& message) {
        pending = request == 1 && !success && remaining &&
            message.find("savestate GPU3D command state is invalid") != std::string::npos;
        return pending;
    }
};
