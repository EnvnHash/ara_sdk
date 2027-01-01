//
// Created by sven on 11/15/20.
//

#include "TestCommon.h"

#include "UIApplication.h"
#include <UIElements/Button/Button.h>
#include <UIElements/Button/ImageButton.h>

using namespace std;
using namespace glm;

namespace ara::UiUnitTest::ButtonTests{

Button& setupAndDrawButton(const UIApplication& app, Property<bool>* prop=nullptr) {
    auto& but = setupTestButton(app, prop);
    iterate(app);
    return but;
}

TEST(UITest, BasicButtonTest) {
    appBody([&](const UIApplication& app){
        setupTestButton(app);
    }, [&](const UIApplication& app){
        compareFrameBufferToImage(filesystem::current_path() / "butt_test.png",
                                  app.getWinBase()->getWidth(),
                                  app.getWinBase()->getHeight(),
                                  1);
    }, 800, 400);
}

TEST(UITest, ButtonClickTest) {
    bool flag = false;
    appBody([&](const UIApplication& app){
        setupTestButton(app).setClickedCb([&]{
            flag = true;
        });

        iterate(app);
        simulateMouseClick(app, 100, 50);
    }, [&](const UIApplication& app){
        ASSERT_TRUE(flag);
        compareFrameBufferToImage(filesystem::current_path() / "butt_test.png",
                                  app.getWinBase()->getWidth(),
                                  app.getWinBase()->getHeight(), 1);
    }, 800, 400);
}

TEST(UITest, ButtonPropertyTest) {
    Property prop = false;
    appBody([&](const UIApplication& app){
        setupAndDrawButton(app, &prop);
        prop = true;
    }, [&](const UIApplication& app){
        compareFrameBufferToImage(filesystem::current_path() / "butt_test_selected.png",
                                  app.getWinBase()->getWidth(),
                                  app.getWinBase()->getHeight(), 1);
        ASSERT_TRUE(prop());
    }, 800, 400);
}

TEST(UITest, ButtonPropertySelectDeselectTest) {
    Property prop = false;
    appBody([&](const UIApplication& app){
        setupAndDrawButton(app, &prop);
        iterate(app);
        simulateMouseClick(app, 100, 50);
        iterate(app);
        simulateMouseClick(app, 100, 50);
    }, [&](const UIApplication& app){
        compareFrameBufferToImage(filesystem::current_path() / "butt_test.png",
                                  app.getWinBase()->getWidth(),
                                  app.getWinBase()->getHeight(), 1);
        ASSERT_FALSE(prop());
    }, 800, 400);
}

TEST(UITest, ButtonSelectDeselectTest) {
    appBody([&](const UIApplication& app){
        setupAndDrawButton(app);
        iterate(app);
        simulateMouseClick(app, 100, 50);
        iterate(app);
        simulateMouseClick(app, 100, 50);
    }, [&](const UIApplication& app){
        compareFrameBufferToImage(filesystem::current_path() / "butt_test.png",
                                  app.getWinBase()->getWidth(),
                                  app.getWinBase()->getHeight(), 1);
    }, 800, 400);
}

TEST(UITest, ButtonPropertyOnChangedTest) {
    Property prop = false;
    appBody([&](const UIApplication& app){
        setupAndDrawButton(app, &prop);
        app.getMainWindow()->onMouseDownLeft(100, 50, false, false, false);
        app.getMainWindow()->onMouseUpLeft();
        iterate(app);
    }, [&](const UIApplication& app){
        compareFrameBufferToImage(filesystem::current_path() / "butt_test_selected.png",
                                  app.getWinBase()->getWidth(),
                                  app.getWinBase()->getHeight(), 1);
        ASSERT_TRUE(prop());
    }, 800, 400);
}

/// the background of the selected state is created hidden and gets visible by the click. The mouse may move again before
/// the next frame is drawn, which is when this image is initialized
TEST(UITest, ImageButtonMouseMoveDirectlyAfterToggle) {
    appBody([&](const UIApplication& app) {
        auto& button = app.getMainWindow()->getRootNode()->push<ImageButton>();
        button.setSize(100, 100);
        button.setIsToggle(true);
        iterate(app);

        const auto win = app.getMainWindow();
        for (const auto selected : { true, false }) {
            win->onMouseMove(50.f, 50.f, 0);
            win->onMouseDownLeft(50.f, 50.f, false, false, false);
            win->onMouseUpLeft();
            EXPECT_EQ(button.isSelected(), selected);
            win->onMouseMove(51.f, 50.f, 0);
            win->onMouseMove(250.f, 250.f, 0);
            iterate(app);
        }
    }, [&](const UIApplication&) {}, 300, 300);
}

}