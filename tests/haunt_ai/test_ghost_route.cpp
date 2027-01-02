#include <gtest/gtest.h>
#include "qa_support.h"
#include "haunt/controller.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <string>

using namespace haunt;

namespace {

struct World {
    bool blocked = false;
    std::set<std::string> doors;
    std::function<bool(Point, Point)> clearFn;

    bool clear(Point a, Point b) {
        if (clearFn) return clearFn(a, b);
        return !blocked;
    }
    bool open(const std::string& id) const { return doors.count(id) != 0; }
};

// Closed axis-aligned rectangle test (Liang-Barsky) used to model furniture.
bool hitsRect(Point a, Point b, double x0, double x1, double z0, double z1) {
    double t0 = 0.0;
    double t1 = 1.0;
    const double dx = b.x - a.x;
    const double dz = b.z - a.z;
    const double p[4] = {-dx, dx, -dz, dz};
    const double q[4] = {a.x - x0, x1 - a.x, a.z - z0, z1 - a.z};
    for (int i = 0; i < 4; ++i) {
        if (std::abs(p[i]) < 1e-12) {
            if (q[i] < 0.0) return false;
            continue;
        }
        const double r = q[i] / p[i];
        if (p[i] < 0.0) {
            if (r > t1) return false;
            if (r > t0) t0 = r;
        } else {
            if (r < t0) return false;
            if (r < t1) t1 = r;
        }
    }
    return t0 <= t1;
}

World withFurniture() {
    World w;
    w.clearFn = [](Point a, Point b) {
        return !hitsRect(a, b, 6.9, 7.1, -7.15, -6.85);
    };
    return w;
}

} // namespace

TEST(GhostRoute, RoomClassificationCorridorAndLivingEdges) {
    struct Case {
        Point p;
        int chapter;
        Room expected;
    };
    const Case cases[] = {
        {{0.5, -7.0}, 1, Outside},
        {{1.5, -7.0}, 1, Outside},
        {{1.51, -7.0}, 1, Corridor},
        {{7.0, -8.0}, 1, Corridor},
        {{7.0, -8.001}, 1, Outside},
        {{7.0, -6.0}, 1, Corridor},
        {{7.0, -5.999}, 1, Living},
        {{8.999, -5.999}, 1, Living},
        {{9.001, -5.999}, 1, Outside},
        {{1.5, -7.0}, 2, Outside},
        {{1.51, -7.0}, 2, Corridor},
        {{7.0, -8.0}, 2, Corridor},
        {{17.9, -7.0}, 1, Outside},
        {{0.0, -7.0}, 1, Outside},
    };
    for (const Case& c : cases) {
        EXPECT_EQ(room(c.p, c.chapter), c.expected)
            << "chapter " << c.chapter << " point " << c.p.x << "," << c.p.z;
    }
}

TEST(GhostRoute, RoomClassificationKitchenBedroomAndHallEdges) {
    struct Case {
        Point p;
        int chapter;
        Room expected;
    };
    const Case cases[] = {
        {{9.0, -5.9}, 2, Kitchen},
        {{8.9, -5.9}, 2, Living},
        {{11.0, -4.0}, 2, Kitchen},
        {{14.0, -7.0}, 2, Hall},
        {{14.0, -6.0}, 2, Hall},
        {{14.0, -5.999}, 2, Outside},
        {{13.999, -7.0}, 2, Corridor},
        {{14.0, -8.5}, 2, Hall},
        {{17.9, -7.0}, 2, Hall},
        {{18.0, -7.0}, 2, Outside},
        {{7.0, -8.001}, 2, Bedroom},
        {{8.0, -8.001}, 2, Outside},
        {{4.0, -11.0}, 2, Bedroom},
        {{7.0, -13.9}, 2, Bedroom},
        {{8.0, -13.9}, 2, Outside},
        {{11.0, -4.0}, 1, Outside},
        {{14.0, -7.0}, 1, Outside},
        {{4.0, -11.0}, 1, Outside},
        {{7.0, -11.0}, 1, Outside},
    };
    for (const Case& c : cases) {
        EXPECT_EQ(room(c.p, c.chapter), c.expected)
            << "chapter " << c.chapter << " point " << c.p.x << "," << c.p.z;
    }
}

