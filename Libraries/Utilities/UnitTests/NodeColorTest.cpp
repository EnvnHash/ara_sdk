#include <UtilityUnitTestCommon.h>
#include <DataModel/NodeColor.h>

using json = nlohmann::json;

namespace ara {

TEST(NodeColorTest, TypeName) {
    node::Color c;
    EXPECT_EQ(c.typeName(), "Color");
}

TEST(NodeColorTest, SerializeDefaults) {
    node::Color c;
    json j;
    c.serializeClassValues(j);

    ASSERT_TRUE(j.contains("color"));
    ASSERT_TRUE(j.contains("format"));
    EXPECT_EQ(j["color"], json::array({0.f, 0.f, 0.f, 0.f}));
    EXPECT_EQ(j["format"], "");
    EXPECT_EQ(j["typeName"], "Color");
}

TEST(NodeColorTest, DeserializeAndRoundTrip) {
    node::Color c;
    c.deserialize(std::string(R"({"color":[255,128,0,255],"format":"rgba","name":"orange","typeName":"Color","uuid":"1"})"));

    EXPECT_EQ(c.name(), "orange");

    json j;
    c.serializeClassValues(j);
    EXPECT_EQ(j["color"], json::array({255.f, 128.f, 0.f, 255.f}));
    EXPECT_EQ(j["format"], "rgba");

    node::Color c2;
    c2.deserialize(j.dump());
    json j2;
    c2.serializeClassValues(j2);
    EXPECT_EQ(j, j2);
}

TEST(NodeColorTest, DeserializeCallsPostChange) {
    node::Color c;
    int         calls = 0;
    c.setOnChangeCb(Node::cbType::postChange, &calls, [&](Node*, const std::string&) { ++calls; });

    for (const auto fmt : {"rgb", "rgbf", "rgba", "rgbaf", "hsl", "hsla"}) {
        json j = {{"color", {120.f, 50.f, 50.f, 1.f}}, {"format", fmt}};
        EXPECT_NO_THROW(c.deserialize(j.dump()));
    }

    EXPECT_EQ(calls, 6);
}

TEST(NodeColorTest, MemberVariablesAreRegistered) {
    node::Color c;
    json j;
    c.serializeClassValues(j);  // registers the member variables

    auto& mv = c.getMemberVariables();
    ASSERT_TRUE(mv.contains("color"));
    ASSERT_TRUE(mv.contains("format"));

    std::any v = std::string("hsl");
    mv.at("format").set(v, 0);
    EXPECT_EQ(std::any_cast<std::string>(mv.at("format").get()), "hsl");

    // std::array is not index assignable, the whole value has to be set
    std::any f = std::array<float, 4>{1.f, 2.f, 42.f, 4.f};
    mv.at("color").set(f, 0);
    auto col = std::any_cast<std::array<float, 4>>(mv.at("color").get());
    EXPECT_FLOAT_EQ(col[2], 42.f);
}

namespace {

void expectVec4(const glm::vec4& v, const glm::vec4& expected) {
    for (int i = 0; i < 4; ++i) {
        EXPECT_NEAR(v[i], expected[i], 1e-5f) << "component " << i;
    }
}

}  // namespace

TEST(NodeColorTest, AccessorsReturnStoredValues) {
    node::Color c;
    c.setFormat(node::Color::format::rgba);
    c.setColor(1.f, 2.f, 3.f, 4.f);
    EXPECT_EQ(c.getFormat(), "rgba");
    EXPECT_EQ(c.getRawColor(), (std::array<float, 4>{1.f, 2.f, 3.f, 4.f}));
}

TEST(NodeColorTest, ConvertRgb) {
    node::Color c;
    c.setFormat(node::Color::format::rgb);
    c.setColor(255.f, 51.f, 0.f);
    expectVec4(c.getColorVec4(), {1.f, 0.2f, 0.f, 1.f});
}

TEST(NodeColorTest, ConvertRgba) {
    node::Color c;
    c.setFormat(node::Color::format::rgba);
    c.setColor(0.f, 255.f, 0.f, 51.f);
    expectVec4(c.getColorVec4(), {0.f, 1.f, 0.f, 0.2f});
}

TEST(NodeColorTest, ConvertRgbfAndRgbaf) {
    node::Color c;
    c.setFormat(node::Color::format::rgbf);
    c.setColor(0.1f, 0.2f, 0.3f);
    expectVec4(c.getColorVec4(), {0.1f, 0.2f, 0.3f, 1.f});

    c.setFormat(node::Color::format::rgbaf);
    c.setColor(0.1f, 0.2f, 0.3f, 0.4f);
    expectVec4(c.getColorVec4(), {0.1f, 0.2f, 0.3f, 0.4f});
}

TEST(NodeColorTest, ConvertHslAndHsla) {
    node::Color c;
    c.setFormat(node::Color::format::hsl);
    c.setColor(240.f, 100.f, 50.f);  // s and l in percent
    expectVec4(c.getColorVec4(), {0.f, 0.f, 1.f, 1.f});

    c.setFormat(node::Color::format::hsla);
    c.setColor(480.f, 100.f, 50.f, 0.5f);  // hue wraps around 360
    expectVec4(c.getColorVec4(), {0.f, 1.f, 0.f, 0.5f});
}

TEST(NodeColorTest, GetColor4fvMatchesVec4) {
    node::Color c;
    c.setFormat(node::Color::format::rgb);
    c.setColor(255.f, 0.f, 255.f);
    const float* p = c.getColor4fv();
    expectVec4(glm::make_vec4(p), c.getColorVec4());
}

TEST(NodeColorTest, ConvertsOnDeserialize) {
    node::Color c;
    c.deserialize(std::string(R"({"color":[255,0,0,255],"format":"rgba"})"));
    expectVec4(c.getColorVec4(), {1.f, 0.f, 0.f, 1.f});
}

}  // namespace ara
