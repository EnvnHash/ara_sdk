//
// Created by user on 5/5/25.
//

#pragma once

#include <UIElements/UINodeBase/UINodeHID.h>
#include <Utils/UniformBlock.h>
#include <Property.h>
#include <ListProperty.h>
#include <UICommon.h>

// avoid including too many headers when using this class
#include <ObjectMapInteraction.h>
#include <DrawManagers/DrawManager.h>


namespace ara {

class ObjectMapInteraction;
class ShaderCollector;
class Shaders;
class Quad;
class UIApplication;
class UIWindow;
class WindowManager;

class UINodePars {
public:
    std::variant<glm::ivec2, glm::vec2> pos{};
    std::variant<glm::ivec2, glm::vec2> size{};
    std::optional<glm::vec4> fgColor{};
    std::optional<glm::vec4> bgColor{};
    std::optional<std::string> name{};
    std::optional<std::string> style{};
    std::optional<ara::align> align{}; // gcc confuses names if ara::align enum isn't declared explicitely here as part of ara namespace
    std::optional<ara::valign> valign{};
    std::optional<uint32_t> borderWidth{};
    std::optional<uint32_t> borderRadius{};
    std::optional<glm::vec4> borderColor{};
    std::optional<glm::vec4> padding{};
    std::optional<bool> visible{};
    std::optional<bool> excludeFromObjMap{};
    std::optional<bool> excludeFromParentViewTrans{};
    std::optional<bool> excludeFromScissoring{};
    std::optional<bool> excludeFromPadding{};
    std::optional<bool> excludeFromOutOfBorderCheck{};
    std::optional<std::filesystem::path> filePath{};

    [[nodiscard]] auto getTiedOptionals() const {
        return std::tie(fgColor, bgColor, name, style, align, valign, borderWidth, borderRadius, borderColor, padding,
                        visible, excludeFromObjMap, excludeFromParentViewTrans, excludeFromScissoring, excludeFromPadding,
                        excludeFromOutOfBorderCheck, filePath);
    }
};

class UINode : public UINodeHID {
public:
    UINode();
    ~UINode() override;

    virtual void init() {}

    // convenience template overwrite
    template <class T>
    T& push(std::shared_ptr<T>&& ptr) {
        if (!ptr) {
            LOGE << "UINode::addChild failed, child empty!";
        }
        prePush();
        {
            std::unique_lock l(m_mtx);
            m_children.emplace_back(ptr);
            setDefault(m_children.back());
        }
        signalChange(cbType::postAddChild, m_children.back().get());
        return dynamic_cast<T&>(*m_children.back().get());
    }

    template <typename T, typename... Args>
    requires (sizeof...(Args) != 1 || (!std::is_same_v<Args, UINodePars> && ...))
    T& push(const Args& ... args) {
        return static_cast<T&>(Node::push(std::make_shared<T>(args...)));
    }

    template<typename T>
    T& push(const UINodePars& arg) {
        auto& node = Node::push(std::make_shared<T>());

        std::visit([&node](auto&& argument) {
            if (argument.x != 0 || argument.y != 0) {
                node.setPos(argument);
            }
        }, arg.pos);

        std::visit([&node](auto&& argument) {
            if (argument.x != 0 || argument.y != 0) {
                node.setSize(argument);
            }
        }, arg.size);

        const std::array<std::function<void()>, 17> funcMap {
            [&arg, &node] { node.setColor(arg.fgColor.value()); },
            [&arg, &node] { node.setBackgroundColor(arg.bgColor.value()); },
            [&arg, &node] { node.setName(arg.name.value()); },
            [&arg, &node] { node.addStyleClass(arg.style.value()); },
            [&arg, &node] { node.setAlignX(arg.align.value()); },
            [&arg, &node] { node.setAlignY(arg.valign.value()); },
            [&arg, &node] { node.setBorderWidth(arg.borderWidth.value()); },
            [&arg, &node] { node.setBorderRadius(arg.borderRadius.value()); },
            [&arg, &node] { node.setBorderColor(arg.borderColor.value()); },
            [&arg, &node] { const auto p = arg.padding.value(); node.setPadding(glm::vec4{p.x, p.y, p.z, p.w}); },
            [&arg, &node] { node.setVisibility(arg.visible.value()); },
            [&arg, &node] { node.excludeFromObjMap(arg.excludeFromObjMap.value()); },
            [&arg, &node] { node.excludeFromParentContentTrans(arg.excludeFromParentViewTrans.value()); },
            [&arg, &node] { node.excludeFromScissoring(arg.excludeFromScissoring.value()); },
            [&arg, &node] { node.excludeFromParentPaddingAndBorder(arg.excludeFromPadding.value()); },
            [&arg, &node] { node.excludeFromOutOfBorderCheck(arg.excludeFromOutOfBorderCheck.value()); },
            [&arg, &node] { node.setPath(arg.filePath.value()); }
        };
        iterateOptionals(arg.getTiedOptionals(), arrayToTuple(funcMap), std::make_index_sequence<funcMap.size()>{});

        return static_cast<T&>(node);
    }