TEST(GhostRoute, RoomClassificationBasementEdges) {
    struct Case {
        Point p;
        Room expected;
    };
    const Case cases[] = {
        {{7.0, -7.0}, Passage},
        {{7.0, -6.999}, Main},
        {{7.0, -8.8}, Passage},
        {{7.0, -8.801}, Store},
        {{8.49, -9.0}, Store},
        {{8.5, -9.0}, Shop},
        {{13.999, -9.0}, Shop},
        {{14.0, -9.0}, Power},
        {{1.5, -7.0}, Passage},
        {{17.9, -9.0}, Power},
        {{18.0, -9.0}, Outside},
        {{0.0, -7.0}, Outside},
        {{7.0, 0.0}, Outside},
        {{7.0, -14.0}, Outside},
        {{7.0, -13.999}, Store},
        {{10.0, -6.0}, Main},
    };
    for (const Case& c : cases) {
        EXPECT_EQ(room(c.p, 3), c.expected) << "point " << c.p.x << "," << c.p.z;
    }
}

TEST(GhostRoute, AllowedRoomsPerChapterTable) {
    const bool expected[3][11] = {
        {false, true, true, false, false, false, false, false, false, false, false},
        {false, true, true, true, true, true, false, false, false, false, false},
        {false, false, false, false, false, false, true, true, true, true, true},
    };
    for (int chapter = 1; chapter <= 3; ++chapter) {
        for (int r = 0; r <= static_cast<int>(Power); ++r) {
            EXPECT_EQ(allowed(static_cast<Room>(r), chapter), expected[chapter - 1][r])
                << "chapter " << chapter << " room " << r;
        }
    }
    EXPECT_FALSE(allowed(Outside, 1));
    EXPECT_FALSE(allowed(Outside, 2));
    EXPECT_FALSE(allowed(Outside, 3));
}

TEST(GhostRoute, DirectSameRoomRoutesReportGoalAndExactLength) {
    World w;
    Route a = route({2.0, -7.0}, {7.5, -7.0}, 1, w);
    EXPECT_NEAR(a.length, 5.5, 1e-9);
    EXPECT_TRUE(a.direct);
    ASSERT_EQ(a.points.size(), 1u);
    EXPECT_DOUBLE_EQ(a.points[0].x, 7.5);
    EXPECT_DOUBLE_EQ(a.points[0].z, -7.0);
    Route b = route({5.0, -7.0}, {5.0, -7.0}, 1, w);
    EXPECT_DOUBLE_EQ(b.length, 0.0);
    EXPECT_TRUE(b.direct);
    ASSERT_EQ(b.points.size(), 1u);
    EXPECT_DOUBLE_EQ(b.points[0].x, 5.0);
    EXPECT_DOUBLE_EQ(b.points[0].z, -7.0);
    Route c = route({2.0, -7.0}, {13.0, -7.0}, 2, w);
    EXPECT_NEAR(c.length, 11.0, 1e-9);
    EXPECT_TRUE(c.direct);
    EXPECT_EQ(c.points.size(), 1u);
    Route d = route({13.0, -7.0}, {2.0, -7.0}, 2, w);
    EXPECT_NEAR(d.length, 11.0, 1e-9);
    EXPECT_TRUE(d.direct);
    Route shortRoute = route({2.0, -7.0}, {2.65, -7.0}, 1, w);
    EXPECT_NEAR(shortRoute.length, 0.65, 1e-9);
    EXPECT_TRUE(shortRoute.direct);
    Route longer = route({2.0, -7.0}, {2.66, -7.0}, 1, w);
    EXPECT_NEAR(longer.length, 0.66, 1e-9);
    EXPECT_TRUE(longer.direct);
    Route none;
    EXPECT_EQ(none.length, infinity);
    EXPECT_FALSE(none.direct);
    EXPECT_TRUE(none.points.empty());
}

