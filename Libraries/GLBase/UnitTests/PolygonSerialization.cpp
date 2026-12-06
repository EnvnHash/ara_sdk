#include "PolygonTestCommon.h"

using namespace pugi;

namespace ara::GLBaseUnitTest::PolygonSerialization {

static int32_t countNodes(const xml_node& node) {
    if (std::string(node.name()).empty()) {
        return 0;
    }
    int32_t count = 1;
    for (const auto& child : node.children()) {
        count += countNodes(child);
    }
    return count;
}

static void saveToXml(Polygon& poly, const std::string& file) {
    xml_document doc;
    auto root = doc.append_child("Polygon");
    poly.serializeToXml(root);
    doc.save_file(file.c_str());
}

TEST_F(GLBaseTest, PolygonSerialization) {
    const std::string file = "PolygonSerialization.xml";
    ShaderCollector shCol;
    saveToXml(*makeTexturedRect(shCol), file);

    // load, check and export again repeatedly, the result must stay stable
    for (int i = 0; i < 10; i++) {
        xml_document doc;
        ASSERT_TRUE(doc.load_file(file.c_str()));

        const auto root = doc.child("Polygon");
        ASSERT_EQ(root.select_nodes("Shape").size(), 1);
        ASSERT_EQ(root.child("Shape").select_nodes("CtrlPoint").size(), 4);
        ASSERT_EQ(countNodes(root), 38);

        Polygon parsed(&shCol);
        parsed.parseFromXml(root);
        saveToXml(parsed, file);
    }
}

}
