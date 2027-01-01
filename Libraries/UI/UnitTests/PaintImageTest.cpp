#include "TestCommon.h"
#include "UIApplication.h"
#include "UIElements/PaintImage.h"
#include <ImageIO/FreeImageHandler.h>
#include <RwBinFile.h>

using namespace std;

namespace ara::UiUnitTest::PaintImageTests {
class TestablePaintImage : public PaintImage {
public:
    struct MaskData {
        int width{};
        int height{};
        vector<uint8_t> pixels;
    };

    MaskData getMaskData() const {
        if (!m_maskTex) {
            return {};
        }

        MaskData mask {
            .width = static_cast<int>(m_maskTex->getWidth()),
            .height = static_cast<int>(m_maskTex->getHeight())
        };
        mask.pixels.resize(static_cast<size_t>(mask.width) * mask.height);

        GLint previousTexture = 0;
        GLint previousPackAlignment = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetIntegerv(GL_PACK_ALIGNMENT, &previousPackAlignment);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glBindTexture(GL_TEXTURE_2D, m_maskTex->getId());
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_BYTE, mask.pixels.data());
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
        glPixelStorei(GL_PACK_ALIGNMENT, previousPackAlignment);

        return mask;
    }
};

static PaintImage& addImageBase(const UIApplication &app) {
    auto& img = app.getMainWindow()->getRootNode()->push<PaintImage>();
    img.setSize(200, 200);
    img.setAlign(align::center, valign::center);
    img.setBackgroundColor(0.f, 0.f, 0.f, 1.f);
    return img;
}

// PaintImage writes its state back to the source image file. To keep the test data untouched, tests paint on a
// temporary copy of the image, which is removed again when the test finishes
struct TempImageCopy {
    filesystem::path path;

    TempImageCopy() = default;
    explicit TempImageCopy(const filesystem::path& src) { create(src); }
    TempImageCopy(const TempImageCopy&) = delete;
    TempImageCopy& operator=(const TempImageCopy&) = delete;

    void create(const filesystem::path& src) {
        path = filesystem::temp_directory_path() / ("ara_paintimage_test_" + src.filename().string());
        filesystem::copy_file(src, path, filesystem::copy_options::overwrite_existing);
    }

    ~TempImageCopy() {
        if (!path.empty()) {
            error_code ec;
            filesystem::remove(path, ec);
        }
    }
};

static PaintImage& addImage(const UIApplication &app, const TempImageCopy& imgFile) {
    auto& img = addImageBase(app);
    img.setImg(imgFile.path.string(), 1);
    return img;
}

static PaintImage::Brush getStdBrush() {
    return PaintImage::Brush {
        .size = 25.f,
        .hardness = 0.2f,
        .color = glm::vec4(1.f, 1.f, 1.f, 1.f),
        .opacity = 1.0f
    };
}

static PaintImage& addImage(const UIApplication &app, const TempImageCopy& imgFile, const PaintImage::Brush& brush) {
    auto& img = addImage(app, imgFile);
    img.setBrush(brush);
    return img;
}

static PaintImage::Brush getHardBrush() {
    auto brush = getStdBrush();
    brush.hardness = 1.0f;
    return brush;
}

/// paints with the brush on a copy of srcImg, clicking at each position (preceded by one iteration), and compares
/// the framebuffer to refImg
static void brushTest(const char* srcImg, const PaintImage::Brush& brush, std::initializer_list<glm::ivec2> clicks,
                      const char* refImg) {
    const TempImageCopy imgFile(filesystem::current_path() / srcImg);
    appBody([&](const UIApplication &app) {
        addImage(app, imgFile, brush);
        for (const auto& pos : clicks) {
            iterate(app);
            simulateMouseClick(app, pos.x, pos.y);
        }
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / refImg,
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
    }, 300, 300);
}

TEST(UITest, PaintImageBasic) {
    brushTest("black.png", getStdBrush(), {{150, 150}}, "brush_basic.png");
}

TEST(UITest, PaintImageHard1) {
    brushTest("black.png", getHardBrush(), {{150, 150}}, "brush_hardness_1.png");
}

TEST(UITest, PaintImagePos) {
    brushTest("black.png", getHardBrush(), {{50, 50}}, "brush_hardness_pos.png");
}

TEST(UITest, PaintImagePos2) {
    brushTest("black.png", getHardBrush(), {{249, 249}}, "brush_hardness_pos2.png");
}

TEST(UITest, PaintImagePAddTest) {
    brushTest("black.png", getStdBrush(), {{100, 100}, {200, 200}}, "brush_hardness_add.png");
}