TEST(GhostRoute, ClosedBedroomDoorBlocksRouteInChaptersOneAndTwo) {
    World w;
    Route a = route({7.0, -7.8}, {7.0, -8.2}, 2, w);
    EXPECT_EQ(a.length, infinity);
    EXPECT_FALSE(a.direct);
    EXPECT_TRUE(a.points.empty());
    Route b = route({2.0, -7.0}, {7.0, -8.2}, 2, w);
    EXPECT_EQ(b.length, infinity);
    EXPECT_FALSE(w.open("ARCH_Door_Bedroom_35"));
    Route c = route({7.0, -7.8}, {7.0, -8.2}, 1, w);
    EXPECT_EQ(c.length, infinity);
    World opened;
    opened.doors.insert("ARCH_Door_Bedroom_35");
    EXPECT_TRUE(opened.open("ARCH_Door_Bedroom_35"));
    Route d = route({7.0, -7.8}, {7.0, -8.2}, 1, opened);
    EXPECT_EQ(d.length, infinity);
    EXPECT_FALSE(allowed(Bedroom, 1));
}

TEST(GhostRoute, OpenBedroomDoorCreatesShortDirectRoute) {
    World w;
    w.doors.insert("ARCH_Door_Bedroom_35");
    Route r = route({7.0, -7.8}, {7.0, -8.2}, 2, w);
    EXPECT_NEAR(r.length, 0.4, 1e-9);
    EXPECT_TRUE(r.direct);
    ASSERT_EQ(r.points.size(), 2u);
    EXPECT_NEAR(r.points[0].x, 7.0, 1e-9);
    EXPECT_NEAR(r.points[0].z, -8.0, 1e-9);
    EXPECT_NEAR(r.points[1].x, 7.0, 1e-9);
    EXPECT_NEAR(r.points[1].z, -8.2, 1e-9);
    Route far = route({2.0, -7.0}, {7.0, -8.2}, 2, w);
    EXPECT_NEAR(far.length, std::sqrt(26.0) + 0.2, 1e-9);
    EXPECT_FALSE(far.direct);
    ASSERT_EQ(far.points.size(), 2u);
    EXPECT_NEAR(far.points[0].x, 7.0, 1e-9);
    EXPECT_NEAR(far.points[0].z, -8.0, 1e-9);
    EXPECT_NEAR(far.points[1].x, 7.0, 1e-9);
    EXPECT_NEAR(far.points[1].z, -8.2, 1e-9);
}

TEST(GhostRoute, LivingDoorControlsCorridorToLivingRoute) {
    World closed;
    Route a = route({2.0, -7.0}, {8.0, -4.0}, 2, closed);
    EXPECT_EQ(a.length, infinity);
    EXPECT_FALSE(a.direct);
    EXPECT_TRUE(a.points.empty());
    World opened;
    opened.doors.insert("ARCH_Door_Living_33");
    Route b = route({2.0, -7.0}, {8.0, -4.0}, 2, opened);
    EXPECT_NEAR(b.length, 6.710791, 1e-6);
    EXPECT_FALSE(b.direct);
    ASSERT_EQ(b.points.size(), 2u);
    EXPECT_NEAR(b.points[0].x, 4.2, 1e-9);
    EXPECT_NEAR(b.points[0].z, -6.0, 1e-9);
    EXPECT_NEAR(b.points[1].x, 8.0, 1e-9);
    EXPECT_NEAR(b.points[1].z, -4.0, 1e-9);
    Route c = route({2.0, -7.0}, {8.0, -4.0}, 1, opened);
    EXPECT_NEAR(c.length, b.length, 1e-9);
    Route d = route({2.0, -7.0}, {8.0, -4.0}, 1, closed);
    EXPECT_EQ(d.length, infinity);
}

