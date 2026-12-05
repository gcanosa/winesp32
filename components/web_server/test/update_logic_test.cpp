#include <cassert>
#include <cstdio>

#include "update_logic.h"

int main()
{
    using namespace update;
    assert(version_number("v1.2.3") == 1002003 && version_number("1.2.3") == 1002003);
    assert(version_number("v1.0.0-3-g62d68fa-dirty") == 1000000);
    assert(version_number("62d68fa") == -1 && version_number("") == -1 && version_number("v1.2") == -1);
    assert(newer("v1.0.0", "62d68fa"));            // first release over a dev build
    assert(newer("v1.0.10", "v1.0.9"));            // numeric, not text order
    assert(!newer("v1.0.0", "v1.0.0") && !newer("v1.0.0", "v1.0.0-2-gabc") && !newer("v0.9.9", "v1.0.0"));
    assert(!newer("nightly", "62d68fa"));          // a tag that isn't a version never offers itself
    std::puts("update_logic: OK");
}