TEST(UITest, PaintImageSubtrTest) {
    const TempImageCopy imgFile(filesystem::current_path() / "white.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImage(app, imgFile, getStdBrush());
        img.setMode(PaintImage::mode::subtract);

        iterate(app);
        simulateMouseClick(app, 150, 150);
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "brush_hardness_subtr.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
    }, 300, 300);
}

TEST(UITest, PaintImageSubImageTest) {
    const TempImageCopy imgFile(filesystem::current_path() / "1024x1024_black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImageBase(app);
        // Load a sample Texture of 1024x1024
        img.setImg(imgFile.path.string(), 1);
        img.setSectionPos({50, 50});
        img.setSectionSize({200, 200});

        const auto brush = getStdBrush();
        img.setBrush(brush);
        iterate(app);

        for (auto& it : { glm::ivec2{150,150}, glm::ivec2{50,50}, glm::ivec2{249,249}}) {
            simulateMouseClick(app, it.x, it.y);
            iterate(app);
        }

        img.saveToFile(filesystem::current_path() / "PaintImageSubImageTest.png");
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "brush_subimage.png",
                          app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
        GLBaseUnitTest::compareTwoFiles(filesystem::current_path() / "PaintImageSubImageTest_ref.png",
            filesystem::current_path() / "PaintImageSubImageTest.png", 3);
    }, 300, 300);
}

/// section with less pixels than the shown size, must be paintable up to its right bottom corner
TEST(UITest, PaintImageSectionSmallerThanNode) {
    const TempImageCopy imgFile(filesystem::current_path() / "1024x1024_black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImageBase(app);
        img.setImg(imgFile.path.string(), 1);
        img.setSectionPos({50, 50});
        img.setSectionSize({100, 100});
        img.setBrush(getStdBrush());
        iterate(app);
        simulateMouseClick(app, 220, 220);
        iterate(app);
    }, [&](const UIApplication &app) {
        EXPECT_GT(getPixels(220, 79, 1, 1)[0], 200);
        EXPECT_EQ(getPixels(80, 220, 1, 1)[0], 0);
    }, 300, 300);
}

TEST(UITest, PaintImageUndoRedoSequence) {
    const TempImageCopy imgFile(filesystem::current_path() / "black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImage(app, imgFile, getHardBrush());
        iterate(app);

        // Sequence: paint, paint, undo, undo, clear, paint, paint, undo, undo, undo
        // Initial state has 1 backup copy (initial state)
        EXPECT_EQ(img.getBackupCopies().size(), 1);

        // Undoing at initial state should be safely ignored
        img.undo();
        EXPECT_EQ(img.getBackupCopies().size(), 1);

        // paint 1: at (100, 100)
        simulateMouseClick(app, 100, 100);
        iterate(app);
        EXPECT_EQ(img.getBackupCopies().size(), 2);

        // paint 2: at (200, 200)
        simulateMouseClick(app, 200, 200);
        iterate(app);
        EXPECT_EQ(img.getBackupCopies().size(), 3);

        // undo 1
        img.undo();
        iterate(app);

        // undo 2
        img.undo();
        iterate(app);

        // extra undo at boundary
        img.undo();
        iterate(app);

        // clear
        img.clear();
        iterate(app);
        // S1 and S2 should have been erased, S_clear added: [S0, S_clear]
        EXPECT_EQ(img.getBackupCopies().size(), 2);

        // paint 1 (after clear): at (100, 100)
        simulateMouseClick(app, 100, 100);
        iterate(app);
        EXPECT_EQ(img.getBackupCopies().size(), 3);

        // paint 2 (after clear): at (200, 200)
        simulateMouseClick(app, 200, 200);
        iterate(app);
        EXPECT_EQ(img.getBackupCopies().size(), 4);

        // undo 1: undoes paint 2
        img.undo();
        iterate(app);

        // undo 2: undoes paint 1
        img.undo();
        iterate(app);

        // undo 3: undoes clear (restores S0)
        img.undo();
        iterate(app);

        // extra undo should be safe
        img.undo();
        iterate(app);
    }, [&](const UIApplication &app) {
        // Since all operations are undone back to initial state, image at (100, 100) and (200, 200) should be black
        const auto pixels1 = getPixels(100, 100, 1, 1);
        EXPECT_EQ(pixels1[0], 0);
        EXPECT_EQ(pixels1[1], 0);
        EXPECT_EQ(pixels1[2], 0);

        const auto pixels2 = getPixels(200, 200, 1, 1);
        EXPECT_EQ(pixels2[0], 0);
        EXPECT_EQ(pixels2[1], 0);
        EXPECT_EQ(pixels2[2], 0);
    }, 300, 300);
}

