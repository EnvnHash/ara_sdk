#include <UtilityUnitTestCommon.h>
#include <DataModel/NodeImage.h>

using json = nlohmann::json;

namespace ara {

TEST(NodeImageTest, Defaults) {
    node::Image img;
    EXPECT_EQ(img.typeName(), "Image");
    EXPECT_TRUE(img.imgPath().empty());
    EXPECT_EQ(img.getMipMap(), 1);
}

TEST(NodeImageTest, SetImgPathCallsPostChangeOnlyOnChange) {
    node::Image img;
    std::vector<std::string> changed;
    img.setOnChangeCb(Node::cbType::postChange, &changed, [&](Node*, const std::string& name) {
        changed.emplace_back(name);
    });

    img.setImgPath("a.png");
    EXPECT_EQ(img.imgPath(), "a.png");
    ASSERT_EQ(changed.size(), 1u);
    EXPECT_EQ(changed[0], "imgPath");

    img.setImgPath("a.png");  // unchanged -> no callback
    EXPECT_EQ(changed.size(), 1u);

    img.setImgPath("b.png", false);  // callbacks suppressed
    EXPECT_EQ(img.imgPath(), "b.png");
    EXPECT_EQ(changed.size(), 1u);
}

TEST(NodeImageTest, SerializeRoundTrip) {
    node::Image img;
    img.setImgPath("textures/foo.png", false);

    json j;
    img.serializeClassValues(j);
    EXPECT_EQ(j["imgPath"], "textures/foo.png");
    EXPECT_EQ(j["mipMaps"], 1);

    j["mipMaps"] = 4;
    node::Image img2;
    img2.deserialize(j.dump());
    EXPECT_EQ(img2.imgPath(), "textures/foo.png");
    EXPECT_EQ(img2.getMipMap(), 4);
}

TEST(NodeImageTest, LoadCallsPostChangeCallbacks) {
    node::Image img;
    int calls = 0;
    img.setOnChangeCb(Node::cbType::postChange, &calls, [&](Node*, const std::string&) { ++calls; });
    img.load(false);
    EXPECT_EQ(calls, 1);
}

TEST(NodeImageTest, SetWatchWithoutPathDoesNothing) {
    node::Image img;
    EXPECT_NO_THROW(img.setWatch(false));
}

}  // namespace ara
