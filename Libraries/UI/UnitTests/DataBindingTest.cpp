//
// Created by sven on 24-03-26.
//

#include "TestCommon.h"
#include "UIApplication.h"
#include <UIElements/DataBinding/NodeEdit.h>
#include <UIElements/DataBinding/NumberEdit.h>

using namespace std;

namespace ara::UiUnitTest::DataBindingTests {

TEST(UITest, NumberEditIntBindingTest) {
    int32_t val = 42;
    NumberEdit* numEditPtr = nullptr;

    appBody([&](const UIApplication &app) {
        const auto root = app.getMainWindow()->getRootNode();
        auto& numEdit = root->push<NumberEdit>(
            UINodePars{ .size = glm::ivec2{ 300, 30 } },
            NumberEditPars{
                .labelText = "Test Int",
                .labelWidth = 100,
                .lineHeight = 22
            }
        );
        numEdit.bind(val);
        numEditPtr = &numEdit;

        EXPECT_EQ(val, 42);

        // Change var externally
        val = 200;
    }, [&](const UIApplication &app) {
        EXPECT_EQ(val, 200);
    }, 400, 200);
}

TEST(UITest, NumberEditFloatBindingTest) {
    float val = 3.14f;
    NumberEdit* numEditPtr = nullptr;

    appBody([&](const UIApplication &app) {
        const auto root = app.getMainWindow()->getRootNode();
        auto& numEdit = root->push<NumberEdit>(
            UINodePars{ .size = glm::ivec2{ 300, 30 } },
            NumberEditPars{
                .labelText = "Test Float",
                .labelWidth = 100,
                .lineHeight = 22
            }
        );
        numEdit.bind(val);
        numEditPtr = &numEdit;

        EXPECT_NEAR(val, 3.14f, 0.001f);

        // Change var externally
        val = 15.25f;
    }, [&](const UIApplication &app) {
        EXPECT_NEAR(val, 15.25f, 0.001f);
    }, 400, 200);
}

TEST(UITest, NodeEditBasicTest) {
    TestNode<int32_t> testNode;

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode);
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_basic.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
    }, 400, 200);
}

TEST(UITest, NodeEditChangeFloatTest) {
    TestNode<int32_t> testNode;

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode);

        const auto mainWin = app.getMainWindow();
        mainWin->onMouseMove(255, 11, 0);
        mainWin->onWheel(1.f);
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_val.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
        EXPECT_EQ(testNode.m_testValue, 1);
    }, 400, 200);
}

TEST(UITest, NodeEditChangeStringTest) {
    TestNode<std::string> testNode;
    const std::string testString = "hello";

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode);

        const auto mainWin = app.getMainWindow();
        mainWin->onMouseDownLeft(255, 11, false, false, false);
        mainWin->onMouseUpLeft();
        for (const auto &ch : testString) {
            mainWin->onChar(ch);
        }
        simulateKeyPress(ARA_KEY_ENTER, app);
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_string.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
        EXPECT_EQ(testNode.m_testValue, "hello");
    }, 400, 200);
}

TEST(UITest, NodeEditChangeArrayTest) {
    TestNode<std::vector<int32_t>> testNode;
    testNode.m_testValue = { 0, 1, 2 };

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode);

        const auto mainWin = app.getMainWindow();
        mainWin->onMouseMove(158, 12, 0);
        mainWin->onWheel(1.f);

        mainWin->onMouseMove(258, 12, 0);
        mainWin->onWheel(1.f);

        mainWin->onMouseMove(351, 12, 0);
        mainWin->onWheel(1.f);

    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_array.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
        EXPECT_EQ(testNode.m_testValue[0],1);
        EXPECT_EQ(testNode.m_testValue[1],2);
        EXPECT_EQ(testNode.m_testValue[2],3);
    }, 400, 200);
}

