#include "GLBaseUnitTestCommon.h"
#include <Utils/Typo/TypoGlyphMap.h>

namespace ara::GLBaseUnitTest::TypoGlyphMapTest {

TEST_F(GLBaseTest, TypoGlyphMapTest) {
    ASSERT_NO_FATAL_FAILURE(createWindow(glm::ivec2{168, 25}));
    const auto size = winSize();

    const auto ref = loadBitmap(testData("typoGlyphTest.png"));
    ASSERT_TRUE(ref);

    ShaderCollector shCol;
    TypoGlyphMap    typo(size.x, size.y);
    typo.loadFont(testData("OpenSans-Light.ttf").string().c_str(), &shCol);

    beginFrame(size);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glm::vec4         white(1.f);
    const std::string text = "Hello World";
    typo.print(0, 25, text, 45, &white[0]);

    const auto data = readWindow();
    m_win.swap();

    // text is rendered in grey levels, so the channel order doesn't matter
    compareBitmaps(data.data(), FreeImage::GetBits(ref.get()), size.x, size.y, {.checkAlpha = false});
}

}
