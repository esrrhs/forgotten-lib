#include <gtest/gtest.h>
#include "fakengine.h"

namespace {

struct LifetimeTracker {
    static int live;

    int value;

    LifetimeTracker() : value(0) { ++live; }
    explicit LifetimeTracker(int v) : value(v) { ++live; }
    LifetimeTracker(const LifetimeTracker & other) : value(other.value) { ++live; }
    LifetimeTracker & operator=(const LifetimeTracker & other)
    {
        value = other.value;
        return *this;
    }
    ~LifetimeTracker() { --live; }
};

int LifetimeTracker::live = 0;

} // namespace

TEST(FArrayTest, BasicOperations) {
    farray<int, 5> arr;
    EXPECT_TRUE(arr.empty());
    EXPECT_EQ(arr.size(), 0u);

    EXPECT_TRUE(arr.push_back(10));
    EXPECT_TRUE(arr.push_back(20));
    EXPECT_TRUE(arr.push_back(30));
    EXPECT_EQ(arr.size(), 3u);

    int front_val = 0;
    int back_val = 0;
    EXPECT_TRUE(arr.front(front_val));
    EXPECT_TRUE(arr.back(back_val));
    EXPECT_EQ(front_val, 10);
    EXPECT_EQ(back_val, 30);

    EXPECT_EQ(arr[0], 10);
    EXPECT_EQ(arr[1], 20);
    EXPECT_EQ(arr[2], 30);

    int popped = 0;
    EXPECT_TRUE(arr.pop_back(popped));
    EXPECT_EQ(popped, 30);
    EXPECT_EQ(arr.size(), 2u);

    EXPECT_TRUE(arr.pop_front(popped));
    EXPECT_EQ(popped, 10);
    EXPECT_EQ(arr.size(), 1u);
}

TEST(FArrayTest, ExhaustionRejectsExtraPush) {
    farray<int, 3> arr;
    EXPECT_TRUE(arr.push_back(1));
    EXPECT_TRUE(arr.push_back(2));
    EXPECT_TRUE(arr.push_back(3));
    EXPECT_TRUE(arr.full());
    EXPECT_FALSE(arr.push_back(4));
    EXPECT_EQ(arr.size(), 3u);
}

TEST(FListTest, PushAndTraverse) {
    flist<int, 5> lst;
    EXPECT_TRUE(lst.empty());

    EXPECT_TRUE(lst.push_back(2));
    EXPECT_TRUE(lst.push_front(1));
    EXPECT_TRUE(lst.push_back(3));
    EXPECT_EQ(lst.size(), 3u);

    int val = 0;
    EXPECT_TRUE(lst.front(val));
    EXPECT_EQ(val, 1);
    EXPECT_TRUE(lst.back(val));
    EXPECT_EQ(val, 3);

    int expected[] = {1, 2, 3};
    int idx = 0;
    for (auto it = lst.begin(); it != lst.end(); ++it, ++idx) {
        EXPECT_EQ(*it, expected[idx]);
    }
}

TEST(FHashMapTest, InsertFindAndErase) {
    fhashmap<int, stringc, 16> map;
    EXPECT_TRUE(map.empty());

    map.insert(1, stringc("one"));
    map.insert(2, stringc("two"));
    map.insert(3, stringc("three"));
    EXPECT_EQ(map.size(), 3u);

    auto it = map.find(2);
    ASSERT_NE(it, map.end());
    EXPECT_STREQ((const char*)it->second.c_str(), "two");

    EXPECT_EQ(map.find(999), map.end());

    map.erase(2);
    EXPECT_EQ(map.size(), 2u);
    EXPECT_EQ(map.find(2), map.end());
}

TEST(FHashSetTest, InsertAndFind) {
    fhashset<int, 16> set;
    EXPECT_TRUE(set.empty());

    set.insert(42);
    set.insert(100);
    EXPECT_EQ(set.size(), 2u);

    EXPECT_NE(set.find(42), set.end());
    EXPECT_NE(set.find(100), set.end());
    EXPECT_EQ(set.find(7), set.end());

    set.erase(42);
    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(set.find(42), set.end());
}

