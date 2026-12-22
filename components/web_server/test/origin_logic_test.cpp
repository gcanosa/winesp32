#include <cassert>
#include <cstdio>

#include "origin_logic.h"

int main()
{
    using web::same_origin;
    assert(same_origin("http://192.168.1.50", "192.168.1.50") && same_origin("https://Radio.local:8443", "radio.local:8443"));
    assert(!same_origin("http://evil.example", "192.168.1.50") && !same_origin("http://192.168.1.50.evil.example", "192.168.1.50"));
    assert(!same_origin("http://192.168.1.50:8080", "192.168.1.50"));
    assert(!same_origin("null", "192.168.1.50") && !same_origin("", "") && !same_origin("http://", ""));
    std::puts("origin_logic: OK");
}
