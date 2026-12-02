#include <gtest/gtest.h>
#include "fakengine.h"

#include <chrono>
#include <functional>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace {

typedef circle_buffer<int8_t, 4096> test_queue;
typedef tcpsocket<test_queue> test_sock;
typedef circle_buffer<int8_t, 1024> test_line_buffer;
typedef netmsg<test_line_buffer> test_msg;

uint16_t unique_port()
{
    // Prefer ephemeral-ish high ports; pid keeps parallel CI jobs apart.
    return static_cast<uint16_t>(41000 + (getpid() % 20000));
}

bool wait_until(const std::function<bool()> & pred, int timeout_ms = 2000)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return pred();
}

test_msg make_payload_msg(int16_t value)
{
    test_msg msg;
    EXPECT_TRUE(msg.write(value));
    return msg;
}

bool pump_once(test_sock & sender, test_sock & receiver)
{
    if (!sender.flush()) {
        return false;
    }
    if (!receiver.fill()) {
        return false;
    }
    return true;
}

} // namespace

TEST(NetworkProtocolTest, StickyPacketsAcrossTwoMessages)
{
    circle_buffer<int8_t, 256> wire;
    test_msg first = make_payload_msg(11);
    test_msg second = make_payload_msg(22);
    ASSERT_TRUE(wire.write(first));
    ASSERT_TRUE(wire.write(second));
    EXPECT_GT(wire.size(), 0u);

    test_msg got1;
    test_msg got2;
    ASSERT_TRUE(wire.read(got1));
    ASSERT_TRUE(wire.read(got2));

    int16_t v1 = 0;
    int16_t v2 = 0;
    EXPECT_TRUE(got1.read(v1));
    EXPECT_TRUE(got2.read(v2));
    EXPECT_EQ(v1, 11);
    EXPECT_EQ(v2, 22);
    EXPECT_TRUE(wire.empty());
}

TEST(NetworkProtocolTest, HalfPacketThenComplete)
{
    circle_buffer<int8_t, 256> complete;
    test_msg src = make_payload_msg(77);
    ASSERT_TRUE(complete.write(src));

    int8_t raw[256];
    const size_t total = complete.size();
    ASSERT_TRUE(complete.read(raw, total));
    ASSERT_GE(total, 4u);

    circle_buffer<int8_t, 256> wire;
    const size_t half = total / 2;
    ASSERT_TRUE(wire.write(raw, half));

    test_msg partial;
    EXPECT_FALSE(wire.read(partial));
    EXPECT_EQ(wire.size(), half);

    ASSERT_TRUE(wire.write(raw + half, total - half));
    test_msg got;
    ASSERT_TRUE(wire.read(got));
    int16_t value = 0;
    EXPECT_TRUE(got.read(value));
    EXPECT_EQ(value, 77);
}

TEST(NetworkProtocolTest, MalformedHeaderIsRejected)
{
    circle_buffer<int8_t, 64> wire;
    // Valid framing is: 2-byte magic (2012) + 2-byte payload size + payload.
    // Feed a wrong magic with a plausible size so deserialize fails without assert.
    const uint16_t bad_magic = 0xBEEF;
    const uint16_t payload_size = 2;
    const int16_t payload = 9;
    ASSERT_TRUE(wire.write(reinterpret_cast<const int8_t *>(&bad_magic), sizeof(bad_magic)));
    ASSERT_TRUE(wire.write(reinterpret_cast<const int8_t *>(&payload_size), sizeof(payload_size)));
    ASSERT_TRUE(wire.write(reinterpret_cast<const int8_t *>(&payload), sizeof(payload)));

    const size_t before = wire.size();
    test_msg msg;
    EXPECT_FALSE(wire.read(msg));
    // circle_buffer::read(OT) restores on failure, so a bad frame stays buffered.
    EXPECT_EQ(wire.size(), before);
}

