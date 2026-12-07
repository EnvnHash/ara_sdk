
#include "Lights/Light.h"

using namespace glm;
using namespace std;

namespace ara {

Light::Light(sceneData* sd) : SceneNode(sd) {
    m_nodeType = sceneNodeType::light;

    // when the model Matrix of this Node changes, call the light setup() method
    pushModelMatChangedCb(this, [this](SceneNode* node) {
        s_direction = normalize(vec3{m_rotMat * vec4{0.f, 0.f, -1.f, 0.f}});    ///< needed for lightProperties /
                                                                                            ///< faster shader light calculation
        reinterpret_cast<Light*>(node)->setup(false);
        return false;  // keep in queue
    });
}

string Light::getLightShaderBlock() {
    return s_lightProp.getLightParStruct() + "layout( std140, binding=0 ) buffer Lp { LightPar lightPars[]; };\n";
}

void Light::setSpotLightProps(float lightMode) {
    s_lightProp.setPosition(m_transVec.x, m_transVec.y, m_transVec.z);
    s_lightProp.setConstantAttenuation(0.0f);
    s_lightProp.setLinearAttenuation(0.0f);
    s_lightProp.setQuadraticAttenuation(0.025f);
    s_lightProp.setSpotCosCutoff(0.3f);
    s_lightProp.setSpotExponent(0.002f);

    s_lightProp.setEyeDirection(-s_direction.x, -s_direction.y, -s_direction.z);
    s_lightProp.setConeDirection(s_direction.x, s_direction.y, s_direction.z);  // must point opposite of eye dir
    s_lightProp.setDirection(s_direction.x, s_direction.y, s_direction.z);   // by scaling this, the intensity varies
    s_lightProp.setHalfVector(0.f, 1.f, 0.f);  // init with anything
    s_lightProp.setLightMode(lightMode);
}

mat4 Light::getScaleBiasMatrix() {
    float sc = 0.5f;
    return mat4(vec4(sc, 0.0f, 0.0f, 0.0f), vec4(0.0f, sc, 0.0f, 0.0f), vec4(0.0f, 0.0f, sc, 0.0f),
                vec4(sc, sc, sc, 1.0f));
}

}  // namespace ara