    template <typename T>
    T* insertChild(int32_t position, const std::string& styleClass) {
        T* nc = UINode::insertChild<T>(position);
        nc->addStyleClass(styleClass);
        return nc;
    }

    void remove(Node& node) override {
        UINode::remove(&node);
    }

    void remove(Node* node) override {
        Node::remove(node);
        if (!m_drawImmediate && root()) {
            dynamic_cast<UINode*>(root())->reqTreeChanged();
        }
    }

    // utility function for connecting to properties. stores a local callback function add passes it as to the property
    // which will store a reference to it as a weak pointer. on dtor() the referring pointer is freed and by
    // weak_ptr.lock() checking its weak_ptr reference inside the Property is deleted implicitly
    template <typename T>
    void onPreChange(Property<T>& prop, std::function<void(std::any)> f) {
        m_onValPreChangeCb[&prop] = std::make_shared<std::function<void(std::any)>>(f);
        prop.onPreChange(m_onValPreChangeCb[&prop]);
    }

    template <typename T>
    void onPostChange(Property<T>& prop, std::function<void(std::any)> f) {
        bindPostChangeCb(prop, std::move(f));
    }

    template <typename T>
    void onPreChange(PropertyPtr<T>& prop, std::function<void(std::any)> f) {
        m_onValPreChangeCb[prop.ptr] = std::make_shared<std::function<void(std::any)>>(f);
        if (prop.ptr) {
            prop.onPreChange(m_onValPreChangeCb[prop.ptr]);
        }
    }

    // utility method to also immediately execute the function
    template <typename T>
    void execAndBind(Property<T>& prop, const std::function<void(std::any)> f) {
        onChanged<T>(prop, f);
        f(prop());
    }

    template <typename T>
    void onPostChange(ListProperty<T>& prop, std::function<void(std::any)> f) {
        bindPostChangeCb(prop, std::move(f));
    }

    // utility method to also immediately execute the function
    template <typename T>
    void execAndBind(ListProperty<T>& prop, const std::function<void(std::any)> f) {
        onChanged<T>(prop, f);
        f(prop());
    }

    template <typename T>
    void removeOnPreChange(Property<T>& prop) {
        m_onValPreChangeCb[&prop] = nullptr;
    }

    template <typename T>
    void removeOnPostChange(Property<T>& prop) {
        m_onValPostChangeCb[&prop] = nullptr;
    }

    virtual void swapChildren(UINode* node1, UINode* node2);
    virtual void moveChildTo(int32_t position, UINode*);
    virtual void removeGLResources() {}

    void initChild(UINode& child, UINode* parent);

    /** draw the scenegraph from this node onwards */
    virtual void drawAsRoot(uint32_t& objId);

    /** the scenegraph drawing iteration loop */
    virtual void drawIt(scissorStack& ss, uint32_t& objId, bool treeChanged, bool& skipFirst);
    virtual bool draw(uint32_t& objId) { return true; }
    virtual bool drawIndirect(uint32_t& objId) { return true; }
    virtual void updateDrawData() {}
    virtual void updtMatrIt(scissorStack* ss);