TEST(NetworkLoopbackTest, PartialFlushFillDisconnectAndReconnect)
{
    const uint16_t port = unique_port();

    tcp_socket_server_param server_param;
    server_param.ip = "127.0.0.1";
    server_param.port = port;
    server_param.is_non_blocking = false;
    server_param.backlog = 4;
    server_param.socket_send_buffer_size = 8 * 1024;
    server_param.socket_recv_buffer_size = 8 * 1024;

    test_sock server;
    ASSERT_TRUE(server.ini(server_param));

    tcp_socket_link_param client_param;
    client_param.ip = "127.0.0.1";
    client_param.port = port;
    client_param.is_non_blocking = false;
    client_param.socket_send_buffer_size = 8 * 1024;
    client_param.socket_recv_buffer_size = 8 * 1024;

    test_sock client;
    ASSERT_TRUE(client.ini(client_param));
    ASSERT_TRUE(client.reconnect());

    test_sock accepted;
    ASSERT_TRUE(server.accept(accepted));
    ASSERT_TRUE(accepted.connected());
    ASSERT_TRUE(client.connected());

    // Queue several messages, then flush/fill in small steps (partial I/O path).
    for (int16_t i = 0; i < 8; ++i) {
        ASSERT_TRUE(client.send(make_payload_msg(i)));
    }

    int received = 0;
    ASSERT_TRUE(wait_until([&]() {
        if (!pump_once(client, accepted)) {
            return false;
        }
        test_msg msg;
        while (accepted.recv(msg)) {
            int16_t value = -1;
            EXPECT_TRUE(msg.read(value));
            EXPECT_EQ(value, static_cast<int16_t>(received));
            ++received;
        }
        return received >= 8;
    }));
    EXPECT_EQ(received, 8);

    // Peer disconnect should surface on fill().
    ASSERT_TRUE(client.close());
    ASSERT_TRUE(wait_until([&]() {
        return !accepted.fill();
    }));

    // Reconnect and exchange again.
    ASSERT_TRUE(client.ini(client_param));
    ASSERT_TRUE(client.reconnect());
    test_sock accepted2;
    ASSERT_TRUE(server.accept(accepted2));

    ASSERT_TRUE(client.send(make_payload_msg(123)));
    ASSERT_TRUE(wait_until([&]() {
        if (!pump_once(client, accepted2)) {
            return false;
        }
        test_msg msg;
        if (!accepted2.recv(msg)) {
            return false;
        }
        int16_t value = 0;
        EXPECT_TRUE(msg.read(value));
        EXPECT_EQ(value, 123);
        return true;
    }));

    ASSERT_TRUE(accepted2.send(make_payload_msg(456)));
    ASSERT_TRUE(wait_until([&]() {
        if (!pump_once(accepted2, client)) {
            return false;
        }
        test_msg msg;
        if (!client.recv(msg)) {
            return false;
        }
        int16_t value = 0;
        EXPECT_TRUE(msg.read(value));
        EXPECT_EQ(value, 456);
        return true;
    }));
}

TEST(NetworkLoopbackTest, SendQueueBufferFull)
{
    typedef circle_buffer<int8_t, 64> tiny_queue;
    typedef tcpsocket<tiny_queue> tiny_sock;
    typedef netmsg<circle_buffer<int8_t, 32>> tiny_msg;

    tiny_sock sock;
    // No live connection required: send() only enqueues into the local buffer.
    int accepted = 0;
    for (int i = 0; i < 64; ++i) {
        tiny_msg msg;
        int16_t value = static_cast<int16_t>(i);
        ASSERT_TRUE(msg.write(value));
        if (!sock.send(msg)) {
            break;
        }
        ++accepted;
    }
    EXPECT_GT(accepted, 0);
    tiny_msg overflow;
    int16_t value = 999;
    ASSERT_TRUE(overflow.write(value));
    EXPECT_FALSE(sock.send(overflow));
}
