#include <UtilityUnitTestCommon.h>
#include <DataModel/Project.h>

namespace fs = std::filesystem;

namespace ara {

class ProjectTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_tmp = fs::temp_directory_path() / ("ara_project_test_" + generateUUID());
        fs::create_directories(m_tmp);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(m_tmp, ec);
    }

    fs::path m_tmp;
};

namespace {

class TemplateProject : public Project {
public:
    void init_project_template() override { push<Node>().setName("templateChild"); }
};

}  // namespace

TEST_F(ProjectTest, Defaults) {
    Project p;
    EXPECT_EQ(p.typeName(), "Project");
    EXPECT_EQ(p.name(), "Empty Project");
    EXPECT_TRUE(p.getFileName().empty());
}

TEST_F(ProjectTest, ParentAndWorkDir) {
    Project p;
    p.setName("MyProj");
    p.setFileName(m_tmp / "sub" / "MyProj.json");

    EXPECT_EQ(p.parentDir(), m_tmp / "sub");
    EXPECT_EQ(p.workDir(), m_tmp / "sub" / "MyProj");
    EXPECT_EQ(p.workDirString(), (m_tmp / "sub" / "MyProj").string());
}

TEST_F(ProjectTest, CheckWorkDirCreatesDirectories) {
    Project p;
    p.setFileName(m_tmp / "sub" / "proj.json");

    const auto projPath = p.checkWorkDir();
    EXPECT_EQ(fs::path(projPath), m_tmp / "sub" / "proj");
    EXPECT_TRUE(fs::is_directory(m_tmp / "sub"));
    EXPECT_TRUE(fs::is_directory(m_tmp / "sub" / "proj"));

    // calling it again with existing directories must not throw
    EXPECT_NO_THROW(p.checkWorkDir());
}

TEST_F(ProjectTest, GetProjectPathCreatesWorkDirLazily) {
    Project p;
    p.setFileName(m_tmp / "lazy.json");

    EXPECT_EQ(p.getProjectPath(), m_tmp / "lazy");
    EXPECT_TRUE(fs::is_directory(m_tmp / "lazy"));
}

TEST_F(ProjectTest, CheckWorkDirThrowsIfParentCannotBeCreated) {
    Project p;
    // create_directory is not recursive, so a missing grandparent makes it fail
    p.setFileName(m_tmp / "missing" / "sub" / "proj.json");
    EXPECT_THROW(p.checkWorkDir(), std::system_error);
}

TEST_F(ProjectTest, InitClearsChildrenAndAppliesTemplate) {
    TemplateProject p;
    p.push<Node>().setName("a");
    p.push<Node>().setName("b");
    ASSERT_EQ(p.children().size(), 2u);

    p.init();
    ASSERT_EQ(p.children().size(), 1u);
    EXPECT_EQ(p.children().front()->name(), "templateChild");
}

}  // namespace ara
