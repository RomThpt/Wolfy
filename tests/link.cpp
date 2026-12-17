#include "LinkSession.h"
#include <cassert>
#include <string>

using namespace wolfy;

int main() {
    assert(LinkSession::local("192.168.4.1") && LinkSession::local("192.168.4.1:80"));
    assert(!LinkSession::local("192.168.4.10") && !LinkSession::local("wolfy.invalid"));
    LinkSession session;
    assert(!session.active() && !session.accepts("") && !session.queue(0) && !session.take());
    uint8_t bytes[16]{0x1a, 0x7f, 0x00, 0xf0};
    session.start(bytes);
    const std::string first = session.token();
    assert(first == "1a7f00f0000000000000000000000000");
    assert(session.accepts(first.c_str()) && !session.accepts("1a7f") && !session.accepts(""));
    constexpr uint32_t start = UINT32_MAX - 1000;
    assert(session.queue(start));
    assert(!session.queue(start + 1));
    assert(session.take() && !session.take());
    assert(!session.queue(start + 1999));
    assert(session.queue(start + 2000));
    assert(!session.queue(start + 4000)); // No second command before polling.
    session.close();
    assert(!session.accepts(first.c_str()) && !session.take() && !session.queue(start + 5000));
    session.erase();
    assert(!*session.token());
    ++bytes[15];
    session.start(bytes);
    assert(!session.accepts(first.c_str()) && session.accepts(session.token()));
    assert(session.queue(0) && session.take());
}