TEST(UITest, PaintImageRedoAndHistoryBranch) {
    const TempImageCopy imgFile(filesystem::current_path() / "black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImage(app, imgFile, getHardBrush());
        iterate(app);

        // Initial state: redo should do nothing
        img.redo();
        EXPECT_EQ(img.getBackupCopies().size(), 1);

        // Paint at (150, 150)
        simulateMouseClick(app, 150, 150);
        iterate(app);
        EXPECT_EQ(img.getBackupCopies().size(), 2);

        // Undo
        img.undo();
        iterate(app);

        // Redo
        img.redo();
        iterate(app);

        // Redo again beyond end should do nothing
        img.redo();
        iterate(app);
    }, [&](const UIApplication &app) {
        // Redone state should have white pixel at center
        const auto pixels = getPixels(150, 150, 1, 1);
        EXPECT_EQ(pixels[0], 255);
        EXPECT_EQ(pixels[1], 255);
        EXPECT_EQ(pixels[2], 255);
    }, 300, 300);
}

/// the image file always contains what is shown: after a single click, undo and redo. A locked image is never saved
TEST(UITest, PaintImageFileFollowsClickAndUndo) {
    const TempImageCopy imgFile(filesystem::current_path() / "black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImage(app, imgFile, getHardBrush());
        iterate(app);
        const auto isPainted = [&] {
            img.waitForPendingSave();
            vector<uint8_t> buf;
            ReadBinFile(buf, imgFile.path);
            FreeImage::Handle hnd;
            FreeImage::Load(buf, hnd);
            const auto dib = FreeImage::ConvertTo32Bits(hnd.bitmap);
            const auto val = FreeImage_GetScanLine(dib, hnd.height / 2)[hnd.width / 2 * 4];
            FreeImage::Unload(dib);
            FreeImage::Unload(hnd.bitmap);
            return val > 0;
        };

        img.lock(true);
        simulateMouseClick(app, 150, 150);
        EXPECT_EQ(img.getBackupCopies().size(), 1);
        img.lock(false);

        EXPECT_FALSE(isPainted());
        simulateMouseClick(app, 150, 150);
        EXPECT_EQ(img.getBackupCopies().size(), 2);
        EXPECT_TRUE(isPainted());
        img.undo();
        EXPECT_FALSE(isPainted());
        img.redo();
        EXPECT_TRUE(isPainted());
    }, [&](const UIApplication &) {}, 300, 300);
}

/// one undo snapshot per stroke, written when the mouse button is released and never while painting
TEST(UITest, PaintImageSavesOnlyWhenTheStrokeEnds) {
    const TempImageCopy imgFile(filesystem::current_path() / "black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImage(app, imgFile, getHardBrush());     // covers 50 - 250
        auto& other = app.getMainWindow()->getRootNode()->push<Div>();
        other.setSize(40, 40);
        other.setBackgroundColor(1.f, 0.f, 0.f, 1.f);
        iterate(app);
        const auto win = app.getMainWindow();
        const auto move = [&](const float x, const float y) {
            win->onMouseMove(x, y, 0);
            iterate(app);
        };
        const auto fileTime = [&] {
            img.waitForPendingSave();
            return filesystem::last_write_time(imgFile.path);
        };

        move(100.f, 150.f);
        const auto before = fileTime();
        win->onMouseDownLeft(100.f, 150.f, false, false, false);
        for (float x = 100.f; x <= 200.f; x += 10.f) {
            move(x, 150.f);
            EXPECT_EQ(img.getBackupCopies().size(), 1);
            EXPECT_EQ(fileTime(), before);
        }
        win->onMouseUpLeft();
        EXPECT_EQ(img.getBackupCopies().size(), 2);
        EXPECT_NE(fileTime(), before);

        // dragging something else and releasing it above the image
        move(10.f, 10.f);
        win->onMouseDownLeft(10.f, 10.f, false, false, false);
        move(50.f, 50.f);
        move(150.f, 150.f);
        win->onMouseUpLeft();
        EXPECT_EQ(img.getBackupCopies().size(), 2);

        // the stroke ends outside the image
        move(100.f, 100.f);
        win->onMouseDownLeft(100.f, 100.f, false, false, false);
        move(70.f, 100.f);
        move(20.f, 100.f);
        EXPECT_EQ(img.getBackupCopies().size(), 2);
        win->onMouseUpLeft();
        EXPECT_EQ(img.getBackupCopies().size(), 3);
        win->onMouseUpLeft();
        EXPECT_EQ(img.getBackupCopies().size(), 3);
    }, [&](const UIApplication &) {}, 300, 300);
}