TEST(FPoolTest, AllocationAndFree) {
    fpool<int, 4> pool;
    EXPECT_EQ(pool.size(), 0u);

    int32_t idx1 = pool.allocindex();
    int32_t idx2 = pool.allocindex();
    int32_t idx3 = pool.allocindex();
    int32_t idx4 = pool.allocindex();

    EXPECT_NE(idx1, -1);
    EXPECT_NE(idx2, -1);
    EXPECT_NE(idx3, -1);
    EXPECT_NE(idx4, -1);
    EXPECT_EQ(pool.size(), 4u);

    // Pool full
    int32_t idx5 = pool.allocindex();
    EXPECT_EQ(idx5, -1);

    EXPECT_TRUE(pool.deallocindex(idx2));
    EXPECT_EQ(pool.size(), 3u);

    int32_t idx_reused = pool.allocindex();
    EXPECT_NE(idx_reused, -1);
    EXPECT_EQ(pool.size(), 4u);
}

TEST(FPoolTest, ObjectAssignmentLifecycle) {
    LifetimeTracker::live = 0;
    {
        fpool<LifetimeTracker, 2> pool;
        LifetimeTracker * a = pool.alloc();
        LifetimeTracker * b = pool.alloc();
        ASSERT_NE(a, nullptr);
        ASSERT_NE(b, nullptr);
        EXPECT_EQ(pool.alloc(), nullptr);

        // Pool storage is raw; users construct via assignment/copy.
        *a = LifetimeTracker(1);
        *b = LifetimeTracker(2);
        EXPECT_EQ(a->value, 1);
        EXPECT_EQ(b->value, 2);

        EXPECT_TRUE(pool.dealloc(*a));
        EXPECT_NE(pool.alloc(), nullptr);
    }
    // Temporaries created above should be fully destroyed by scope end.
    EXPECT_EQ(LifetimeTracker::live, 0);
}

TEST(CircleBufferTest, WrapAroundReadWrite) {
    circle_buffer<int8_t, 8> buf;
    const int8_t first[] = {1, 2, 3, 4, 5, 6};
    ASSERT_TRUE(buf.write(first, 6));
    EXPECT_EQ(buf.size(), 6u);

    int8_t out[8] = {};
    ASSERT_TRUE(buf.read(out, 4));
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 2);
    EXPECT_EQ(out[2], 3);
    EXPECT_EQ(out[3], 4);
    EXPECT_EQ(buf.size(), 2u);

    // 2 bytes remain; writing 6 more fills capacity and wraps end index.
    const int8_t second[] = {7, 8, 9, 10, 11, 12};
    ASSERT_TRUE(buf.write(second, 6));
    EXPECT_TRUE(buf.full());
    EXPECT_FALSE(buf.write(second, 1));

    ASSERT_TRUE(buf.read(out, 8));
    const int8_t expected[] = {5, 6, 7, 8, 9, 10, 11, 12};
    for (int i = 0; i < 8; ++i) {
        EXPECT_EQ(out[i], expected[i]);
    }
    EXPECT_TRUE(buf.empty());
}

TEST(CircleBufferTest, LineSizedPartialIOWindows) {
    circle_buffer<int8_t, 8> buf;
    const int8_t data[] = {1, 2, 3, 4, 5, 6};
    ASSERT_TRUE(buf.write(data, 6));
    // Consume to shift begin so the next write window is split.
    int8_t tmp[4] = {};
    ASSERT_TRUE(buf.read(tmp, 4));
    ASSERT_TRUE(buf.write(data, 4));

    EXPECT_LT(buf.get_read_line_size(), buf.size());
    EXPECT_GT(buf.get_read_line_size(), 0u);
    EXPECT_GT(buf.get_write_line_size(), 0u);
}
