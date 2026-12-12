// Tests for core/Portal.h: the frame of a Nether portal and the order it is built in.

#include "core/Portal.h"

#include <cstdlib>

void check(bool ok, char const* what);

void portalTests() {
    using namespace karakuri;
    auto frame = portalFrame();
    int  obsidian = 0, other = 0;
    for (auto const& c : frame) (c.obsidian ? obsidian : other)++;
    check(obsidian == 10 && other == 4 && frame.size() == 14, "portal: ten obsidian and four corners");
    // Every cell after the first row has one placed before it beside, under or over it.
    bool supported = true;
    for (size_t i = 0; i < frame.size(); ++i) {
        if (frame[i].dy == 0) continue;
        bool any = false;
        for (size_t j = 0; j < i; ++j) {
            int d = std::abs(frame[i].dx - frame[j].dx) + std::abs(frame[i].dy - frame[j].dy);
            if (d == 1) any = true;
        }
        supported = supported && any;
    }
    check(supported, "portal: every block has one to be placed against");
    check(portalInside().size() == 6, "portal: two by three inside");
}