TEST(GhostRoute, KitchenDoorControlsCorridorToKitchenRoute) {
    World closed;
    Route a = route({8.0, -7.0}, {11.0, -4.0}, 2, closed);
    EXPECT_EQ(a.length, infinity);
    EXPECT_FALSE(a.direct);
    EXPECT_TRUE(a.points.empty());
    World opened;
    opened.doors.insert("ARCH_Door_Kitchen_34");
    Route b = route({8.0, -7.0}, {11.0, -4.0}, 2, opened);
    EXPECT_NEAR(b.length, 4.472136, 1e-6);
    EXPECT_FALSE(b.direct);
    ASSERT_EQ(b.points.size(), 2u);
    EXPECT_NEAR(b.points[0].x, 10.0, 1e-9);
    EXPECT_NEAR(b.points[0].z, -6.0, 1e-9);
    EXPECT_NEAR(b.points[1].x, 11.0, 1e-9);
    EXPECT_NEAR(b.points[1].z, -4.0, 1e-9);
    EXPECT_GT(b.length, distance({8.0, -7.0}, {11.0, -4.0}));
    Route c = route({8.0, -7.0}, {11.0, -4.0}, 1, opened);
    EXPECT_EQ(c.length, infinity);
}

TEST(GhostRoute, AlwaysOpenLivingKitchenPortalWorksOnlyWhereRoomsAreAllowed) {
    World w;
    Route a = route({8.0, -4.0}, {11.0, -4.0}, 2, w);
    EXPECT_NEAR(a.length, 3.650282, 1e-6);
    EXPECT_FALSE(a.direct);
    ASSERT_EQ(a.points.size(), 2u);
    EXPECT_NEAR(a.points[0].x, 9.0, 1e-9);
    EXPECT_NEAR(a.points[0].z, -3.0, 1e-9);
    EXPECT_NEAR(a.points[1].x, 11.0, 1e-9);
    EXPECT_NEAR(a.points[1].z, -4.0, 1e-9);
    Route b = route({8.0, -4.0}, {11.0, -4.0}, 1, w);
    EXPECT_EQ(b.length, infinity);
    EXPECT_TRUE(b.points.empty());
    Route c = route({8.0, -4.0}, {11.0, -4.0}, 3, w);
    EXPECT_NEAR(c.length, 3.0, 1e-9);
    EXPECT_TRUE(c.direct);
    EXPECT_EQ(c.points.size(), 1u);
}

TEST(GhostRoute, BasementMainToPassageUsesAlwaysOpenSideGate) {
    World w;
    Route a = route({10.0, -6.6}, {12.0, -7.9}, 3, w);
    EXPECT_NEAR(a.length, 11.101414, 1e-6);
    EXPECT_FALSE(a.direct);
    ASSERT_EQ(a.points.size(), 2u);
    EXPECT_NEAR(a.points[0].x, 16.5, 1e-9);
    EXPECT_NEAR(a.points[0].z, -7.0, 1e-9);
    EXPECT_NEAR(a.points[1].x, 12.0, 1e-9);
    EXPECT_NEAR(a.points[1].z, -7.9, 1e-9);
    EXPECT_NEAR(a.length, distance({10.0, -6.6}, {16.5, -7.0}) +
                               distance({16.5, -7.0}, {12.0, -7.9}), 1e-9);
    w.doors.insert("BSMT_Door_P1_MainCorridor_231");
    Route b = route({10.0, -6.6}, {12.0, -7.9}, 3, w);
    EXPECT_NEAR(b.length, 8.106904, 1e-6);
    EXPECT_FALSE(b.direct);
    ASSERT_EQ(b.points.size(), 2u);
    EXPECT_NEAR(b.points[0].x, 7.0, 1e-9);
    EXPECT_NEAR(b.points[0].z, -7.0, 1e-9);
    EXPECT_NEAR(b.points[1].x, 12.0, 1e-9);
    EXPECT_NEAR(b.points[1].z, -7.9, 1e-9);
    EXPECT_LT(b.length, a.length);
}

