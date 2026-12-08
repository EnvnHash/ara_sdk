#include <UtilityUnitTestCommon.h>
#include <DataModel/Workspace.h>

namespace fs = std::filesystem;

namespace ara {

class WorkspaceTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_tmp = fs::temp_directory_path() / ("ara_workspace_test_" + generateUUID());
        fs::create_directories(m_tmp);
        m_ws.m_activeProject = std::make_unique<Project>();
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(m_tmp, ec);
    }

    fs::path  m_tmp;
    Workspace m_ws;
};

TEST_F(WorkspaceTest, Defaults) {
    Workspace ws;
    EXPECT_EQ(ws.typeName(), "Workspace");
    EXPECT_EQ(ws.getActiveProject(), nullptr);
    EXPECT_TRUE(ws.getRecentItems().empty());
}

TEST_F(WorkspaceTest, SetCwd) {
    m_ws.setCWD(m_tmp.string());
    EXPECT_EQ(m_ws.getCWD(), m_tmp.string());
}

TEST_F(WorkspaceTest, InitSetsCwdToCurrentPath) {
    m_ws.init();
    EXPECT_EQ(m_ws.getCWD(), fs::current_path().string());
}

TEST_F(WorkspaceTest, SingletonInstance) {
    auto inst = Workspace::inst();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst, Workspace::inst());
    EXPECT_EQ(Workspace::activeProject(), nullptr);

    Workspace::deleteInst();
    EXPECT_EQ(Workspace::m_inst, nullptr);

    // deleting a non-existing instance is a no-op
    EXPECT_NO_FATAL_FAILURE(Workspace::deleteInst());
    EXPECT_EQ(Workspace::m_inst, nullptr);
}

TEST_F(WorkspaceTest, SaveProjectAsWritesFileAndAddsRecentEntry) {
    const auto file = m_tmp / "MyProject.json";
    m_ws.saveProjectAs(file, false);

    EXPECT_EQ(m_ws.getActiveProject()->name(), "MyProject");
    EXPECT_EQ(m_ws.getActiveProject()->getFileName(), file);
    EXPECT_TRUE(fs::exists(file));
    EXPECT_TRUE(fs::is_directory(m_tmp / "MyProject"));

    auto& recent = m_ws.getRecentItems();
    ASSERT_EQ(recent.size(), 1u);
    EXPECT_EQ(recent.front().path, file);
    EXPECT_EQ(recent.front().name, "MyProject");
}

TEST_F(WorkspaceTest, SavingTwiceUpdatesExistingRecentEntry) {
    const auto file = m_tmp / "proj.json";
    m_ws.saveProjectAs(file, false);
    m_ws.getActiveProject()->setName("renamed");
    m_ws.saveProject(false);

    auto& recent = m_ws.getRecentItems();
    ASSERT_EQ(recent.size(), 1u);
    EXPECT_EQ(recent.front().name, "renamed");
}

TEST_F(WorkspaceTest, LoadProjectRestoresSavedState) {
    const auto file = m_tmp / "roundtrip.json";
    m_ws.getActiveProject()->push<Node>().setName("child");
    m_ws.saveProjectAs(file, false);

    Workspace ws2;
    ws2.m_activeProject = std::make_unique<Project>();
    ws2.loadProject(file);

    auto proj = ws2.getActiveProject();
    EXPECT_EQ(proj->name(), "roundtrip");
    EXPECT_EQ(proj->getFileName(), file);
    ASSERT_EQ(proj->children().size(), 1u);
    EXPECT_EQ(proj->children().front()->name(), "child");
}

TEST_F(WorkspaceTest, SettingsStubsSucceed) {
    const auto settings = m_tmp / "settings.xml";
    EXPECT_TRUE(m_ws.createNewSettings(settings));
    EXPECT_TRUE(m_ws.loadSettings(settings));
    EXPECT_TRUE(m_ws.saveSettings(settings));
}

}  // namespace ara
