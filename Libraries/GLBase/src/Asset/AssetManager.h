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

#include <AssetLoader.h>

#include "Asset/AssetFont.h"
#include "Asset/FontList.h"

namespace ara {

class AssetImageBase;

class AssetManager {
public:
    struct e_file_bind {
        std::string node_path;
        std::string file_path;
    };

    struct e_font_lut {
        std::string path;
        int         size;
    };

    AssetManager(const std::string &data_root_path, const std::string &compilation_filepath, GLBase *glbase);
    ~AssetManager() { clearGLFonts(); }

    bool     load(const std::string &path);
    bool     reload();
    void     insertPreAndPostContent(std::vector<uint8_t>& vp);

    [[nodiscard]] ResNode *getRoot() const { return m_rootNode.get(); }
    [[nodiscard]] ResNode *findNode(const std::string &path) const { return m_rootNode->findNode(path); }

    template <typename T>
    T *findNode(const std::string& path) {
        auto n = findNode(path);
        return (n && typeid(n[0]) == typeid(T)) ? static_cast<T*>(n) : nullptr;
    }

    std::optional<std::string> getValue(const std::string &path);
    std::optional<std::string> getValue(const std::string &path, int index);

    std::string value(const std::string &path);
    std::string value(const std::string &path, const std::string& def);
    void addFontListForContext(void* context);

    template<CoordinateType32Signed T>
    T value(const std::string &path, T def) {
        const auto s = getValue(path);
        if (!s.has_value()) {
            return def;
        }

        try {
            return typeid(T) == typeid(int32_t) ? stoi(s.value()) : stof(s.value());
        } catch (...) {
            return def;
        }
    }

    template<CoordinateType32Signed T>
    bool value_v(std::vector<T> &v, const std::string &path, int floatCount = 0, T def = 0) {
        v.clear();

        const auto node = findNode<AssetFont>(path);
        if (node == nullptr) {
            return false;
        }

        auto tok = node->splitValue();
        floatCount = floatCount > 0 ? floatCount : tok.getParCount();

        for (int i = 0; i < floatCount; i++) {
            v.emplace_back(tok.getFloatPar(i, static_cast<T>(def)));
        }

        return true;
    }

    float   *color(const std::string& path);
    Font    *font(void* context, const std::string& path, float pixRatio);

    // resources
    size_t          loadResource(ResNode *node, std::vector<uint8_t> &dest, const std::string& path);
    Font           *loadFont(void* context, const std::string& path, int size, float pixRatio);
    AssetImageBase *img(const std::string& path) const;

#ifdef ARA_USE_CMRC
    std::pair<const uint8_t*, size_t> loadResource(ResNode *node, const std::string& path);
#endif

    [[nodiscard]] bool isOK() const { return m_loadState; }
    static bool usingComp() { return AssetLoader::usingCmrc(); }

    bool checkForChangesInFolderFiles();
    void callResSourceChange();
    void callForChangesInFolderFiles();
    void processFile(std::unique_ptr<ResNode>&& root);
    void checkFolderFiles(bool& keep);

    void         setPreContent(const std::string &str) { m_preContent = str; }
    void         setPostContent(const std::string &str) { m_postContent = str; }
    void         setPostContent(std::string str) { m_postContent = std::move(str); }
    std::string &getPreContent() { return m_preContent; }
    std::string &getPostContent() { return m_postContent; }

    // Fonts
    Font       *getGLFont(void* context, std::string font_type_path, int size, float pixRatio);
    void        clearGLFonts() { m_fontList.clear(); }
    std::mutex *getMtx() { return &m_updtMtx; }
    FontList*   getGLFont(void* glCtx) { return m_fontList.contains(glCtx) ? &m_fontList[glCtx] : nullptr; }

    AssetLoader &getAssetLoader() { return m_assetLoader; }

private:
    void propagateFileChange(bool deleted, const std::string &fpath);
    void addFileBind(ResNode *node, const std::string &path);

    AssetLoader                         m_assetLoader;
    std::unordered_map<void*, FontList> m_fontList;
    ResNode::Ptr                        m_rootNode = nullptr;
    std::string                         m_preContent;
    std::string                         m_postContent;
    std::string                         m_resFilePath;
    std::filesystem::file_time_type     m_resFileLastTime;
    bool                                m_loadState = false;

    std::unordered_map<std::string, std::filesystem::file_time_type> m_resFolderFiles; // resRootPath relative filename and modification time

    std::vector<e_file_bind>                    m_fileBind;
    float                                       m_defaultColor[4] = {1, 1, 1, 1};
    std::mutex                                  m_updtMtx;
    std::unordered_map<std::string, e_font_lut> m_fontLUT;
    GLBase                                     *m_glbase = nullptr;
};

}  // namespace ara