TEST(GhostRoute, BasementStorageNeedsStorageDoorAndUsesOpenMainGate) {
    World storage;
    storage.doors.insert("BSMT_Door_Storage_233");
    Route a = route({10.0, -6.6}, {4.0, -11.0}, 3, storage);
    EXPECT_NEAR(a.length, 21.341231, 1e-6);
    EXPECT_FALSE(a.direct);
    ASSERT_EQ(a.points.size(), 3u);
    EXPECT_NEAR(a.points[0].x, 16.5, 1e-9);
    EXPECT_NEAR(a.points[0].z, -7.0, 1e-9);
    EXPECT_NEAR(a.points[1].x, 4.0, 1e-9);
    EXPECT_NEAR(a.points[1].z, -8.8, 1e-9);
    EXPECT_NEAR(a.points[2].x, 4.0, 1e-9);
    EXPECT_NEAR(a.points[2].z, -11.0, 1e-9);
    World both = storage;
    both.doors.insert("BSMT_Door_P1_MainCorridor_231");
    Route b = route({10.0, -6.6}, {4.0, -11.0}, 3, both);
    EXPECT_NEAR(b.length, 8.725120, 1e-6);
    EXPECT_FALSE(b.direct);
    ASSERT_EQ(b.points.size(), 3u);
    EXPECT_NEAR(b.points[0].x, 7.0, 1e-9);
    EXPECT_NEAR(b.points[0].z, -7.0, 1e-9);
    EXPECT_NEAR(b.points[1].x, 4.0, 1e-9);
    EXPECT_NEAR(b.points[1].z, -8.8, 1e-9);
    EXPECT_LT(b.length, a.length);
    World sideOnly;
    sideOnly.doors.insert("BSMT_Door_P1_MainCorridor_231");
    EXPECT_EQ(route({10.0, -6.6}, {4.0, -11.0}, 3, sideOnly).length, infinity);
    World none;
    EXPECT_EQ(route({10.0, -6.6}, {4.0, -11.0}, 3, none).length, infinity);
}

TEST(GhostRoute, WorldBlockedMakesEveryRouteInfinite) {
    World w;
    w.blocked = true;
    Route a = route({2.0, -7.0}, {7.0, -7.0}, 1, w);
    EXPECT_EQ(a.length, infinity);
    EXPECT_FALSE(a.direct);
    EXPECT_TRUE(a.points.empty());
    Route b = route({8.0, -4.0}, {11.0, -4.0}, 2, w);
    EXPECT_EQ(b.length, infinity);
    EXPECT_TRUE(b.points.empty());
    World doors;
    doors.blocked = true;
    doors.doors.insert("ARCH_Door_Bedroom_35");
    Route c = route({7.0, -7.8}, {7.0, -8.2}, 2, doors);
    EXPECT_EQ(c.length, infinity);
    EXPECT_TRUE(c.points.empty());
    EXPECT_FALSE(c.direct);
    w.blocked = false;
    Route d = route({2.0, -7.0}, {7.0, -7.0}, 1, w);
    EXPECT_NEAR(d.length, 5.0, 1e-9);
    EXPECT_TRUE(d.direct);
}

