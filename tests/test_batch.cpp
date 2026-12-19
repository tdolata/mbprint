#include "batch.hpp"
#include "check.hpp"
#include "fake_reader.hpp"
#include "poll.hpp"
#include <ostream>

using namespace std;

static ostream &operator<<(ostream &os, const Block &b) { return os << "{" << b.index << "," << b.count << "}"; }

static ostream &operator<<(ostream &os, const pair<int, int> &p) { return os << "(" << p.first << "," << p.second << ")"; }

template <typename T>
static ostream &operator<<(ostream &os, const vector<T> &v) {
    os << "[";
    for (auto &x : v) os << x << " ";
    return os << "]";
}

using Blocks = vector<Block>;
using Requests = vector<pair<int, int>>;


TEST(plan_merges_adjacent_and_overlapping) {
    CHECK_EQ(PlanBlocks({{0, 2}, {2, 1}, {3, 2}}, 0), (Blocks{{0, 5}}));
    CHECK_EQ(PlanBlocks({{0, 2}, {1, 1}, {0, 2}}, 0), (Blocks{{0, 2}}));
}

TEST(plan_is_order_independent) {
    CHECK_EQ(PlanBlocks({{10, 1}, {0, 2}, {5, 1}}, 125), (Blocks{{0, 11}}));
}

TEST(plan_respects_gap) {
    CHECK_EQ(PlanBlocks({{0, 1}, {5, 1}}, 4), (Blocks{{0, 6}}));
    CHECK_EQ(PlanBlocks({{0, 1}, {5, 1}}, 3), (Blocks{{0, 1}, {5, 1}}));
    CHECK_EQ(PlanBlocks({{0, 1}, {5, 1}}, 0), (Blocks{{0, 1}, {5, 1}}));
}

TEST(plan_respects_request_size) {
    CHECK_EQ(PlanBlocks({{0, 1}, {124, 1}}, 125), (Blocks{{0, 125}}));
    CHECK_EQ(PlanBlocks({{0, 1}, {124, 2}}, 125), (Blocks{{0, 1}, {124, 2}}));
    CHECK_EQ(PlanBlocks({{0, 2}, {100, 2}, {200, 2}}, 125), (Blocks{{0, 102}, {200, 2}}));
}

TEST(plan_empty) {
    CHECK(PlanBlocks({}, 125).empty());
}

TEST(render_uses_one_request) {
    FakeReader r;
    for (int i = 0; i < 20; i++) r.regs[i] = (uint16_t)i;
    Poll p("{%d:e0} {%d:e5} {%d:a10} {%d:e19} {%d:e5}");
    CHECK_EQ(p.Render(r), string("0 5 655371 19 5"));
    CHECK_EQ(r.requests, (Requests{{0, 20}}));
}

TEST(render_with_gap_zero_reads_separately) {
    FakeReader r;
    for (int i = 0; i < 20; i++) r.regs[i] = (uint16_t)i;
    Poll p("{%d:e0} {%d:e1} {%d:e5}", 0);
    CHECK_EQ(p.Render(r), string("0 1 5"));
    CHECK_EQ(r.requests, (Requests{{0, 2}, {5, 1}}));
}

TEST(render_splits_block_on_illegal_address_and_remembers) {
    FakeReader r;
    r.regs = {{0, 1}, {1, 2}, {10, 3}};   // registers 2..9 do not exist
    Poll p("{%d:e0} {%d:e1} {%d:e10}");
    CHECK_EQ(p.Requests(), (Blocks{{0, 11}}));

    CHECK_EQ(p.Render(r), string("1 2 3"));
    CHECK_EQ(r.requests, (Requests{{0, 11}, {0, 2}, {10, 1}}));
    CHECK_EQ(p.Requests(), (Blocks{{0, 2}, {10, 1}}));

    r.requests.clear();
    CHECK_EQ(p.Render(r), string("1 2 3"));
    CHECK_EQ(r.requests, (Requests{{0, 2}, {10, 1}}));
}

TEST(render_reports_missing_register) {
    FakeReader r;
    r.regs = {{0, 1}};
    Poll p("{%d:e0} {%d:e3}");
    CHECK_THROWS(p.Render(r));
}
