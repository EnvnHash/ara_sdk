#include "PolygonTestCommon.h"
#include <hps/hps.h>

namespace ara::GLBaseUnitTest::PolygonSerializationHps {

TEST_F(GLBaseTest, PolygonSerializationHps) {
    const std::string file = "data.log";
    ShaderCollector shCol;
    const auto poly = makeTexturedRect(shCol);

    {
        std::ofstream out(file, std::ofstream::binary);
        hps::to_stream(*poly, out);
    }

    Polygon parsed(&shCol);
    {
        std::ifstream in(file, std::ifstream::binary);
        hps::from_stream(in, parsed);
    }

    ASSERT_EQ(poly->getPoints(0)->size(), parsed.getPoints(0)->size());
    for (int i = 0; i < static_cast<int>(poly->getPoints(0)->size()); i++) {
        EXPECT_EQ(poly->getPoint(0, i)->position, parsed.getPoint(0, i)->position);
        EXPECT_EQ(poly->getPoint(0, i)->refTexCoord, parsed.getPoint(0, i)->refTexCoord);
    }
}

}