    void updateMatrix() override;
    void checkInit();
    void checkStyles();
    void immediateScissoring(scissorStack* ss);
    void checkScissoring(scissorStack* ss);
    void getParentViewport();
    void setPositionAndSize();
    void setAlignment();

    virtual void        pushVaoUpdtOffsets() {}
    void                applyStyle() override;

    void                setChanged(bool val) override;
    void                setHIDBlocked(bool val) override;
    bool                removeFocus() override;
    void                setId(const uint32_t val) { m_objIdMin = val; m_objIdMax = val; }
    void                setMinId(const uint32_t val) { m_objIdMin = val; }
    void                setMaxId(const uint32_t val) { m_objIdMax = val; }
    void                reqTreeChanged() { m_reqTreeChanged = true; }
    virtual void        setParent(UINode* parent) { m_parent = parent; }
    virtual void        setRefDraw(bool v) { m_referenceDrawing = true; }
    void                setName(std::string name) { m_name = std::move(name); }
    virtual void        setAbsValue(float val) {}
    virtual void        setPath(const std::filesystem::path& file) { m_filepath = file; }
    [[nodiscard]] bool  isVisible() const { return m_visible; }
    [[nodiscard]] bool  isInited() const { return m_inited; }
    void                setInited(const bool val) { m_inited = val; }
    void                setForceInit(const bool val) { m_forceInit = val; }
    void                excludeFromObjMap(const bool val) { m_excludeFromObjMap = val; }
    [[nodiscard]] bool  isExcludedFromObjMap() const { return m_excludeFromObjMap; }
    void                setViewport(float x, float y, float width, float height) override;
    void                setViewport(glm::vec4* viewport) override { UINodeGeom::setViewport(viewport); }
    void                setVisibility(bool val, state st = state::m_state) override;
    void                setDrawFlag() const;
    void                setHasDepth(const bool val) { m_hasDepth = val; }
    void                setDrawInmediate(const bool val) { m_drawImmediate = val; }
    void                setShaderCollector(ShaderCollector* shCol) { m_shCol = shCol; }
    void                setSharedRes(UISharedRes* shared) override;
    void                reqUpdtTree() const;
    void                setVaoOffset(const GLuint v) { m_indDrawBlock.vaoOffset = v; }
    virtual void        clearDs() { m_indDrawBlock.drawSet = nullptr; }

    auto                getVaoOffset() const { return m_indDrawBlock.vaoOffset; }
    auto&               getDivData() { return m_indDrawBlock.vaoData; }
    auto&               getIndDrawBlock() { return m_indDrawBlock; }
    uint32_t            getMinChildId(uint32_t minId = UINT32_MAX) const;
    uint32_t            getMaxChildId(uint32_t maxId = 0) const;
    [[nodiscard]] auto  getId() const { return m_objIdMin; }
    [[nodiscard]] auto  getMinId() const { return m_objIdMin; }
    [[nodiscard]] auto  getMaxId() const { return m_objIdMax; }
    UINode*             getRoot();
    UINode*             getParent() override { return m_parent; }
    UINode*             getNode(const std::string& name);
    UINode*             getNodeById(uint32_t searchID) const;
    virtual float       getValue() { return 0.f; }
    auto                getReqRebuildCustomStyle() const { return m_reqRebuildCustomStyle; }

    [[nodiscard]] bool containsObjectId(const uint32_t id) const { return id >= m_objIdMin && id <= m_objIdMax; }

    virtual uint32_t getSubNodeCount();
    virtual void     getSubNodeCountIt(UINode* node, uint32_t* count);

    static bool objPosIt(ObjPosIt& opi);

    virtual void dump();

    void execOnGl(const std::string& identifier, const std::function<bool()>& f);
    virtual void addGlCb(const std::string&, const std::function<bool()>& f);
    virtual void eraseCb(const std::string&);
    virtual bool hasCb(const std::string&);