TEST(UITest, NodeEditChangeGlmIvec3Test) {
    TestNode<glm::ivec3> testNode;
    testNode.m_testValue = glm::ivec3{ 0, 1, 2 };

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode);

        iterate(app);

        const auto mainWin = app.getMainWindow();
        mainWin->onMouseMove(158, 12, 0);
        mainWin->onWheel(1.f);

        mainWin->onMouseMove(258, 12, 0);
        mainWin->onWheel(1.f);

        mainWin->onMouseMove(351, 12, 0);
        mainWin->onWheel(1.f);

    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_array.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
        EXPECT_EQ(testNode.m_testValue[0],1);
        EXPECT_EQ(testNode.m_testValue[1],2);
        EXPECT_EQ(testNode.m_testValue[2],3);
    }, 400, 200);
}

TEST(UITest, NodeEditChangeGlmVec3Test) {
    TestNode<glm::vec3> testNode;
    testNode.m_testValue = glm::vec3{ 0.f, 1.f, 2.f };

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode);

        iterate(app);

        const auto mainWin = app.getMainWindow();
        mainWin->onMouseMove(158, 12, 0);
        mainWin->onWheel(1.f);

        mainWin->onMouseMove(258, 12, 0);
        mainWin->onWheel(1.f);

        mainWin->onMouseMove(351, 12, 0);
        mainWin->onWheel(1.f);

    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_vec3.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
        EXPECT_EQ(testNode.m_testValue[0],0.1f);
        EXPECT_EQ(testNode.m_testValue[1],1.1f);
        EXPECT_EQ(testNode.m_testValue[2],2.1f);
    }, 400, 200);
}

TEST(UITest, NodeEditVectorStringVertAlignTest) {
    TestNode<std::vector<std::string>> testNode;
    testNode.m_testValue = { "text1", "text2" };

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode, arrange::vertical);
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_vertAlign.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
    }, 400, 200);
}

TEST(UITest, NodeEditMultiVar) {
    TestNode2<int32_t> testNode2;

    appBody([&](const UIApplication &app) {
        addNodeEdit(app, testNode2);
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_multi.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
    }, 400, 200);
}

TEST(UITest, NodeEditMixedAlignTest) {
    TestNode2<std::vector<std::string>> testNode;
    testNode.m_testVal = { "text1", "text2" };
    testNode.m_testVal2 = { "text3", "text4", "text5", "text6" };

    appBody([&](const UIApplication &app) {
        addNodeEdit(
            app,
            testNode,
            arrange::vertical,
          unordered_map<string, VariableEditOption<>>{
            { "testVal", { arrange::horizontal } },
            {"testVal2", { arrange::vertical } } }
        );
    }, [&](const UIApplication &app) {
        compareFrameBufferToImage(filesystem::current_path() / "data_binding_change_mixedAlign.png",
                                  app.getWinBase()->getWidth(), app.getWinBase()->getHeight(), 3);
    }, 400, 200);
}

/// the edits of a node are deleted when another node is shown, the first one must not call them anymore
TEST(UITest, NodeEditSwitchNodes) {
    TestNode<int32_t> first, second;
    const auto numCbs = [](Node& n) { return n.changeCb()[Node::cbType::postChange].size(); };

    appBody([&](const UIApplication &app) {
        const auto numInitial = numCbs(first);
        auto& ne = addNodeEdit(app, first);
        const auto numShown = numCbs(first);
        EXPECT_GT(numShown, numInitial);

        for (int i = 0; i < 3; ++i) {
            ne.setNode(second);
            iterate(app);
            EXPECT_EQ(numCbs(first), numInitial);
            ne.setNode(first);
            iterate(app);
            EXPECT_EQ(numCbs(first), numShown);
        }

        app.getMainWindow()->onMouseMove(255, 11, 0);
        app.getMainWindow()->onWheel(1.f);
        iterate(app);
        EXPECT_EQ(first.m_testValue, 1);

        ne.reset();
        EXPECT_EQ(numCbs(first), numInitial);
    }, [&](const UIApplication &) {}, 400, 200);
}

TEST(UITest, NodeEditOutlivesTheNode) {
    appBody([&](const UIApplication &app) {
        auto node = make_unique<TestNode<int32_t>>();
        auto& ne = addNodeEdit(app, *node);
        node.reset();
        ne.reset();
        EXPECT_TRUE(ne.getVariableEdits().empty());
    }, [&](const UIApplication &) {}, 400, 200);
}

}
