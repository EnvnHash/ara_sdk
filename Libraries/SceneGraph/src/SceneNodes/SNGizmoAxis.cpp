#include "SNGizmoAxis.h"

#include "CameraSets/CameraSet.h"

using namespace glm;
using namespace std;

namespace ara {

SNGizmoAxis::SNGizmoAxis(sceneData* sd) : SceneNode(sd) {
    m_nodeType = sceneNodeType::gizmo;
}

void SNGizmoAxis::setGizmoMaterial(Shaders* shader, int drawGridTexture) {
    shader->setUniform1i("hasTexture", 0);
    shader->setUniform1i("lightMode", 0);
    shader->setUniform4f("ambient", 0.f, 0.f, 0.f, 0.f);
    shader->setUniform4f("emissive", m_gColor.r * m_emisBright, m_gColor.g * m_emisBright, m_gColor.b * m_emisBright,
                         m_gColor.a * m_emisBright);
    shader->setUniform4fv("diffuse", value_ptr(m_gColor));
    shader->setUniform4f("specular", 1.f, 1.f, 1.f, 1.f);
    shader->setUniform1i("drawGridTexture", drawGridTexture);
}

}  // namespace ara