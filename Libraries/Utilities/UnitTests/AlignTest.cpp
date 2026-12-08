#include <UtilityUnitTestCommon.h>
#include <Align.h>

namespace ara {

namespace {

e_align_attr makeAttr(int w, int h, int padX = 0, int padY = 0) {
    e_align_attr attr;
    attr.size[0]    = w;
    attr.size[1]    = h;
    attr.padding[0] = padX;
    attr.padding[1] = padY;
    return attr;
}

}  // namespace

TEST(AlignTest, FeedAppendsItems) {
    Align al;
    auto& a = al.Feed(10, 20);
    EXPECT_EQ(a.size[0], 10);
    EXPECT_EQ(a.size[1], 20);

    e_align_item item{{5, 6}, {1, 2}};
    auto& b = al.Feed(item);
    EXPECT_EQ(b.size[0], 5);
    EXPECT_EQ(b.offset[1], 2);
    EXPECT_EQ(al.size(), 2u);
}

TEST(AlignTest, EmptyReturnsZero) {
    Align al;
    EXPECT_EQ(al.Calc(Align::horizontal, Align::top, makeAttr(100, 100)), 0);
    EXPECT_EQ(al.Calc(Align::vertical, Align::left, makeAttr(100, 100)), 0);
}

TEST(AlignTest, HorizontalTopWithPaddingAndMargin) {
    Align al;
    al.Feed(10, 20);
    al.Feed(30, 40);
    al.Feed(5, 5);

    auto attr         = makeAttr(200, 100, 4, 0);
    attr.margin[0][0] = 2;  // min x
    attr.margin[0][1] = 3;  // min y
    attr.margin[1][0] = 7;  // max x

    // total = marginMinX + padding * (n-1) + marginMaxX + sum of widths
    EXPECT_EQ(al.Calc(Align::horizontal, Align::top, attr), 2 + 4 * 2 + 7 + 10 + 30 + 5);

    EXPECT_EQ(al[0].position[0], 2);
    EXPECT_EQ(al[1].position[0], 2 + 10 + 4);
    EXPECT_EQ(al[2].position[0], 2 + 10 + 4 + 30 + 4);

    for (auto& it : al) {
        EXPECT_EQ(it.position[1], 3);
    }
}

TEST(AlignTest, HorizontalVCenterAndBottom) {
    Align al;
    al.Feed(10, 20);
    al.Feed(10, 60);

    auto attr = makeAttr(100, 100);
    al.Calc(Align::horizontal, Align::vcenter, attr);
    EXPECT_EQ(al[0].position[1], 50 - 10);
    EXPECT_EQ(al[1].position[1], 50 - 30);

    al.Calc(Align::horizontal, Align::bottom, attr);
    EXPECT_EQ(al[0].position[1], 100 - 20);
    EXPECT_EQ(al[1].position[1], 100 - 60);
}

TEST(AlignTest, VerticalLeftCenterRight) {
    Align al;
    al.Feed(20, 10);
    al.Feed(40, 30);

    auto attr = makeAttr(100, 200, 0, 5);
    EXPECT_EQ(al.Calc(Align::vertical, Align::left, attr), 10 + 30 + 5);
    EXPECT_EQ(al[0].position[1], 0);
    EXPECT_EQ(al[1].position[1], 10 + 5);
    EXPECT_EQ(al[0].position[0], 0);
    EXPECT_EQ(al[1].position[0], 0);

    al.Calc(Align::vertical, Align::center, attr);
    EXPECT_EQ(al[0].position[0], 50 - 10);
    EXPECT_EQ(al[1].position[0], 50 - 20);

    al.Calc(Align::vertical, Align::right, attr);
    EXPECT_EQ(al[0].position[0], 100 - 20);
    EXPECT_EQ(al[1].position[0], 100 - 40);
}

TEST(AlignTest, OffsetsAreAdded) {
    Align al;
    e_align_item item{{10, 10}, {3, 4}};
    al.Feed(item);

    al.Calc(Align::horizontal, Align::top, makeAttr(100, 100));
    EXPECT_EQ(al[0].position[0], 3);
    EXPECT_EQ(al[0].position[1], 4);

    al.Calc(Align::vertical, Align::left, makeAttr(100, 100));
    EXPECT_EQ(al[0].position[0], 3);
    EXPECT_EQ(al[0].position[1], 4);
}

}  // namespace ara
