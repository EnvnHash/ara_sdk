
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//

#pragma once

#include <DataModel/Node.h>

namespace ara {

class RecentProject {
public:
    std::time_t           mod_time;
    std::filesystem::path path;
    std::string           name;
};

class Project : public Node {
public:
    Project();
    ~Project() override = default;

    virtual std::string checkWorkDir();
    virtual std::filesystem::path parentDir();
    virtual std::filesystem::path workDir();
    virtual void init();
    virtual void init_project_template() {}

    std::string            workDirString() { return workDir().string(); }
    void                   setFileName(std::filesystem::path fn) { m_fileName = std::move(fn); }
    std::filesystem::path &getFileName() { return m_fileName; }

    std::filesystem::path &getProjectPath() {
        if (m_projectPath.empty()) checkWorkDir();
        return m_projectPath;
    }

protected:
    std::filesystem::path m_projectPath;
};

}  // namespace ara
