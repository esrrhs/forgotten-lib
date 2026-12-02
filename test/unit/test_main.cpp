#include <gtest/gtest.h>
#include "fakengine.h"

#ifdef WIN32
namespace {
// Loopback socket tests call tcpsocket::ini() directly, without constructing
// fengine, so Winsock must be started here on Windows.
struct WinsockGuard {
    bool ok = false;
    WinsockGuard()
    {
        WSADATA wsa_data;
        ok = (WSAStartup(MAKEWORD(2, 2), &wsa_data) == 0);
    }
    ~WinsockGuard()
    {
        if (ok) {
            WSACleanup();
        }
    }
};
} // namespace
#endif

int main(int argc, char **argv) {
#ifdef WIN32
    WinsockGuard winsock;
    if (!winsock.ok) {
        return 1;
    }
#endif
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