TEST(GhostRoute, SameRoomFurnitureForcesDetourThroughBendNodes) {
    World w = withFurniture();
    EXPECT_FALSE(w.clear({2.0, -7.0}, {13.0, -7.0}));
    Route r = route({2.0, -7.0}, {13.0, -7.0}, 1, w);
    EXPECT_NEAR(r.length, 11.116694, 1e-6);
    EXPECT_FALSE(r.direct);
    ASSERT_EQ(r.points.size(), 2u);
    EXPECT_NEAR(r.points[0].x, 7.0, 1e-9);
    EXPECT_NEAR(r.points[0].z, -6.2, 1e-9);
    EXPECT_NEAR(r.points[1].x, 13.0, 1e-9);
    EXPECT_NEAR(r.points[1].z, -7.0, 1e-9);
    EXPECT_NEAR(r.length, distance({2.0, -7.0}, {7.0, -6.2}) +
                               distance({7.0, -6.2}, {13.0, -7.0}), 1e-9);
    EXPECT_GT(r.length, 11.0);
    EXPECT_LT(r.length, 12.0);
    Route reverse = route({13.0, -7.0}, {2.0, -7.0}, 1, w);
    EXPECT_NEAR(reverse.length, r.length, 1e-9);
    EXPECT_FALSE(reverse.direct);
}

TEST(GhostRoute, FullCorridorWallBlocksAllBasementAndGroundPaths) {
    World wall;
    wall.clearFn = [](Point a, Point b) {
        return !hitsRect(a, b, 6.9, 7.1, -8.5, -5.5);
    };
    EXPECT_FALSE(wall.clear({2.0, -7.0}, {13.0, -7.0}));
    Route a = route({2.0, -7.0}, {13.0, -7.0}, 2, wall);
    EXPECT_EQ(a.length, infinity);
    EXPECT_FALSE(a.direct);
    EXPECT_TRUE(a.points.empty());
    Route b = route({2.0, -7.0}, {13.0, -7.0}, 1, wall);
    EXPECT_EQ(b.length, infinity);
    EXPECT_TRUE(b.points.empty());
    Route c = route({2.0, -7.0}, {13.0, -7.0}, 3, wall);
    EXPECT_EQ(c.length, infinity);
    EXPECT_TRUE(c.points.empty());
    EXPECT_EQ(route({4.0, -7.0}, {13.0, -7.0}, 2, wall).length, infinity);
}

TEST(GhostRoute, BlockedGoalSegmentMakesRouteInfinite) {
    World w;
    w.clearFn = [](Point, Point b) {
        return !(std::abs(b.x - 13.0) < 1e-9 && std::abs(b.z + 7.0) < 1e-9);
    };
    EXPECT_FALSE(w.clear({12.0, -7.0}, {13.0, -7.0}));
    EXPECT_TRUE(w.clear({2.0, -7.0}, {12.0, -7.0}));
    Route r = route({2.0, -7.0}, {13.0, -7.0}, 1, w);
    EXPECT_EQ(r.length, infinity);
    EXPECT_FALSE(r.direct);
    EXPECT_TRUE(r.points.empty());
    Route other = route({2.0, -7.0}, {12.0, -7.0}, 1, w);
    EXPECT_NEAR(other.length, 10.0, 1e-9);
    EXPECT_TRUE(other.direct);
    ASSERT_EQ(other.points.size(), 1u);
    EXPECT_DOUBLE_EQ(other.points[0].x, 12.0);
    EXPECT_DOUBLE_EQ(other.points[0].z, -7.0);
}

TEST(GhostRoute, WalkConsumesBudgetOnTheFirstLegOfADetour) {
    World w = withFurniture();
    Route r = route({2.0, -7.0}, {13.0, -7.0}, 1, w);
    const double leg1 = distance({2.0, -7.0}, {7.0, -6.2});
    Point p{2.0, -7.0};
    const double used = r.walk(p, 3.0);
    EXPECT_NEAR(used, 3.0, 1e-9);
    const Point expected = towards({2.0, -7.0}, {7.0, -6.2}, 3.0);
    EXPECT_NEAR(p.x, expected.x, 1e-9);
    EXPECT_NEAR(p.z, expected.z, 1e-9);
    Point q{2.0, -7.0};
    const double used2 = r.walk(q, leg1 + 0.5);
    EXPECT_NEAR(used2, leg1 + 0.5, 1e-9);
    const Point bend = towards({2.0, -7.0}, {7.0, -6.2}, leg1);
    const Point expected2 = towards(bend, {13.0, -7.0}, 0.5);
    EXPECT_NEAR(q.x, expected2.x, 1e-9);
    EXPECT_NEAR(q.z, expected2.z, 1e-9);
}

