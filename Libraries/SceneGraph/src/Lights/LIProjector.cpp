#include "Lights/LIProjector.h"

#include <Utils/FBO.h>
#include <WindowManagement/WindowBase.h>

using namespace glm;
using namespace std;

namespace ara {

LIProjector::LIProjector(sceneData* sd) : Light(sd) {
    setName(getTypeName<LIProjector>());
    m_transFlag |= toType(transFlag::noScale);
    float ansiLumen = 125.f;
    s_lightProp.setColor(ansiLumen, ansiLumen, ansiLumen);
}

void LIProjector::setup(bool force) {
    s_lightProp.setAmbientColor(0.03f, 0.03f, 0.03f);

    setSpotLightProps(1.f);  // projector light
    s_lightProp.setFloat("m_aspect", m_aspect);
    s_lightProp.setFloat("throwRatio", m_throwRatio);

    m_scale_bias_matrix = getScaleBiasMatrix();

    s_near              = 0.1f;
    m_linearDepthScalar = 1.0f / (s_far - s_near);  // this helps us remap depth values to be linear

    auto lightCenter = m_transVec + s_direction;

    // rotate up vector
    auto upVec = normalize(vec3(m_rotMat * vec4(0.f, 1.f, 0.f, 0.f)));
    s_view_mat = lookAt(m_transVec, lightCenter, upVec);

    // calculate the fovY n respect to throwRatio and aspect
    s_fov = static_cast<float>(atan(1.0 / (double) (2.0 * m_throwRatio * m_aspect)));

    float tt = s_near * 0.5f / m_throwRatio;

    vec2 p{m_lensShift[0] * s_near / 100.0f, m_lensShift[1] * s_near / 100.0f};
    vec2 dp{tt, tt / m_aspect};

    s_proj_mat    = frustum(p.x - dp.x, p.x + dp.x, p.y - dp.y, p.y + dp.y, s_near, s_far);
    s_pvm_mat     = s_proj_mat * s_view_mat;
    s_shadow_mat  = m_scale_bias_matrix * s_proj_mat * s_view_mat;
    s_needsRecalc = true;
}

}  // namespace ara