    void keyDownIt(hidData& data) override;
    void onCharIt(hidData& data) override;

    std::filesystem::path   dataPath() const;
    UIApplication*          getApp() const;

    bool isInBounds(glm::vec2& pos) override;
    bool isDescendantOf(const UINode* potentialAncestor);
    bool recChildrenBoundBox(glm::vec4& ref);

    void            runOnMainThread(const std::function<bool()>& func, bool forcePush = false) const;
    WindowManager*  getWinMan() const;
    void            addGlCbSync(const std::function<bool()>& func) const;

    static void limitDrawVaoToBounds(const std::vector<DivVaoData>::iterator& dIt, glm::vec2& size, glm::vec2& uvDiff,
                                     glm::vec4& scIndDraw, glm::vec4& vp);
    static void limitTexCoordsToBounds(float* tc, int32_t stdQuadVertInd, const glm::vec2& tvSize, const glm::vec2& uvDiff);

    // generic iteration function for calculations on parts of the node-tree
    static void itrNodes(const std::shared_ptr<UINode>& node, void* result,
                         const std::function<void*(const std::shared_ptr<UINode>&, void*)>& f) {
        result = f(node, result);
        for (const auto& it : node->children()) {
            itrNodes(std::dynamic_pointer_cast<UINode>(it), result, f);
        }
    }

    static void itrNodes(const std::shared_ptr<UINode>& node, const std::function<void(const std::shared_ptr<UINode>&)>& f) {
        f(node);
        for (const auto& it : node->children()) {
            itrNodes(std::dynamic_pointer_cast<UINode>(it), f);
        }
    }

    static void itrNodes(UINode* node, const std::function<void(UINode*)>& f)  {
        f(node);
        for (auto& it : node->children()) {
            itrNodes(dynamic_cast<UINode*>(it.get()), f);
        }
    }

    void util_FillRect(glm::ivec2 pos, glm::ivec2 size, glm::vec4 col = {1.f, 1.f, 1.f, 1.f}, Shaders* shdr=nullptr,
                       const Quad* quad=nullptr);
    void util_FillRect(const glm::ivec2& pos, const glm::ivec2& size, float* color, Shaders* shdr = nullptr, const Quad* quad = nullptr);
    void util_FillRect(glm::ivec4& r, float* color, Shaders* shdr = nullptr, const Quad* quad = nullptr);

protected:
    static bool getNodeIt(UINode* node, UINode** fn, const std::string& name);

    // stores the callback locally and passes it to the property, which keeps a weak reference to it
    template <typename P>
    void bindPostChangeCb(P& prop, std::function<void(std::any)> f) {
        m_onValPostChangeCb[&prop] = std::make_shared<std::function<void(std::any)>>(f);
        prop.onPostChange(m_onValPostChangeCb[&prop]);
    }

    std::shared_ptr<DrawManager>    m_drawMan;
    ObjectMapInteraction*           m_objSel = nullptr;

    uint32_t m_objIdMin   = 0;
    uint32_t m_objIdMax   = 0;

    UINode* m_parent = nullptr;

    bool m_inited               = false;
    bool m_forceInit            = false;
    bool m_excludeFromObjMap    = false;
    bool m_treeChanged          = false;  /// a child was added or removed
    bool m_reqTreeChanged       = false;
    bool m_referenceDrawing     = false;

    std::unordered_map<void*, std::shared_ptr<std::function<void(std::any)>>> m_onValPreChangeCb;
    std::unordered_map<void*, std::shared_ptr<std::function<void(std::any)>>> m_onValPostChangeCb;

    std::filesystem::path m_filepath;
    virtual void dumpIt(UINode* node, int32_t* depth, bool dumpLocalTree);

    bool                m_drawImmediate    = true;
    IndDrawBlock        m_indDrawBlock;
    UniformBlock        m_uniBlock;
    Shaders*            m_shdr   = nullptr;
    Quad*               m_quad   = nullptr;
    ShaderCollector*    m_shCol  = nullptr;

    bool m_hasDepth = false;
};

}