TEST(GhostRoute, WalkReachesGoalAndClampsOvershootOnPortalRoute) {
    World w;
    Route r = route({8.0, -4.0}, {11.0, -4.0}, 2, w);
    ASSERT_NEAR(r.length, 3.650282, 1e-6);
    Point p{8.0, -4.0};
    const double first = r.walk(p, 1.0);
    EXPECT_NEAR(first, 1.0, 1e-9);
    EXPECT_NEAR(p.x, 8.707107, 1e-6);
    EXPECT_NEAR(p.z, -3.292893, 1e-6);
    const double second = r.walk(p, 10.0);
    EXPECT_NEAR(second, 2.650282, 1e-6);
    EXPECT_NEAR(p.x, 11.0, 1e-9);
    EXPECT_NEAR(p.z, -4.0, 1e-9);
    Point q{8.0, -4.0};
    const double all = r.walk(q, 100.0);
    EXPECT_NEAR(all, 3.650282, 1e-6);
    EXPECT_NEAR(q.x, 11.0, 1e-9);
    EXPECT_NEAR(q.z, -4.0, 1e-9);
}

TEST(GhostRoute, WalkOnDetourBacktracksWhenStartedBeyondFirstBend) {
    World w = withFurniture();
    Route r = route({2.0, -7.0}, {13.0, -7.0}, 1, w);
    Point p{2.0, -7.0};
    const double first = r.walk(p, 6.0);
    EXPECT_NEAR(first, 6.0, 1e-9);
    EXPECT_NEAR(p.x, 7.928190, 1e-5);
    EXPECT_NEAR(p.z, -6.323759, 1e-5);
    const double second = r.walk(p, 100.0);
    EXPECT_NEAR(second, 6.989503, 1e-5);
    EXPECT_NEAR(p.x, 13.0, 1e-9);
    EXPECT_NEAR(p.z, -7.0, 1e-9);
    EXPECT_GT(second, 6.0);
    EXPECT_LT(second, r.length);
}

TEST(GhostRoute, WalkOnUnreachableOrEmptyRouteMovesNothing) {
    Route none;
    Point p{1.0, 2.0};
    EXPECT_DOUBLE_EQ(none.walk(p, 5.0), 0.0);
    EXPECT_DOUBLE_EQ(p.x, 1.0);
    EXPECT_DOUBLE_EQ(p.z, 2.0);
    World blocked;
    blocked.blocked = true;
    Route r = route({2.0, -7.0}, {13.0, -7.0}, 1, blocked);
    ASSERT_EQ(r.length, infinity);
    Point q{2.0, -7.0};
    EXPECT_DOUBLE_EQ(r.walk(q, 10.0), 0.0);
    EXPECT_DOUBLE_EQ(q.x, 2.0);
    EXPECT_DOUBLE_EQ(q.z, -7.0);
    World open;
    Route direct = route({2.0, -7.0}, {7.5, -7.0}, 1, open);
    Point z{2.0, -7.0};
    EXPECT_DOUBLE_EQ(direct.walk(z, 0.0), 0.0);
    EXPECT_DOUBLE_EQ(z.x, 2.0);
    EXPECT_DOUBLE_EQ(z.z, -7.0);
    EXPECT_NEAR(direct.walk(z, 100.0), 5.5, 1e-9);
    EXPECT_NEAR(z.x, 7.5, 1e-9);
    EXPECT_NEAR(z.z, -7.0, 1e-9);
}