/// quick clicks are stored as single undo steps, but the image file, which may be watched, is only written once afterwards
TEST(UITest, PaintImageWritesTheFileOnceAfterSeveralClicks) {
    const TempImageCopy imgFile(filesystem::current_path() / "black.png");
    PaintImage* node{};
    appBody([&](const UIApplication &app) {
        node = &addImage(app, imgFile, getHardBrush());     // covers 50 - 250
    }, [&](const UIApplication &app) {
        auto& img = *node;
        img.waitForPendingSave();
        const auto before = filesystem::last_write_time(imgFile.path);
        const auto isPainted = [&](const float x) { return getPixels(static_cast<int>(x), 150, 1, 1)[0] > 0; };
        constexpr array xPos{ 80.f, 110.f, 140.f, 170.f, 200.f, 230.f };
        for (const auto x : xPos) {
            simulateMouseClick(app, x, 150);
            EXPECT_EQ(filesystem::last_write_time(imgFile.path), before);
        }
        EXPECT_EQ(img.getBackupCopies().size(), 1 + xPos.size());

        // it is written without any further action
        auto after = before;
        for (int i = 0; i < 500 && after == before; ++i) {
            this_thread::sleep_for(10ms);
            after = filesystem::last_write_time(imgFile.path);
        }
        EXPECT_NE(after, before);
        img.waitForPendingSave();
        EXPECT_EQ(filesystem::last_write_time(imgFile.path), after);

        // each click is an own step, also if the undo copies aren't written yet
        const auto draw = [&] {
            for (int i = 0; i < 3; ++i) {
                iterate(app);
            }
        };
        simulateMouseClick(app, 150, 80);
        img.undo();
        for (size_t i = xPos.size(); i > 0; --i) {
            draw();
            EXPECT_TRUE(isPainted(xPos[i - 1]));
            img.undo();
            draw();
            EXPECT_FALSE(isPainted(xPos[i - 1]));
        }
    }, 300, 300);
}

/// a change which isn't written yet must not get lost when the image is deleted, e.g. by closing the application
TEST(UITest, PaintImageIsSavedWhenDeleted) {
    const TempImageCopy imgFile(filesystem::current_path() / "black.png");
    appBody([&](const UIApplication &app) {
        auto& img = addImage(app, imgFile, getHardBrush());
        iterate(app);
        img.waitForPendingSave();
        const auto before = filesystem::last_write_time(imgFile.path);
        simulateMouseClick(app, 150, 150);
        EXPECT_EQ(filesystem::last_write_time(imgFile.path), before);
        app.getMainWindow()->getRootNode()->remove(&img);
        EXPECT_NE(filesystem::last_write_time(imgFile.path), before);
    }, [&](const UIApplication &) {}, 300, 300);
}

TEST(UITest, PaintImageDoesNotPaintOutsideMask) {
    const TempImageCopy imgFile(filesystem::current_path() / "white.png");
    appBody([&](const UIApplication &app) {
        auto brush = getStdBrush();
        brush.color = glm::vec4(1.f);
        auto& img = addImage(app, imgFile, brush);
        img.setMode(PaintImage::mode::subtract);
        img.setMasking(true);

        iterate(app);
        simulateMouseClick(app, 150, 150);
    }, [&](const UIApplication &app) {
        const auto center = getPixels(150, 150, 1, 1);
        EXPECT_EQ(center[0], 255);
        EXPECT_EQ(center[1], 255);
        EXPECT_EQ(center[2], 255);
    }, 300, 300);
}

TEST(UITest, PaintImageColorSelectFillsConnectedRegion) {
    TestablePaintImage::MaskData mask;
    TempImageCopy imgFile;

    appBody([&](const UIApplication &app) {
        imgFile.create(AssetLoader::getAssetPath() / "test" / "test-tex.png");

        auto& img = app.getMainWindow()->getRootNode()->push<TestablePaintImage>();
        img.setSize(710, 400);
        img.setAlign(align::center, valign::center);
        img.setBackgroundColor(0.f, 0.f, 0.f, 1.f);
        img.setImg(imgFile.path.string(), 1);
        iterate(app);

        auto color = glm::vec4(1.f, 0.f, 0.f, 1.f);
        img.colorSelect({27.f, 104.f}, color, 0.8f);
        mask = img.getMaskData();
    }, [&](const UIApplication &) {
        ASSERT_EQ(mask.width, 1100);
        ASSERT_EQ(mask.height, 619);

        const auto pixel = [&](const int x, const int yFromTop) {
            return mask.pixels[static_cast<size_t>(mask.height - 1 - yFromTop) * mask.width + x];
        };
        EXPECT_EQ(pixel(10, 150), 255);
        EXPECT_EQ(pixel(100, 150), 0);
        EXPECT_EQ(pixel(10, 250), 0);
    }, 800, 500);
}

} // namespace ara::UiUnitTest::PaintImageTests
